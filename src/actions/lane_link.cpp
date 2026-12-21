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
        return Refuse("", text.empty() ? "TID_CMD_FAILED_SS" : text);
    }
    if (objects::StoredHydrogenFP3(player) < plan.HydrogenFP3) return Refuse("not enough hydrogen");
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace hslabs::unstable::actions
