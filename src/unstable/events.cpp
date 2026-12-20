#include <hslabs/unstable/events.hpp>

#include <hslabs/common/log.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>

#include <exception>
#include <mutex>
#include <utility>

namespace hslabs::unstable::events {

namespace {

using game::Object;

const game::MethodName RemoveFleet{names::LogicSolarSystem, "RemoveFleet", 4};
const game::MethodName DestroyFromCombat{objects::LogicCapitalShip, "DestroyFromCombat", 0};
const game::MethodName DestroyFleet{objects::LogicCapitalShip, "DestroyFleet", 1};
const game::FieldName LastDamager{objects::LogicCapitalShip, "LastDamagerPlayerId"};

void *originalRemoveFleet, *originalDestroyFromCombat, *originalDestroyFleet;

std::mutex lock;
std::function<void(const ShipLeft &)> shipLeft;
bool hooked = false;

thread_local int dispatching = 0;
// The ship this thread's DestroyFromCombat or DestroyFleet was last called for: its removal, if it comes, is that.
thread_local Object *destroyedInCombat = nullptr;
thread_local Object *destroyedOtherwise = nullptr;
// Its LastDamagerPlayerId as DestroyFleet began: the method clears it on awarding a Quantum Star's influence.
thread_local Object *creditedShip = nullptr;
thread_local int64_t credited = 0;

Departure HowItLeft(Object *ship, bool fromJumpingAway, bool fromDisband) {
    Departure how = Departure::Removed;
    if (fromDisband) {
        how = Departure::Disbanded;
    } else if (fromJumpingAway) {
        how = Departure::JumpedAway;
    } else if (ship == destroyedInCombat) {
        how = Departure::Destroyed;
    } else if (ship == destroyedOtherwise) {
        how = Departure::Expired;
    }
    if (ship == destroyedInCombat) destroyedInCombat = nullptr;
    if (ship == destroyedOtherwise) destroyedOtherwise = nullptr;
    return how;
}

void RemoveFleetHook(Object *system, Object *ship, bool decreasePlayerFleetSize, bool fromJumpingAway,
                     bool fromDisband) {
    try {
        Departure how = HowItLeft(ship, fromJumpingAway, fromDisband);
        std::function<void(const ShipLeft &)> listener;
        {
            std::lock_guard guard(lock);
            listener = shipLeft;
        }
        int64_t creditedHere = ship == creditedShip ? credited : 0;
        if (ship == creditedShip) creditedShip = nullptr;
        if (listener && system && ship) {
            ShipLeft left;
            left.System = system;
            left.Star = names::SolarSystemId.Read<int64_t>(system);
            left.Subtick = names::CurrentSubtick(system);
            left.Ship = objects::ObjectId(ship);
            left.Owner = objects::Owner(ship);
            left.Type = objects::NameOfData(objects::ShipData(ship)).value_or("");
            left.Drone = objects::IsDrone(ship);
            left.LastDamager = LastDamager.Read<int64_t>(ship);
            if (creditedHere != 0) left.LastDamager = creditedHere;
            left.How = how;
            dispatching++;
            try {
                listener(left);
            } catch (...) {
                dispatching--;
                throw;
            }
            dispatching--;
        }
    } catch (const std::exception &error) {
        log::Line(std::string("LOCAL: the listener for a ship leaving failed: ") + error.what());
    }
    [[clang::musttail]] return reinterpret_cast<void (*)(Object *, Object *, bool, bool, bool)>(originalRemoveFleet)(
        system, ship, decreasePlayerFleetSize, fromJumpingAway, fromDisband);
}

void DestroyFromCombatHook(Object *ship) {
    destroyedInCombat = ship;
    [[clang::musttail]] return reinterpret_cast<void (*)(Object *)>(originalDestroyFromCombat)(ship);
}

void DestroyFleetHook(Object *ship, bool fromDisband) {
    if (ship != destroyedInCombat) destroyedOtherwise = ship;
    creditedShip = ship;
    credited = ship ? LastDamager.Read<int64_t>(ship) : 0;
    [[clang::musttail]] return reinterpret_cast<void (*)(Object *, bool)>(originalDestroyFleet)(ship, fromDisband);
}

}  // namespace

void OnShipLeft(std::function<void(const ShipLeft &)> listener) {
    std::lock_guard guard(lock);
    if (!hooked && listener) {
        game::HookAddress(DestroyFromCombat, (void *)DestroyFromCombatHook, &originalDestroyFromCombat);
        game::HookAddress(DestroyFleet, (void *)DestroyFleetHook, &originalDestroyFleet);
        game::HookAddress(RemoveFleet, (void *)RemoveFleetHook, &originalRemoveFleet);
        hooked = true;
    }
    shipLeft = std::move(listener);
}

bool Dispatching() { return dispatching > 0; }

}  // namespace hslabs::unstable::events
