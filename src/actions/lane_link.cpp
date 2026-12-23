#include <hslabs/unstable/actions/lane_link.hpp>

#include "order_checks.hpp"

namespace hslabs::unstable::actions {

namespace {

using game::Object;

const game::MethodName IsWarpLane{objects::LogicSpaceBuilding, "IsWarpLane", 0};
const game::ClassName LinkHubs{"Logic", "Logic", "LogicCommandLinkWarpGateHubs"};
const game::MethodName NewLinkHubs{LinkHubs, ".ctor", 2};
const game::MethodName LinkFuelCost{LinkHubs, "GetFuelCost", 2};
const game::FieldName ErrorTID{names::LogicCommand, "ErrorTID"};
const game::ClassName UnlinkHub{"Logic", "Logic", "LogicCommandUnlinkWarpGateHub"};
const game::MethodName NewUnlinkHub{UnlinkHub, ".ctor", 1};
const game::ClassName RelinkAll{"Logic", "Logic", "LogicCommandRelinkAllWarpGateHubs"};
const game::MethodName NewRelinkAll{RelinkAll, ".ctor", 1};
const game::MethodName RelinkCost{RelinkAll, "ComputeNumLanesAndFuelCost", 3};

bool IsHub(Object *item) {
    return item && game::IsA(item, objects::LogicSpaceBuilding) && game::Run<bool>(IsWarpLane, item);
}

}  // namespace

PlannedOrder PlanLinkWarpLanes(Object *player, Object *system, Object *hub, Object *other) {
    using order_checks::Refuse;
    if (!player || !system) return Refuse("no star");
    int64_t playerId = names::PlayerId(player);
    // The link button is on the player's own hub.
    if (!IsHub(hub) || objects::Owner(hub) != playerId) return Refuse("not a warp lane hub of the player's");
    int hubs = 0;
    for (Object *item : objects::StaticObjects(system)) {
        if (IsHub(item) && objects::Owner(item) == playerId) hubs++;
    }
    if (hubs < 2) return Refuse("", "TID_CANNOT_LINK_WARP_LANE_NEED_TWO_ENDPOINTS");
    if (!IsHub(other)) return Refuse("", "TID_HUD_CANNOT_LINK_WARP_LANE_TO_THIS_OBJECT");
    int cost = game::RunStatic<int>(LinkFuelCost, hub, other);
    PlannedOrder plan;
    plan.Command = game::Handle(LinkHubs.Get().CreateNewInstance());
    game::Run<void>(NewLinkHubs, plan.Command.Get(), hub, other);
    plan.HydrogenFP3 = cost * objects::FuelFPUnit();
    // The button checks the link against the star before it asks for the hydrogen.
    if (!objects::IsValidForSolarSystem(plan.Command.Get(), system, playerId)) {
        game::String *tid = ErrorTID.Read<game::String *>(plan.Command.Get());
        std::string text = tid ? game::Text(tid) : "";
        PlannedOrder refused = Refuse("", text.empty() ? "TID_CMD_FAILED_SS" : text);
        refused.HydrogenFP3 = plan.HydrogenFP3;
        return refused;
    }
    // HUD.ConfirmFuelSpend: the UI offers hydrogen for sale instead of sending.
    if (objects::StoredHydrogenFP3(player) < plan.HydrogenFP3) {
        PlannedOrder refused = Refuse("not enough hydrogen");
        refused.HydrogenFP3 = plan.HydrogenFP3;
        return refused;
    }
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanUnlinkWarpLane(Object *player, Object *system, Object *hub) {
    using order_checks::Refuse;
    if (!player || !system) return Refuse("no star");
    if (!IsHub(hub) || objects::Owner(hub) != names::PlayerId(player)) {
        return Refuse("not a warp lane hub of the player's");
    }
    PlannedOrder plan;
    plan.Command = game::Handle(UnlinkHub.Get().CreateNewInstance());
    game::Run<void>(NewUnlinkHub, plan.Command.Get(), hub);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanRelinkAllWarpLanes(Object *player, Object *system) {
    using order_checks::Refuse;
    if (!player || !system) return Refuse("no star");
    int lanes = 0, cost = 0;
    game::RunStatic<void>(RelinkCost, system, &lanes, &cost);
    // The star dialog shows the button only with a lane to relink, and it does nothing while the relink costs nothing.
    if (lanes <= 0 || cost <= 0) return Refuse("no warp lane to relink");
    PlannedOrder plan;
    plan.Command = game::Handle(RelinkAll.Get().CreateNewInstance());
    game::Run<void>(NewRelinkAll, plan.Command.Get(), cost);
    plan.HydrogenFP3 = cost * objects::FuelFPUnit();
    // HUD.ConfirmFuelSpend: the UI offers hydrogen for sale instead of sending.
    if (objects::StoredHydrogenFP3(player) < plan.HydrogenFP3) {
        PlannedOrder refused = Refuse("not enough hydrogen");
        refused.HydrogenFP3 = plan.HydrogenFP3;
        return refused;
    }
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace hslabs::unstable::actions
