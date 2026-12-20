// Events: what happens in a star, told by the game's own code at the moment it happens, never found by comparing
// samples. A listener is called on the thread ticking the star, in the game's order, during the tick: it may record and
// read, and it cannot act (an action or visit made in it is refused), as the game's UI listeners do not. The events
// come from every star the process ticks, the client's and any copy a program ticks itself, so each names its star.
//
// Ships come into a star through LogicSolarSystem.AddShip and leave it through LogicSolarSystem.RemoveFleet, players'
// and Cerberus alike; how each came or went is told by the game's method that called them.
#pragma once

#include <hslabs/unstable/tier.hpp>
#include <hslabs/unstable/game.hpp>

#include <cstdint>
#include <functional>
#include <string>

namespace hslabs::unstable::events {

/// How a ship left a star.
enum class Departure {
    Destroyed,   ///< destroyed in combat (LogicCapitalShip.DestroyFromCombat)
    Expired,     ///< destroyed otherwise: a drone at the end of its lifetime
    JumpedAway,  ///< jumped to another star, or a corporation flagship sent away
    Disbanded,   ///< disbanded by its player
    Removed      ///< taken away by the star itself, such as a White Star scanner's own ships replaced
};

/// A ship leaving a star, as it leaves: the star still holds it when the listener is called.
struct ShipLeft {
    game::Object *System = nullptr;  ///< the star, live or a copy
    int64_t Star = 0;                ///< the star's id
    int Subtick = 0;                 ///< the star's clock
    int Ship = 0;                    ///< the ship's object id
    int64_t Owner = 0;               ///< its player, or 0 for Cerberus
    std::string Type;                ///< its data name, such as "Transport"
    bool Drone = false;              ///< a drone
    int64_t LastDamager = 0;  ///< the player who last damaged it, the one the game credits: LastDamagerPlayerId as the
                              ///< ship's destruction began, before the game clears it on awarding influence; 0 when
                              ///< no player damaged it, or the damage named none, as an Immolation's does
    Departure How = Departure::Removed;  ///< how it left
};

/// How a ship came into a star.
enum class Arrival {
    JumpedIn,  ///< jumped in from another star, or a corporation flagship brought in
    Built,     ///< built at a shipyard
    Spawned,   ///< made by another object: a drone from a ship's module, a carrier's or a spawner's Cerberus, or
               ///< those a destroyed ship leaves
    Placed     ///< placed by the star itself, such as the Cerberus it is made with or a station's fleet
};

/// A ship coming into a star, once the star holds it. The ships a star holds as it opens are no arrivals.
struct ShipArrived {
    game::Object *System = nullptr;  ///< the star, live or a copy
    int64_t Star = 0;                ///< the star's id
    int Subtick = 0;                 ///< the star's clock
    int Ship = 0;                    ///< the ship's object id
    int64_t Owner = 0;               ///< its player, or 0 for Cerberus
    std::string Type;                ///< its data name, such as "Transport"
    bool Drone = false;              ///< a drone
    Arrival How = Arrival::Placed;   ///< how it came
};

/// Sets the listener for ships arriving, hooking the game's method the first time; an empty one stops the calls.
void OnShipArrived(std::function<void(const ShipArrived &)> listener);

/// Sets the listener for ships leaving, hooking the game's methods the first time; an empty one stops the calls.
void OnShipLeft(std::function<void(const ShipLeft &)> listener);

/// An order the star came to, as its tick ran it or skipped it: LogicCommandManager.ExecuteCommand checks each order
/// scheduled for the tick (IsValidCommandForSolarSystem) and runs it, or skips it as no longer possible.
struct OrderRun {
    game::Object *System = nullptr;  ///< the star, live or a copy
    int64_t Star = 0;                ///< the star's id
    int Subtick = 0;                 ///< the star's clock
    int64_t Player = 0;              ///< the player who sent it
    std::string Command;             ///< its type, as held_orders names it, such as "SetStaticObjectWaypoint"
    int Target = -1;   ///< the object the game names for it (client_GetFutureCommandTargetObjectId), such as a moved
                       ///< ship's fleet; -1 when it names none
    bool Ran = false;  ///< run; false for skipped
};

/// Sets the listener for orders run or skipped, hooking the game's method the first time; an empty one stops the calls.
void OnOrderRun(std::function<void(const OrderRun &)> listener);

/// Listeners beside the one each On... call sets, for a part of a program that comes and goes: each call adds one and
/// returns its id, and StopListening removes it. They are called after the On... listener, in the order added.
int ListenShipLeft(std::function<void(const ShipLeft &)> listener);
int ListenShipArrived(std::function<void(const ShipArrived &)> listener);
int ListenOrderRun(std::function<void(const OrderRun &)> listener);
void StopListening(int id);

/// Whether this thread is inside an event's listener, where actions are refused.
bool Dispatching();

}  // namespace hslabs::unstable::events
