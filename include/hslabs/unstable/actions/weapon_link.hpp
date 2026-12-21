// Linking a Chain Ray to another ship's weapon, as a player does in the game's UI: the module's button
// (ModuleButton2.OnModuleButtonClicked), then the ship picked; and pressing it again while linked, which unlinks.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

namespace hslabs::unstable::actions {

/// Plans linking the weapon `module` of the player's `ship` (a Chain Ray) to the weapon of `target`
/// (LogicCommandSetWeaponLinkTarget). Refused as the button and the pick refuse: a ship the player does not control,
/// a module that does not link, one linked already (the button then unlinks), and a target the game does not take
/// (LogicCommandSetWeaponLinkTarget.ValidateTarget: an enemy, out of range, with no weapon that links, supporting or
/// already linked by as many as it takes). Sends nothing.
PlannedOrder PlanLinkWeapon(game::Object *player, game::Object *system, game::Object *ship, game::Object *module,
                            game::Object *target);

/// Plans unlinking the weapon `module` of the player's `ship` from the ship it is linked to, as pressing the module's
/// button while it is linked does. Refused when it is not linked. Sends nothing.
PlannedOrder PlanUnlinkWeapon(game::Object *player, game::Object *system, game::Object *ship, game::Object *module);

}  // namespace hslabs::unstable::actions
