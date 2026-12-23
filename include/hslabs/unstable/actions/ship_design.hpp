// Refitting a ship from a saved design, as a player does in the game's UI: the ship's replace loadout button
// (ShipUpgradeDialog.OnReplaceShipDesignPressed), shown where the game allows a refit
// (LogicCommandReplaceShipModulesFromDesign.IsValidCommandForShip), then one of the player's designs for that ship type
// picked from the list (ReplaceShipDesignDialog, CustomShipDesignListItem.OnItemClicked).
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

#include <vector>

namespace hslabs::unstable::actions {

/// The player's saved designs (LogicShipDesign), in the design library's order; none for no player.
std::vector<game::Object *> Designs(game::Object *player);

/// The player's saved designs (LogicShipDesign) the list offers for the ship: those for its ship type, by their index
/// in the player's design library.
std::vector<int> DesignsForShip(game::Object *player, game::Object *ship);

/// Plans refitting the player's `ship` from the design at `design` in the player's design library
/// (LogicCommandReplaceShipModulesFromDesign). Refused where the game offers no refit, for a design the list does not
/// offer for the ship, and by the game's own checks. Sends nothing.
PlannedOrder PlanRefitFromDesign(game::Object *player, game::Object *system, game::Object *ship, int design);
/// The same, for one of the player's designs (a LogicShipDesign in the player's design library).
PlannedOrder PlanRefitFromDesign(game::Object *player, game::Object *system, game::Object *ship, game::Object *design);

}  // namespace hslabs::unstable::actions
