// A building's own orders, as a player gives them in the game's UI: upgrade it (the info dialog's upgrade button,
// ClientObjectInfoDialog with its upgrade screen, or the trade station list's, TradeStationListItem), finish its
// construction or upgrade at once (HUDButtonManager.OnSpeedUpBuildingConstruction), and cancel its construction
// (HUDButtonManager.OnCancelBuildClicked).
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

namespace hslabs::unstable::actions {

/// Plans upgrading the player's `building` a level (LogicUpgradeBuildingCommand), with its cost in credits. Refused
/// as the button refuses: the game's own check of the upgrade, then credits short, where the UI offers to sell some.
/// Sends nothing.
PlannedOrder PlanUpgradeBuilding(game::Object *player, game::Object *system, game::Object *building);

/// Plans finishing the construction or upgrade of the player's `building` at once (LogicSpeedUpConstructionCommand),
/// with its cost in crystals. Refused when there is no time left to buy, when the crystals are short (the UI offers
/// to sell some), and by the game's own check. Sends nothing.
PlannedOrder PlanFinishConstructionNow(game::Object *player, game::Object *system, game::Object *building);

/// Plans cancelling the construction of the player's `building` (LogicCancelBuildingConstructionCommand), which
/// refunds part of its cost. Refused by the game's own check: a building not under construction, or one whose
/// construction cannot be cancelled. Sends nothing.
PlannedOrder PlanCancelConstruction(game::Object *player, game::Object *system, game::Object *building);

}  // namespace hslabs::unstable::actions
