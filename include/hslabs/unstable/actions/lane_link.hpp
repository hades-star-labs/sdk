// Linking two warp lane hubs, as a player does in the game's UI: the hub's link button
// (HUDButtonManager.OnLinkWarpGateClicked), offered once the player has two hubs, then the other hub picked, the cost
// in hydrogen confirmed (HUD.ShowConfirmCurrencySpendDialog, ConfirmFuelSpend).
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

namespace hslabs::unstable::actions {

/// Plans linking the player's warp lane `hub` to `other` (LogicCommandLinkWarpGateHubs), with its cost in hydrogen.
/// Refused as the button refuses: fewer than two hubs of the player's, a target that is not a hub, or the game's own
/// check of the link; and when the hydrogen is short, where the UI offers to sell some. Sends nothing.
PlannedOrder PlanLinkWarpLanes(game::Object *player, game::Object *system, game::Object *hub, game::Object *other);

/// Plans unlinking the player's warp lane `hub` from the hub it is linked to (LogicCommandUnlinkWarpGateHub), as the
/// hub's unlink button (HUDButtonManager.OnUnlinkWarpGateClicked) does once confirmed. Refused as the game refuses it:
/// a hub not linked, not yet active at both ends, or under construction. Sends nothing.
PlannedOrder PlanUnlinkWarpLane(game::Object *player, game::Object *system, game::Object *hub);

/// Plans relinking every warp lane of the star's that is unlinked (LogicCommandRelinkAllWarpGateHubs), as the star
/// dialog's relink button (YSEconomyPage.OnRelinkWarpLanesClicked) does, with its cost in hydrogen. Refused when there
/// is nothing to relink, and when the hydrogen is short, where the UI offers to sell some. Sends nothing.
PlannedOrder PlanRelinkAllWarpLanes(game::Object *player, game::Object *system);

}  // namespace hslabs::unstable::actions
