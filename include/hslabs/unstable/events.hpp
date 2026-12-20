// Events: what happens in a star, told by the game's own code at the moment it happens, never found by comparing
// samples. A listener is called on the thread ticking the star, in the game's order, during the tick: it may record and
// read, and it cannot act (an action or visit made in it is refused), as the game's UI listeners do not. The events
// come from every star the process ticks, the client's and any copy a program ticks itself, so each names its star.
//
// The first event is a ship leaving a star: the game removes every ship that leaves, players' and Cerberus alike,
// through LogicSolarSystem.RemoveFleet, where it still holds the player the game credits with it.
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

/// Sets the listener for ships leaving, hooking the game's methods the first time; an empty one stops the calls.
void OnShipLeft(std::function<void(const ShipLeft &)> listener);

/// Whether this thread is inside an event's listener, where actions are refused.
bool Dispatching();

}  // namespace hslabs::unstable::events
