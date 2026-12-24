// A projectile's waypoint, as a player gives it in the game's UI: a rocket of the player's selected, its add-waypoint
// button (HUDButtonManager.OnAddProjectileWaypointClicked) and the object picked (OnProjectileDestinationPicked).
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

namespace hslabs::unstable::actions {

/// Plans sending the projectile fired by the ship `ship` (its owner ship's id, which the order carries) on to the
/// static object `destination` (LogicSetProjectileWaypointCommand); free. Refused as the button refuses: no such
/// projectile in flight that can still take a waypoint (its data allows one and none is set), one not the player's;
/// then by the game's own check. Sends nothing.
PlannedOrder PlanSetProjectileWaypoint(game::Object *player, game::Object *system, int ship, game::Object *destination);

}  // namespace hslabs::unstable::actions
