#include <hslabs/unstable/actions/projectile.hpp>

#include "order_checks.hpp"

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using order_checks::Refuse;

const game::ClassName WaypointCommand{"Logic", "Logic", "LogicSetProjectileWaypointCommand"};
const game::MethodName NewEmptyWaypoint{WaypointCommand, ".ctor", 0};
const game::MethodName NewWaypoint{WaypointCommand, ".ctor", 2};
const game::MethodName ProjectileOf{WaypointCommand, "GetProjectileByOwnerShipId", 2};

}  // namespace

PlannedOrder PlanSetProjectileWaypoint(Object *player, Object *system, int ship, Object *destination) {
    if (!player || !system) return Refuse("no star");
    if (!destination || !game::IsA(destination, objects::LogicStaticObject)) return Refuse("not a place in the star");
    // The game's own search for the projectile the order names: the ship's, with a waypoint still to set, which is
    // the button's condition too (SelectionBarActionButtons.CreateProjectileIcons).
    game::Handle finder(WaypointCommand.Get().CreateNewInstance());
    game::Run<void>(NewEmptyWaypoint, finder.Get());
    Object *projectile = game::Run<Object *>(ProjectileOf, finder.Get(), ship, system);
    if (!projectile) return Refuse("no projectile of that ship's in flight can take a waypoint");
    if (objects::Owner(projectile) != names::PlayerId(player)) return Refuse("the projectile is not the player's");
    PlannedOrder plan;
    plan.Command = game::Handle(WaypointCommand.Get().CreateNewInstance());
    game::Run<void>(NewWaypoint, plan.Command.Get(), projectile, destination);
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace hslabs::unstable::actions
