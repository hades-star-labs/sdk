// Buying a building, as a player does in the game's UI: the build list's item (ProductionListItem.OnBuildingClicked),
// then the place picked (HUD.ApplyBuildingPlacement), and for a building bought in pairs (warp lane hubs) the second
// place. A building's own orders: upgrade it (the info dialog's upgrade button,
// ClientObjectInfoDialog with its upgrade screen, or the trade station list's, TradeStationListItem), finish its
// construction or upgrade at once (HUDButtonManager.OnSpeedUpBuildingConstruction), cancel its construction
// (HUDButtonManager.OnCancelBuildClicked), and move it (HUDButtonManager.OnMoveBuilding, then the place tapped in
// HUD.ApplyBuildingPlacement). Whether the game takes a place for a new building, apart from the build list's limits.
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

/// Plans moving the player's `building` to `to`, in the game's units (LogicCommandMoveBuilding), with its cost in
/// hydrogen: one more sector than the sectors it crosses, times the type's cost a sector. Refused as the button and
/// the place tapped refuse: a building being built or upgraded, or one of a type that does not move; a warp lane hub
/// whose lane is opening; a place the game does not take (LogicCommandMoveBuilding.IsValidBuildingMoveLocation: a
/// sector with Cerberus, the star's sector, a full sector, too near the star or another object, a sector edge); then
/// hydrogen short, where the UI offers to buy some; and the game's own check. Sends nothing.
PlannedOrder PlanMoveBuilding(game::Object *player, game::Object *system, game::Object *building, objects::Vector2 to);

/// Plans starting the player's Star Harvester in the star (LogicCommandActivateStarHarvester), as its button does
/// (HUDButtonManager.OnActivateStarHarvesterClicked); free. Refused as the button refuses: no harvester of the
/// player's, one being built, one cooling down; then by the game's own check (the player's Yellow Star, a harvester not
/// running, a Short Range Scanner to collect with). Sends nothing.
PlannedOrder PlanActivateStarHarvester(game::Object *player, game::Object *system);

/// Whether the game takes `at` as the place of a new building of the data type `type`, as the placement checks each
/// place tapped (LogicBuySpaceBuildingCommand.IsValidBuildingLocation): the game's text id for the refusal (TID_...),
/// or nothing when it takes the place. Only the place: the build list's limits (how many of the type, the planet or
/// scanner level, credits) are PlanBuyBuilding's.
std::optional<std::string> BuildingPlaceRefused(game::Object *player, game::Object *system, const std::string &type,
                                                objects::Vector2 at);

}  // namespace hslabs::unstable::actions
