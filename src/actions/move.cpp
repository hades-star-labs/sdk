#include <hslabs/unstable/actions/move.hpp>

#include <hslabs/unstable/client/client.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/client/move_record.hpp>
#include <hslabs/unstable/client/outcomes.hpp>
#include <hslabs/unstable/forecast.hpp>

#include <vector>

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using namespace objects;

const game::MethodName IsRushActive{LogicCapitalShip, "IsRushActive", 3};
const game::MethodName IsCorporationFlagship{LogicCapitalShip, "IsCorporationFlagship", 0};
const game::MethodName IsMiningFleet{LogicCapitalShip, "IsMiningFleet", 0};
const game::MethodName IsLoadingShipment{LogicCapitalShip, "IsLoadingShipment", 0};
const game::MethodName GetDockedRootPosition{LogicCapitalShip, "GetDockedRootPosition", 0};
const game::MethodName IsMining{LogicMiningComponent, "get_IsMining", 0};
const game::MethodName GetDockPosition{LogicStaticObject, "GetDockPosition", 1};
const game::FieldName GenLevel{names::LogicSolarSystem, "SolarSystemGenLevel"};
const game::ClassName WaypointCommand{"Logic", "Logic", "LogicSetStaticObjectWaypointCommand"};
const game::MethodName NewWaypointCommand{WaypointCommand, ".ctor", 3};
const game::ClassName FlagshipWaypointCommand{"Logic", "Logic", "LogicCommandSetFlagshipWaypoint"};
const game::MethodName NewFlagshipWaypointCommand{FlagshipWaypointCommand, ".ctor", 2};
const game::FieldName CompositeWaypoints{WaypointCommand, "compositeWaypoints"};
const game::FieldName DelayUntilAllArtifactsLoaded{WaypointCommand, "DelayUntilAllArtifactsLoaded"};
const game::FieldName DelayIndefinitely{WaypointCommand, "DelayIndefinitely"};
const game::MethodName FuelFromCustomOrigin{WaypointCommand, "GetFuelCostFP3FromCustomOrigin", 8};
const game::MethodName FuelFromEndOfRoute{WaypointCommand, "GetFuelCostFP3_FromEndOfRouteToNewWaypoint", 5};
const game::MethodName PassesEmptySector{WaypointCommand, "PassesThroughEmptySector", 3};
const game::MethodName CheckValidityWaypointIndependent{WaypointCommand, "CheckValidity_WaypointIndependent", 2};
const game::FieldName ErrorTID{names::LogicCommand, "ErrorTID"};
const game::FieldName SkipSystemValidation{names::LogicCommand, "SkipSolarSystemValidationOnClient"};
const game::ClassName GlobalsClass{"Logic", "Logic", "LogicGlobals"};
const game::FieldName MaxWaypointsWS{GlobalsClass, "MaxWaypointsWS"};
const game::FieldName MaxWaypoints{GlobalsClass, "MaxWaypoints"};
const game::FieldName WarpLaneAutoPath{GlobalsClass, "WarpLaneAutoPath"};
const game::FieldName CValidateRouteES{GlobalsClass, "CValidateRouteES"};
const game::ClassName WarpLanePathfindingClient{"Assembly-CSharp", "", "WarpLanePathfinding"};
const game::MethodName NewPathfinding{WarpLanePathfindingClient, ".ctor", 0};
const game::MethodName FindAcceleratedPath{WarpLanePathfindingClient, "FindAcceleratedPath", 3};
const game::ClassName WaypointTravel{"Logic", "Logic", "LogicWaypointTravelComponent"};
const game::MethodName IsActiveWarpLaneSegment{WaypointTravel, "IsActiveWarpLaneSegment", 2};
const game::ClassName WarpLanePathfinding{"Logic", "Logic", "LogicWarpLanePathfinding"};
const game::MethodName CalculateFuelUseFP3ForPath{WarpLanePathfinding, "CalculateFuelUseFP3ForPath", 4};

const game::ClassName HydrogenCostCommand{"Logic", "Logic", "LogicHydrogenFPCostCommand"};
const game::FieldName HydrogenCostFP3{HydrogenCostCommand, "m_hydrogenCostFP3"};

PlannedMove Refuse(std::string why, std::optional<std::string> tid = std::nullopt) {
    PlannedMove refused;
    refused.Refusal = tid ? outcomes::Text(*tid) : std::move(why);
    refused.ReasonId = std::move(tid);
    return refused;
}

// The UI's question before a move of a ship with no route yet (AddWaypoint), answered by DepartLater.
struct Departure {
    bool UntilArtifactsLoaded = false;
    bool Indefinitely = false;
};

Departure PlanDeparture(Object *ship, Object *system, int routeLength, const MoveOptions &options) {
    Departure departure;
    if (routeLength > 0 || !IsRedStar(system)) return departure;
    if (game::Run<bool>(IsMiningFleet, ship)) {
        Object *mining = Component(ship, LogicMiningComponent);
        if (mining && game::Run<bool>(IsMining, mining)) departure.Indefinitely = options.DepartLater;
    } else if (game::Run<bool>(IsLoadingShipment, ship) && GenLevel.Read<int>(system) > 0) {
        departure.UntilArtifactsLoaded = options.DepartLater;
    }
    return departure;
}

}  // namespace

PlannedMove PlanMove(Object *ship, Object *destination, const MoveOptions &options) {
    Object *system = ShipSystem(ship);
    // The ship's route as the UI predicts it: its own with the orders in flight applied.
    std::vector<move_record::PredictedWaypoint> predicted = move_record::Predicted(ship);
    int count = static_cast<int>(predicted.size());
    Departure departure = PlanDeparture(ship, system, count, options);

    Object *globals = objects::Globals();
    int most = IsWhiteStar(system) ? MaxWaypointsWS.Read<int>(globals) : MaxWaypoints.Read<int>(globals);
    if (count >= most) {
        return Refuse("the ship's route already has the most waypoints the game allows here (" + std::to_string(most) +
                      ")");
    }
    int discount = 0;
    if (IsYellowStar(system) || IsRedStar(system)) {
        game::Run<bool>(IsRushActive, ship, system, ObjectId(destination), &discount);
    }
    int fuel = 0;
    Object *from;
    bool failed;
    const move_record::PredictedWaypoint *last = count > 0 ? &predicted.back() : nullptr;
    if (last) {
        from = StaticObject(system, last->ObjectId);
        Vector2 at = last->Position;
        failed = !game::RunStatic<bool>(FuelFromCustomOrigin, ship, at, (Object *)nullptr, destination, (uint8_t)0,
                                        &fuel, true, discount);
    } else {
        from = StaticObject(system, DockedObjectId(ship));
        failed = !game::RunStatic<bool>(FuelFromEndOfRoute, ship, destination, (uint8_t)0, &fuel, discount);
    }
    bool flagship = game::Run<bool>(IsCorporationFlagship, ship);
    if (flagship) fuel = 0;
    if (failed) return Refuse("the game has no move there: the ship is there already, or ends its route there");

    Object *path = nullptr;
    std::vector<int> pathIds;
    game::Refs pathObjects;
    if (WarpLaneAutoPath.Read<bool>(globals) && IsYellowStar(system)) {
        Object *start = from ? from : StaticObject(system, DockedObjectId(ship));
        if (start) {
            Object *finder = WarpLanePathfindingClient.Get().CreateNewInstance();
            game::Run<void>(NewPathfinding, finder);
            Object *found = game::Run<Object *>(FindAcceleratedPath, finder, system, start, destination);
            auto *list = (game::List<Object *> *)found;
            if (list && list->size < 100) {
                path = found;
                int first = -1;
                if (last && list->size > 0) {
                    Vector2 at = last->Position;
                    game::RunStatic<bool>(FuelFromCustomOrigin, ship, at, (Object *)nullptr, list->items->m_Items[0],
                                          (uint8_t)0, &first, true, discount);
                }
                fuel = game::RunStatic<int>(CalculateFuelUseFP3ForPath, ship, found, first, discount);
                for (int i = 0; i < list->size; i++) {
                    pathIds.push_back(ObjectId(list->items->m_Items[i]));
                    pathObjects.push_back(list->items->m_Items[i]);
                }
            }
        }
    }
    bool validate = CValidateRouteES.Read<bool>(globals);
    if (!path && validate) {
        Vector2 origin = last ? last->Position : game::CallVirtual<Vector2>(ship, GetDockedRootPosition);
        Vector2 dock = game::Run<Vector2>(GetDockPosition, destination, (uint8_t)0);
        if (game::RunStatic<bool>(PassesEmptySector, system, origin, dock)) {
            return Refuse("", "TID_CMD_ROUTE_EMPTY_SECTOR");
        }
    }
    PlannedMove move;
    if (flagship) {
        // SendMoveCommandWithCostFP3: the corporation's flagship moves by its own order, for no hydrogen.
        move.Command = game::Handle(FlagshipWaypointCommand.Get().CreateNewInstance());
        game::Run<void>(NewFlagshipWaypointCommand, move.Command.Get(), ship, destination);
        SkipSystemValidation.Write<bool>(move.Command.Get(), true);
        // ClientApplication.SendClientCommand checks it for the local player: an officer of the flagship's corporation.
        // On a forecast, its own player's.
        Object *app = names::ApplicationInstance.Read<Object *>(nullptr);
        const auto *scheduling = unstable::forecast::Scheduling::Active();
        Object *player = scheduling ? scheduling->Player() : app ? names::LocalPlayer.Read<Object *>(app) : nullptr;
        if (!player || !IsValidForPlayer(move.Command.Get(), player)) {
            auto *tid = ErrorTID.Read<game::String *>(move.Command.Get());
            std::string id = tid ? game::Text(tid) : "";
            return Refuse("", id.empty() ? "TID_CMD_FAILED_GENERIC" : id);
        }
        if (path) move.Path = pathObjects;
        move.Ship = game::Ref(ship);
        move.Destination = game::Ref(destination);
        return move;
    }
    move.Command = game::Handle(WaypointCommand.Get().CreateNewInstance());
    Object *command = move.Command.Get();
    game::Run<void>(NewWaypointCommand, command, ship, destination, fuel);
    // As the C# object initialiser does after the constructor: no hubs is a null list.
    CompositeWaypoints.Write(command, path ? (Object *)game::NewIntList(pathIds) : (Object *)nullptr);
    DelayUntilAllArtifactsLoaded.Write(command, departure.UntilArtifactsLoaded);
    DelayIndefinitely.Write(command, departure.Indefinitely);
    if (validate && !game::Run<bool>(CheckValidityWaypointIndependent, command, ship, Owner(ship))) {
        auto *tid = ErrorTID.Read<game::String *>(command);
        std::string id = tid ? game::Text(tid) : "";
        if (!id.empty()) return Refuse("", id);
        return Refuse("the game's check of the move refuses it");
    }
    // SendMoveCommandWithCostFP3: the UI's own checks stand for the client's star check.
    SkipSystemValidation.Write<bool>(command, true);
    move.HydrogenFP3 = fuel;
    if (path) move.Path = pathObjects;
    move.Ship = game::Ref(ship);
    move.Destination = game::Ref(destination);
    return move;
}

void RecordMove(const PlannedMove &move) {
    Object *destination = move.Destination.Get();
    move_record::Sent(ObjectId(move.Ship.Get()), move_record::Pending::AddWaypoint,
                      move_record::PredictedWaypoint{ObjectId(destination),
                                                     game::Run<Vector2>(GetDockPosition, destination, (uint8_t)0)});
}

MoveResult Move(Object *app, Object *ship, Object *destination, const MoveOptions &options) {
    MoveResult result;
    result.Plan = PlanMove(ship, destination, options);
    if (result.Plan) result.Sent = client::SendCommand(app, result.Plan.Command.Get());
    if (result.Plan && !result.Sent) result.Plan.Refusal = "the game's client refused to send the move";
    if (result.Sent) RecordMove(result.Plan);
    return result;
}

namespace {

const game::ClassName CancelWaypointsCommand{"Logic", "Logic", "LogicCancelWaypointsCommand"};
const game::ClassName CancelFlagshipWaypointCommand{"Logic", "Logic", "LogicCommandCancelFlagshipWaypoint"};
const game::MethodName NewCancelFlagshipWaypoint{CancelFlagshipWaypointCommand, ".ctor", 1};
const game::ClassName FlagshipDepartNowCommand{"Logic", "Logic", "LogicCommandFlagshipDepartNow"};
const game::MethodName NewFlagshipDepartNow{FlagshipDepartNowCommand, ".ctor", 1};
const game::ClassName CancelFlagshipDepartCommand{"Logic", "Logic", "LogicCommandCancelFlagshipDepart"};
const game::MethodName NewCancelFlagshipDepart{CancelFlagshipDepartCommand, ".ctor", 1};
const game::MethodName NewCancelWaypoints{CancelWaypointsCommand, ".ctor", 1};
const game::ClassName DepartNowCommand{"Logic", "Logic", "LogicCommandFleetDepartNow"};
const game::MethodName NewDepartNow{DepartNowCommand, ".ctor", 1};
const game::ClassName CancelDepartCommand{"Logic", "Logic", "LogicCommandFleetCancelDepart"};
const game::MethodName NewCancelDepart{CancelDepartCommand, ".ctor", 1};
const game::FieldName ErrorParam{names::LogicCommand, "ErrorStringParam1"};

PlannedRouteOrder RefuseRoute(std::string why, std::optional<std::string> tid = std::nullopt, std::string param = "") {
    PlannedRouteOrder refused;
    refused.Refusal = tid ? outcomes::Text(*tid) : std::move(why);
    if (tid && !param.empty()) refused.Refusal += " [" + param + "]";
    refused.ReasonId = std::move(tid);
    return refused;
}

// The helper's order for the ship, built by the game and checked as the client checks it.
PlannedRouteOrder Build(Object *player, Object *ship, const game::ClassName &type, const game::MethodName &make,
                        move_record::Pending kind) {
    PlannedRouteOrder order;
    order.Ship = game::Ref(ship);
    order.Kind = static_cast<int>(kind);
    order.Command = game::Handle(type.Get().CreateNewInstance());
    Object *command = order.Command.Get();
    game::Run<void>(make, command, ship);
    // As the helper sends it: the client checks it for the player only.
    SkipSystemValidation.Write<bool>(command, true);
    if (IsValidForPlayer(command, player)) return order;
    auto *tid = ErrorTID.Read<game::String *>(command);
    std::string id = tid ? game::Text(tid) : "";
    auto *param = ErrorParam.Read<game::String *>(command);
    return RefuseRoute("", id.empty() ? "TID_CMD_FAILED_GENERIC" : id, param ? game::Text(param) : "");
}

// ShipMoveHelper2 gives the corporation's flagship its own order in place of a ship's.
PlannedRouteOrder BuildFor(Object *player, Object *ship, const game::ClassName &type, const game::MethodName &make,
                           const game::ClassName &flagshipType, const game::MethodName &flagshipMake,
                           move_record::Pending kind) {
    if (game::Run<bool>(IsCorporationFlagship, ship)) return Build(player, ship, flagshipType, flagshipMake, kind);
    return Build(player, ship, type, make, kind);
}

}  // namespace

PlannedRouteOrder PlanRemoveLastWaypoint(Object *player, Object *ship) {
    if (move_record::Predicted(ship).size() <= 1) {  // ShipMoveHelper2.HasAdditionalWaypoints
        return RefuseRoute("the ship's route has no waypoint after the one it is bound for");
    }
    return BuildFor(player, ship, CancelWaypointsCommand, NewCancelWaypoints, CancelFlagshipWaypointCommand,
                    NewCancelFlagshipWaypoint, move_record::Pending::ClearLastWaypoint);
}

PlannedRouteOrder PlanDepartNow(Object *player, Object *ship) {
    if (!move_record::IsPreparingToDepart(ship)) return RefuseRoute("the ship is not waiting to depart");
    return BuildFor(player, ship, DepartNowCommand, NewDepartNow, FlagshipDepartNowCommand, NewFlagshipDepartNow,
                    move_record::Pending::DepartNow);
}

PlannedRouteOrder PlanCancelDeparture(Object *player, Object *ship) {
    if (!move_record::IsPreparingToDepart(ship)) return RefuseRoute("the ship is not waiting to depart");
    return BuildFor(player, ship, CancelDepartCommand, NewCancelDepart, CancelFlagshipDepartCommand,
                    NewCancelFlagshipDepart, move_record::Pending::CancelDepart);
}

std::optional<game::Refs> LanePath(Object *system, Object *start, Object *end) {
    Object *finder = WarpLanePathfindingClient.Get().CreateNewInstance();
    game::Run<void>(NewPathfinding, finder);
    auto *found = (game::List<Object *> *)game::Run<Object *>(FindAcceleratedPath, finder, system, start, end);
    if (!found) return std::nullopt;
    return game::Refs(found->items->m_Items, found->items->m_Items + found->size);
}

bool JumpsLane(Object *from, Object *to) { return game::RunStatic<bool>(IsActiveWarpLaneSegment, ObjectId(from), to); }

void RecordRouteOrder(const PlannedRouteOrder &order) {
    move_record::Sent(ObjectId(order.Ship.Get()), static_cast<move_record::Pending>(order.Kind));
}

RouteOrderResult SendRouteOrder(Object *app, PlannedRouteOrder plan) {
    RouteOrderResult result;
    result.Plan = std::move(plan);
    if (result.Plan) result.Sent = client::SendCommand(app, result.Plan.Command.Get());
    if (result.Plan && !result.Sent) result.Plan.Refusal = "the game's client refused to send the order";
    if (result.Sent) RecordRouteOrder(result.Plan);
    return result;
}

}  // namespace hslabs::unstable::actions
