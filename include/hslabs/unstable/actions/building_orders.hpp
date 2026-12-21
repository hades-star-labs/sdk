// Buying a building, as a player does in the game's UI: the build list's item (ProductionListItem.OnBuildingClicked),
// then the place picked (HUD.ApplyBuildingPlacement), and for a building bought in pairs (warp lane hubs) the second
// place. A building's own orders: upgrade it (the info dialog's upgrade button,
// ClientObjectInfoDialog with its upgrade screen, or the trade station list's, TradeStationListItem), finish its
// construction or upgrade at once (HUDButtonManager.OnSpeedUpBuildingConstruction), and cancel its construction
// (HUDButtonManager.OnCancelBuildClicked).
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>
#include <hslabs/unstable/game_objects.hpp>

#include <optional>
#include <string>

namespace hslabs::unstable::actions {

/// Plans buying a building of the data type `type` (such as "ShortRangeScanner") at `at`, in the game's units
/// (LogicBuySpaceBuildingCommand), with its cost in credits; a building bought in pairs takes its `second` place too.
/// Refused as the build list and the placement refuse: a type the list does not offer in this star, one locked (the
/// planet level or the game's own limit), a cost over the credits the player can hold, a Blue Star scanner with no
/// anomaly; credits short, where the UI offers to sell some; a place the game does not take, a second place missing
/// or too near the first; and the game's own check. Sends nothing.
PlannedOrder PlanBuyBuilding(game::Object *player, game::Object *system, const std::string &type, objects::Vector2 at,
                             std::optional<objects::Vector2> second = std::nullopt);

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
