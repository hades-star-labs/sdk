// A ship's and an object's own orders from its info dialog (ClientObjectInfoDialog), as a player gives them in the
// game's UI: rename a ship, a planet or a building (OnChangeNameClicked, then the name dialog's OK), disband a ship
// (AbandonShipClicked, then its confirmations), and switch a module's auto-activation (the Stealth and Vengeance
// checkboxes, OnStealthAutoActivatePressed and OnVengeanceAutoActivatePressed).
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

#include <string>

namespace hslabs::unstable::actions {

/// Plans renaming the player's `ship` (LogicChangeFleetNameCommand). Refused as the dialog refuses: a drone or the
/// corporation's flagship, which have no rename button, a ship below the level that may be renamed, the name it has
/// already (the dialog sends nothing then); and the game's own check (3 to 16 characters). Sends nothing.
PlannedOrder PlanRenameShip(game::Object *player, game::Object *system, game::Object *ship, const std::string &name);

/// Plans renaming the player's planet or building `object` (LogicChangeStaticObjectNameCommand). Refused as the
/// dialog refuses: not the player's, or one the game does not let be renamed; the name it shows already; and the
/// game's own check (3 to 16 characters). Sends nothing.
PlannedOrder PlanRenameObject(game::Object *player, game::Object *system, game::Object *object,
                              const std::string &name);

/// Plans disbanding the player's `ship` (LogicDisbandFleetCommand): the ship is gone. Refused as the abandon button
/// is missing: the corporation's flagship, a ship about to jump or only for the White Star, in a Blue Star, or a
/// player below the level that unlocks it; and the game's own check. Sends nothing.
PlannedOrder PlanDisbandShip(game::Object *player, game::Object *system, game::Object *ship);

/// Plans switching the auto-activation of the module in `slot` of the player's `ship` on or off
/// (LogicCommandSetModulaAutoActivate). The dialog offers it for Stealth and Vengeance only. Refused for another
/// module, a ship the dialog offers none for (the flagship, about to jump), and when it is already as asked (the
/// checkbox shows it so). Sends nothing.
PlannedOrder PlanSetModuleAutoActivate(game::Object *player, game::Object *system, game::Object *ship, int slot,
                                       bool on);

}  // namespace hslabs::unstable::actions
