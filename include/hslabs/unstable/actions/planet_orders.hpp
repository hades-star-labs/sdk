// A planet's orders, as a player gives them in the game's UI: colonise one (the selection bar's colonise button,
// HUDButtonManager.OnColonizeClicked), upgrade one of the player's (the upgrade screen's button,
// ClientObjectInfoDialog, or the planet list's, PlanetListItem.OnStartUpgradeButtonClicked), and finish its
// colonising or upgrade at once (HUDButtonManager.OnFinishPlanetUpgrade).
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

namespace hslabs::unstable::actions {

/// Plans colonising `planet` (LogicColonizePlanetCommand), with its cost in credits. Refused as the button and the
/// game refuse: a planet not free in the player's own Yellow Star, or already being colonised; no ship of the
/// player's docked at it; then credits short, where the UI offers to sell some. Sends nothing.
PlannedOrder PlanColonizePlanet(game::Object *player, game::Object *system, game::Object *planet);

/// Plans upgrading the player's `planet` a level (LogicUpgradePlanetCommand), with its cost in credits. Refused as
/// the button and the game refuse: not the player's, being colonised or upgraded, at its last level, a Red Star
/// scanner below the level the next one needs; then credits short, where the UI offers to sell some. Sends nothing.
PlannedOrder PlanUpgradePlanet(game::Object *player, game::Object *system, game::Object *planet);

/// Plans finishing the colonising or upgrade of the player's `planet` at once (LogicSpeedUpPlanetUpgradeCommand),
/// with its cost in crystals. Refused when nothing is under way there, when the crystals are short (the UI offers to
/// sell some), and by the game's own check. Sends nothing.
PlannedOrder PlanFinishPlanetUpgradeNow(game::Object *player, game::Object *system, game::Object *planet);

}  // namespace hslabs::unstable::actions
