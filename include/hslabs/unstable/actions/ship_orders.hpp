// A ship's and an object's own orders from its info dialog (ClientObjectInfoDialog), as a player gives them in the
// game's UI: rename a ship, a planet or a building (OnChangeNameClicked, then the name dialog's OK), disband a ship
// (AbandonShipClicked, then its confirmations), and switch a module's auto-activation (the Stealth and Vengeance
// checkboxes, OnStealthAutoActivatePressed and OnVengeanceAutoActivatePressed). Fitting modules from the ship's upgrade
// dialog: install a module in a slot or take one out (the add-module list's item, InstallModuleItem.OnButtonClicked)
// and swap two slots' modules (a slot dragged onto another, ModuleSlotInfo's end of drag). Building a ship from the
// shipyard's build list (ProductionListItem.OnProduceShipClicked).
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

/// Which form of a module to install: plain, or its dark or light quantum form, as the add-module item's buttons pick.
enum class ModuleForm { Plain = 0, Dark = 1, Light = 2 };

/// Plans installing a module of the data type `type` (such as "Stealth") in `slot` of the player's `ship`, at the
/// level the player has it, plain or in a quantum form (LogicInstallModuleCommand); an empty `type` takes the slot's
/// module out. Refused as the add-module list refuses: a ship it is not opened for (a drone, the flagship, one about
/// to jump), a type not of the slot's kind, not unlocked, or on the ship at that level already, a quantum form the
/// player has not researched or the module has none of, a weapon taken out; and the game's own check (the player's
/// own star, a ship not moving). Sends nothing.
PlannedOrder PlanInstallModule(game::Object *player, game::Object *system, game::Object *ship, int slot,
                               const std::string &type, ModuleForm form);

/// Plans swapping the modules of two slots of the player's `ship` (LogicCommandSwapModule), as dragging one slot onto
/// the other does. Refused by the game's own check: slots of different kinds, both empty, or the same slot. Sends
/// nothing.
PlannedOrder PlanSwapModules(game::Object *player, game::Object *system, game::Object *ship, int slot, int other);

/// Plans building a ship of the data type `type` (such as "Transport") at the player's shipyard, at the level the
/// player has researched, for credits, as the build list's item does (ProductionListItem.OnProduceShipClicked); with
/// `design` (an index into the player's saved designs; -1 for none) it is built fitted to that design, as picking the
/// design under the item does. Refused as the list refuses: no shipyard of the player's in the star, a type the list
/// does not show, a design not for the type; then the game's check, then credits short (the UI offers to buy them).
/// Sends nothing.
PlannedOrder PlanBuildShip(game::Object *player, game::Object *system, const std::string &type, int design);

}  // namespace hslabs::unstable::actions
