// Your star's diplomacy permissions, as a player gives them in the game's UI: a switch in a contact's diplomacy panel
// (PlayerDiplomacyOptionsPanel.OnPermissionSwitchClicked), which sets the permissions of the star for every contact.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

#include <cstdint>

namespace hslabs::unstable::actions {

/// The panel's switches: picking up artifacts in your star, and dropping them off.
enum class ArtifactPermission { PickUp, DropOff };

/// Plans switching `permission` of the player's star to `allow` from the panel of `contact`, a player the player has
/// diplomatic relations with (LogicCommandSetDiploPermissions, with the other switch as it is and mining off, as the
/// panel sends it); free. Refused as the panel refuses: no relations with the contact, a switch already as asked;
/// then by the game's own check (the player's own Yellow Star). Sends nothing.
PlannedOrder PlanSetArtifactPermission(game::Object *player, game::Object *system, int64_t contact,
                                       ArtifactPermission permission, bool allow);

}  // namespace hslabs::unstable::actions
