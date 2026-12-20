// Collecting what the research station has finished researching, as a player does in the game's UI: "claim all" on
// the research screen (ResearchDialog.OnClaimAllClicked), or one finished item's "view results"
// (ArtifactActionsPopup, ResearchItem.CollectItem), offered only for an item ready to collect.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

namespace hslabs::unstable::actions {

/// Plans collecting the research at the player's `station` (a LogicSpaceBuilding with research): every finished item
/// when `slot` is -1, or the item in `slot`, refused when it is not ready to collect. Sends nothing.
PlannedOrder PlanClaimResearch(game::Object *player, game::Object *system, game::Object *station, int slot = -1);

}  // namespace hslabs::unstable::actions
