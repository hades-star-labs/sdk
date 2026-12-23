// What happens to a star's ships in a fight, and the hit points and hydrogen each player deals, takes and gathers: the
// record of a Quantum Star's flare-up.
#pragma once

#include <hslabs/unstable/tier.hpp>
#include <hslabs/unstable/events.hpp>
#include <hslabs/unstable/game.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace hslabs::unstable::fights {

/// What became of a ship.
enum class Kind {
    Kill,    ///< a Cerberus ship destroyed, credited to the player the game gives the kill's influence
    Loss,    ///< a player's Transport, Miner or Battleship turned DestroyedPendingJump
    Jump,    ///< a player's Transport, Miner or Battleship new in the star
    Refresh  ///< one destroyed and back (LogicCommandRefreshQSShip)
};

/// One event of a fight.
struct Event {
    Kind What = Kind::Kill;
    std::string Ship;   ///< its data name, such as "Battleship"
    int Level = 0;      ///< its level (ShipUpgradeLevel + 1)
    int64_t Owner = 0;  ///< its player; 0 for a Cerberus ship
    int64_t By = 0;     ///< a kill: the player credited; a loss: the player who last damaged it; else 0
    int Cost = -1;      ///< a jump or refresh: the hydrogen it cost (the game's GetCorpStarJumpCostForShip at the
                        ///< player's own highest Red Star level); -1 while the level is unknown, and for the rest
};

/// Follows a star's ships from step to step, as the replay rebuild finds losses:
/// - a kill: a Cerberus ship destroyed since the last step, credited to its LastDamagerPlayerId as the game destroys
///   it (events::ListenShipLeft, while the tracker lives). A ship destroyed with no credit, as an Immolation's damage
///   leaves it, is no kill; one that came and was destroyed between two steps is. A ship gone with no such event is
///   judged from its last step: credited to the last damager seen then;
/// - a loss, a jump and a refresh as Kind says; drones are not counted.
/// Ships in the star at the first step, or after the server replaced the star, are taken as present, not jumped. A
/// player's Red Star level comes from the star's player list, or for the members the logged-in player's list leaves
/// 0, from members::Levels.
class Tracker {
public:
    Tracker();
    ~Tracker();
    Tracker(const Tracker &) = delete;
    Tracker &operator=(const Tracker &) = delete;

    /// The events since the last step, on the thread ticking the star.
    std::vector<Event> Step(game::Object *system);

private:
    struct Seen {
        std::string name;
        int level;
        int64_t owner;
        int64_t lastDamager;
        bool destroyed;
    };
    struct Left {
        std::string name;
        int level;
        bool destroyed;
        int64_t credited;
    };
    std::map<int, Seen> alive_;
    std::map<std::pair<int64_t, int>, Left> left_;  // Cerberus ships, by star and ship, since the last step
    int listening_ = 0;
    int64_t star_ = 0;
    bool baseline_ = true;
};

/// A ship that left a star, told by the game as it left (events::ListenShipLeft).
struct Departure {
    int Ship = 0;             ///< its object id
    int64_t Owner = 0;        ///< its player; 0 for Cerberus
    std::string Type;         ///< its data name
    int Level = 0;            ///< ShipUpgradeLevel, from 0
    bool Drone = false;       ///< a drone
    int64_t LastDamager = 0;  ///< the player the game credits; 0 for none
    events::Departure How = events::Departure::Removed;
};

/// The ships that leave the stars the process ticks while it lives, kept by star until taken.
class Departures {
public:
    Departures();
    ~Departures();
    Departures(const Departures &) = delete;
    Departures &operator=(const Departures &) = delete;

    /// The ships that left the star since the last take, in the order they left; those of other stars are dropped.
    std::vector<Departure> Take(int64_t star);

private:
    std::vector<std::pair<int64_t, Departure>> left_;
    int listening_ = 0;
};

/// What a player dealt, took and gathered: hit points from hooks on the game's ApplyDamage (LogicCapitalShip,
/// LogicCerberusStation), what a ship's shields and hull took and a base's shield and hull lost; hydrogen from
/// LogicMiningComponent.AddHydrogenFP3 and LogicSolarSystem.AddHydrogenFromMiningToPlayer.
struct Tally {
    int64_t ToCerberus = 0;         ///< damage to Cerberus ships
    int64_t ToBases = 0;            ///< damage to Cerberus bases
    int64_t Received = 0;           ///< damage to the player's ships from Cerberus
    int64_t HydrogenMined = 0;      ///< taken from hydrogen fields by the player's Miners, in whole hydrogen
    int64_t HydrogenUploaded = 0;   ///< by a Hydrogen Upload module
    int64_t HydrogenDelivered = 0;  ///< by a Miner at the player's planet
};

/// Hooks the game's methods, once per process.
void Install();
/// Counts from now while on, in every star the process ticks.
void Count(bool on);
/// The totals since the last Take, by player id; then zeroed, but for a part of a unit of hydrogen mined.
std::map<int64_t, Tally> Take();

}  // namespace hslabs::unstable::fights
