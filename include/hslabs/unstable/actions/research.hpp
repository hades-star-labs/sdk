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

/// Plans finishing the research in `slot` at once (LogicCommandFinishArtifactResearchNow), as the item's rush button
/// (ResearchItem.RushItem) does once confirmed, with its cost in crystals. Refused when the crystals are short, where
/// the UI offers to sell some, and by the game's own check: an empty slot, or one ready to collect. Sends nothing.
PlannedOrder PlanFinishResearchNow(game::Object *player, game::Object *system, game::Object *station, int slot);

/// Plans finishing every research at once and collecting it all (LogicCommandFinishAndClaimAllArtifacts), as the
/// dialog's finish all button (ResearchDialog.OnFinishAllClicked) does once confirmed, with its cost in crystals.
/// Refused when it would cost nothing (the button does nothing then) and when the crystals are short. Sends nothing.
PlannedOrder PlanFinishAllResearchNow(game::Object *player, game::Object *system, game::Object *station);

/// Plans salvaging the artifact in `slot` for credits instead of researching it (LogicCommandSalvageArtifact), as the
/// item's salvage button (ResearchItem.SalvageItem) does once confirmed. Refused for an empty slot and the tutorial's
/// artifact, which the button passes over, and by the game's own check. Sends nothing.
PlannedOrder PlanSalvageResearch(game::Object *player, game::Object *system, game::Object *station, int slot);

/// Plans salvaging for credits every artifact aboard the ships docked at the `station` (LogicCommandSalvageArtifact,
/// slot -1), as the dialog's salvage all button (ResearchDialog.OnSalvageArtifactsPressed) does once confirmed.
/// Refused when they would pay nothing (the button does nothing then). Sends nothing.
PlannedOrder PlanSalvageShipArtifacts(game::Object *player, game::Object *system, game::Object *station);

/// What the artifacts aboard the ships docked at the `station` pay salvaged
/// (LogicCommandSalvageArtifact.GetSalvageAllDockedShipCRRewards).
int ShipArtifactsSalvageCredits(game::Object *station);

/// Plans swapping the research items in slots `a` and `b` (LogicCommandSwapResearchItems), as dragging one item onto
/// another in the research dialog (ResearchDialog.OnEndDragItem) does. Refused as the dialog and the game refuse it:
/// the same slot, or a slot that cannot move or be moved onto. Sends nothing.
PlannedOrder PlanSwapResearch(game::Object *player, game::Object *system, game::Object *station, int a, int b);

}  // namespace hslabs::unstable::actions
