#include <hslabs/unstable/fights.hpp>

#include <hslabs/unstable/actions/jump.hpp>
#include <hslabs/unstable/client/members.hpp>
#include <hslabs/unstable/events.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>

#include <algorithm>
#include <atomic>
#include <mutex>
#include <set>

namespace hslabs::unstable::fights {

namespace {

using game::Object;
using namespace objects;

const game::FieldName SortedShips{names::LogicSolarSystem, "SortedShips"};
const game::FieldName AllPlayers{names::LogicSolarSystem, "m_lstAllPlayersInThisSystem"};
const game::ClassName PlayerInfo{"Logic", "Logic", "LogicPlayerInfo"};
const game::FieldName InfoPlayerId{PlayerInfo, "PlayerID"};
const game::FieldName InfoRSLevel{PlayerInfo, "RSLevel"};
const game::FieldName ShipUpgradeLevel{LogicCapitalShip, "ShipUpgradeLevel"};
const game::FieldName LastDamager{LogicCapitalShip, "LastDamagerPlayerId"};
const game::FieldName DestroyedPendingJump{LogicCapitalShip, "DestroyedPendingJump"};
const game::ClassName CerberusStation{"Logic", "Logic", "LogicCerberusStation"};
const game::FieldName StationHp{CerberusStation, "m_hp"};
const game::FieldName StationShield{CerberusStation, "m_shield"};
const game::MethodName ShipApplyDamage{LogicCapitalShip, "ApplyDamage", 4};
const game::MethodName StationApplyDamage{CerberusStation, "ApplyDamage", 4};
const game::ClassName LogicComponent{"Logic", "Logic", "LogicComponent"};
const game::FieldName ComponentOwner{LogicComponent, "m_owner"};
const game::ClassName MiningComponent{"Logic", "Logic", "LogicMiningComponent"};
const game::MethodName MinerAddHydrogen{MiningComponent, "AddHydrogenFP3", 1};
const game::MethodName AddHydrogenFromMining{names::LogicSolarSystem, "AddHydrogenFromMiningToPlayer", 3};
// Hydrogen in thousandths (LogicEconomyManager.FuelFPUnit), as a Miner carries it.
constexpr int64_t FuelFPUnit = 1000;
// More ships than any fight destroys between two steps a few hundred ms apart.
constexpr size_t MassVanish = 20;

// A ship a player jumps: a Transport, Miner or Battleship (capital_ships rows 0 to 2), not a drone.
bool Jumpable(Object *ship) {
    if (Owner(ship) == 0 || IsDrone(ship)) return false;
    int index = DataIndex(ShipData(ship));
    return index >= 0 && index <= 2;
}

std::string ShipName(Object *ship) { return NameOfData(ShipData(ship)).value_or("?"); }

// Each player's Red Star level: the star's player list, then the corporation's answer for those it leaves 0.
std::map<int64_t, int> Levels(Object *system) {
    std::map<int64_t, int> levels;
    Object *players = AllPlayers.Read<Object *>(system);
    if (players) {
        for (const auto &[player, info] : game::DictionaryEntries<int64_t, Object *>(players)) {
            if (info) levels[InfoPlayerId.Read<int64_t>(info)] = InfoRSLevel.Read<uint8_t>(info);
        }
    }
    for (const auto &[player, level] : members::Levels()) {
        auto known = levels.find(player);
        if (known != levels.end() && known->second < 1) known->second = level;
    }
    return levels;
}

}  // namespace

Tracker::Tracker() {
    listening_ = events::ListenShipLeft([this](const events::ShipLeft &ship) {
        if (ship.Owner != 0) return;
        // The star still holds the ship as the game removes it: its name and level are read here.
        Left left{ship.Type, 1, ship.How == events::Departure::Destroyed, ship.LastDamager};
        for (Object *each : SortedValues(SortedShips.Read<Object *>(ship.System))) {
            if (ObjectId(each) != ship.Ship) continue;
            left.name = ShipName(each);
            left.level = ShipUpgradeLevel.Read<int>(each) + 1;
        }
        left_[{ship.Star, ship.Ship}] = left;
    });
}

Tracker::~Tracker() { events::StopListening(listening_); }

std::vector<Event> Tracker::Step(Object *system) {
    std::vector<Event> found;
    int64_t star = names::SolarSystemId.Read<int64_t>(system);
    // A new star (the client reloaded it) starts afresh: its ships are new objects.
    if (star != star_) {
        alive_.clear();
        star_ = star;
        baseline_ = true;
    }
    std::map<int64_t, int> levels = Levels(system);
    std::set<int> seen;
    auto cost = [&](Object *ship) {
        // The server fills in only the logged-in player's Red Star level in the star's player list: a cost at an
        // unknown level would be wrong, so it is left out.
        auto known = levels.find(Owner(ship));
        if (known == levels.end() || known->second < 1) return -1;
        return actions::QuantumStarJumpCost(DataIndex(ShipData(ship)), known->second);
    };
    bool baseline = baseline_;
    baseline_ = false;
    for (Object *ship : SortedValues(SortedShips.Read<Object *>(system))) {
        int id = ObjectId(ship);
        seen.insert(id);
        bool destroyed = DestroyedPendingJump.Read<bool>(ship);
        int64_t lastDamager = LastDamager.Read<int64_t>(ship);
        auto known = alive_.find(id);
        if (known == alive_.end()) {
            Seen &now = alive_[id] = {ShipName(ship), ShipUpgradeLevel.Read<int>(ship) + 1, Owner(ship), lastDamager,
                                      destroyed};
            if (!baseline && !destroyed && Jumpable(ship)) {
                found.push_back({Kind::Jump, now.name, now.level, now.owner, 0, cost(ship)});
            }
            continue;
        }
        Seen &before = known->second;
        if (destroyed && !before.destroyed && before.owner != 0 && Jumpable(ship)) {
            found.push_back({Kind::Loss, before.name, before.level, before.owner, lastDamager, -1});
        }
        if (!destroyed && before.destroyed && Jumpable(ship)) {
            found.push_back({Kind::Refresh, before.name, before.level, before.owner, 0, cost(ship)});
        }
        before.destroyed = destroyed;
        before.lastDamager = lastDamager;
    }
    // The server replacing the star (the flare-up's start, LogicCommandServerReplaceSystemData) takes every ship at
    // once: no kills there, only a fresh start.
    size_t vanished = 0;
    for (const auto &[id, ship] : alive_) vanished += seen.count(id) ? 0 : 1;
    if (vanished > MassVanish) {
        for (auto it = alive_.begin(); it != alive_.end();)
            it = seen.count(it->first) ? std::next(it) : alive_.erase(it);
        // The ships of the new star come over the next steps: present, not jumped.
        baseline_ = true;
        left_.clear();
        return {};
    }
    auto kill = [&](const std::string &name, int level, int64_t by) {
        found.push_back({Kind::Kill, name, level, 0, by, -1});
    };
    std::set<int> followed;  // every ship followed until this step
    for (const auto &[id, ship] : alive_) followed.insert(id);
    for (auto it = alive_.begin(); it != alive_.end();) {
        if (seen.count(it->first)) {
            ++it;
            continue;
        }
        const Seen &gone = it->second;
        auto told = left_.find({star, it->first});
        if (told != left_.end()) {
            if (told->second.destroyed && told->second.credited != 0)
                kill(gone.name, gone.level, told->second.credited);
        } else if (gone.owner == 0 && gone.lastDamager != 0) {
            // A ship no player damaged left some other way.
            kill(gone.name, gone.level, gone.lastDamager);
        }
        it = alive_.erase(it);
    }
    // Cerberus ships that came and were destroyed between the steps.
    for (const auto &[key, told] : left_) {
        if (key.first != star || followed.count(key.second) || !told.destroyed || told.credited == 0) continue;
        kill(told.name, told.level, told.credited);
    }
    left_.clear();
    return found;
}

Departures::Departures() {
    listening_ = events::ListenShipLeft([this](const events::ShipLeft &ship) {
        Departure left{ship.Ship, ship.Owner, ship.Type, 0, ship.Drone, ship.LastDamager, ship.How};
        // The star still holds the ship as the game removes it: its level is read here.
        for (Object *each : SortedValues(SortedShips.Read<Object *>(ship.System))) {
            if (ObjectId(each) == ship.Ship) left.Level = ShipUpgradeLevel.Read<int>(each);
        }
        left_.emplace_back(ship.Star, std::move(left));
    });
}

Departures::~Departures() { events::StopListening(listening_); }

std::vector<Departure> Departures::Take(int64_t star) {
    std::vector<Departure> taken;
    for (auto &[from, left] : left_) {
        if (from == star) taken.push_back(std::move(left));
    }
    left_.clear();
    return taken;
}

namespace {

struct Counted {
    int64_t toCerberus = 0, toBases = 0, received = 0;
    // Hydrogen: minedFP in thousandths; uploaded by a Hydrogen Upload module, delivered to a planet.
    int64_t minedFP = 0, uploaded = 0, delivered = 0;
};
std::mutex countLock;
std::map<int64_t, Counted> counted;
std::atomic<bool> counting{false};

using ApplyDamageCode = int (*)(Object *, int, Object *, int, bool);
ApplyDamageCode originalShipDamage;
ApplyDamageCode originalStationDamage;
using AddHydrogenCode = void (*)(Object *, int);
AddHydrogenCode originalMinerAddHydrogen;
using AddFromMiningCode = void (*)(Object *, int64_t, int, int);
AddFromMiningCode originalAddFromMining;

// The game's own code calls these, on the thread ticking the star. Nothing thrown here may reach it.

// A Miner's take from a hydrogen field, which the game also adds to the star's LastFlareupCollectedHydro.
void MinerAddHydrogenHook(Object *miner, int amount) {
    originalMinerAddHydrogen(miner, amount);
    if (!counting || amount <= 0) return;
    try {
        Object *ship = ComponentOwner.Read<Object *>(miner);
        int64_t player = ship ? Owner(ship) : 0;
        if (player > 0) {
            game::LockGuard guard(countLock);
            counted[player].minedFP += amount;
        }
    } catch (...) {  // NOLINT(bugprone-empty-catch): the game's code goes on whatever happens here
    }
}

// Hydrogen handed to a player: by a Hydrogen Upload module (no planet, -1) or a Miner at the player's planet.
void AddFromMiningHook(Object *system, int64_t player, int amount, int planet) {
    originalAddFromMining(system, player, amount, planet);
    if (!counting || amount <= 0 || player <= 0) return;
    try {
        game::LockGuard guard(countLock);
        (planet < 0 ? counted[player].uploaded : counted[player].delivered) += amount;
    } catch (...) {  // NOLINT(bugprone-empty-catch): the game's code goes on whatever happens here
    }
}

int ShipDamageHook(Object *ship, int amount, Object *dealer, int weapon, bool ignoreShields) {
    int taken = originalShipDamage(ship, amount, dealer, weapon, ignoreShields);
    if (!counting || taken <= 0) return taken;
    try {
        int64_t victim = Owner(ship);
        int64_t by = dealer ? Owner(dealer) : 0;
        game::LockGuard guard(countLock);
        if (by > 0 && victim == 0) counted[by].toCerberus += taken;
        if (by == 0 && victim > 0) counted[victim].received += taken;
    } catch (...) {  // NOLINT(bugprone-empty-catch): the game's code goes on whatever happens here
    }
    return taken;
}

int StationDamageHook(Object *station, int amount, Object *dealer, int weapon, bool ignoreShields) {
    int before = 0;
    try {
        before = StationHp.Read<int>(station) + StationShield.Read<int>(station);
    } catch (...) {  // NOLINT(bugprone-empty-catch): the game's code goes on whatever happens here
    }
    int result = originalStationDamage(station, amount, dealer, weapon, ignoreShields);
    if (!counting) return result;
    try {
        int lost = before - std::max(0, StationHp.Read<int>(station)) - StationShield.Read<int>(station);
        int64_t by = dealer ? Owner(dealer) : 0;
        if (by > 0 && lost > 0) {
            game::LockGuard guard(countLock);
            counted[by].toBases += lost;
        }
    } catch (...) {  // NOLINT(bugprone-empty-catch): the game's code goes on whatever happens here
    }
    return result;
}

}  // namespace

void Install() {
    static std::once_flag once;
    std::call_once(once, [] {
        game::Hook(ShipApplyDamage, ShipDamageHook, originalShipDamage);
        game::Hook(StationApplyDamage, StationDamageHook, originalStationDamage);
        game::Hook(MinerAddHydrogen, MinerAddHydrogenHook, originalMinerAddHydrogen);
        game::Hook(AddHydrogenFromMining, AddFromMiningHook, originalAddFromMining);
    });
}

void Count(bool on) { counting = on; }

std::map<int64_t, Tally> Take() {
    std::map<int64_t, Counted> taken;
    {
        game::LockGuard guard(countLock);
        taken.swap(counted);
        // A part of a unit of hydrogen waits for the rest.
        for (auto &[player, each] : taken) {
            if (each.minedFP % FuelFPUnit) counted[player].minedFP = each.minedFP % FuelFPUnit;
        }
    }
    std::map<int64_t, Tally> tallies;
    for (const auto &[player, each] : taken) {
        tallies[player] = {each.toCerberus,           each.toBases,  each.received,
                           each.minedFP / FuelFPUnit, each.uploaded, each.delivered};
    }
    return tallies;
}

}  // namespace hslabs::unstable::fights
