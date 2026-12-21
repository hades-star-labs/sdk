// Repairing a ship at once, as a player does in the game's UI: the ship's repair now button
// (HUDButtonManager.OnHealNowClicked), for a ship docked where it heals.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

namespace hslabs::unstable::actions {

/// Plans repairing the player's `ship` at once (LogicCommandRepairShipNow), with its cost in crystals. Refused when
/// the crystals are short, where the UI offers to sell some, and by the game's own check: a ship not docked where it
/// heals, whole, in combat, a drone or a flagship. Sends nothing.
PlannedOrder PlanRepairShipNow(game::Object *player, game::Object *system, game::Object *ship);

}  // namespace hslabs::unstable::actions
