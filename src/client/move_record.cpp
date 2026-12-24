#include <hslabs/unstable/client/move_record.hpp>

#include <hslabs/unstable/forecast.hpp>
#include <hslabs/unstable/game_names.hpp>

#include <map>
#include <mutex>

namespace hslabs::unstable::move_record {

namespace {

using game::Object;

const game::MethodName GetCommandType{names::LogicCommand, "GetCommandType", 0};
const game::ClassName WaypointCommand{"Logic", "Logic", "LogicSetStaticObjectWaypointCommand"};
const game::FieldName WaypointShip{WaypointCommand, "m_fleetId"};
const game::ClassName CancelWaypointsCommand{"Logic", "Logic", "LogicCancelWaypointsCommand"};
const game::FieldName CancelWaypointsShip{CancelWaypointsCommand, "m_fleetId"};
const game::ClassName DepartNowCommand{"Logic", "Logic", "LogicCommandFleetDepartNow"};
const game::FieldName DepartNowShip{DepartNowCommand, "m_fleetId"};
const game::ClassName CancelDepartCommand{"Logic", "Logic", "LogicCommandFleetCancelDepart"};
const game::FieldName CancelDepartShip{CancelDepartCommand, "m_fleetId"};
const game::ClassName FlagshipCommand{"Logic", "Logic", "LogicFlagshipCommand"};
const game::FieldName FlagshipShip{FlagshipCommand, "m_fleetId"};

// What a movement command runs of the helper's record, and its ship, by the command's TYPE
// (ClientSolarSystem.PostProcessCommand), the corporation flagship's own orders with them.
std::optional<std::pair<Pending, int>> KindOf(Object *command) {
    switch (game::CallVirtual<int>(command, GetCommandType)) {
        case 15:
            return std::pair{Pending::AddWaypoint, WaypointShip.Read<int>(command)};
        case 8:
            return std::pair{Pending::ClearLastWaypoint, CancelWaypointsShip.Read<int>(command)};
        case 22:
            return std::pair{Pending::DepartNow, DepartNowShip.Read<int>(command)};
        case 21:
            return std::pair{Pending::CancelDepart, CancelDepartShip.Read<int>(command)};
        case 102:
            return std::pair{Pending::AddWaypoint, FlagshipShip.Read<int>(command)};
        case 103:
            return std::pair{Pending::ClearLastWaypoint, FlagshipShip.Read<int>(command)};
        case 101:
            return std::pair{Pending::DepartNow, FlagshipShip.Read<int>(command)};
        case 100:
            return std::pair{Pending::CancelDepart, FlagshipShip.Read<int>(command)};
        default:
            return std::nullopt;
    }
}

struct Action {
    Pending Kind;
    std::optional<PredictedWaypoint> Waypoint;
};

std::mutex lock;
std::map<int, std::vector<Action>> pending;  // by ship

// None on a copy of the star (forecast::Scheduling): the record is of the client's star.
std::vector<Action> PendingFor(int shipId) {
    if (forecast::Scheduling::Active()) return {};
    std::lock_guard guard(lock);
    auto found = pending.find(shipId);
    return found == pending.end() ? std::vector<Action>{} : found->second;
}

}  // namespace

void Sent(int shipId, Pending kind, std::optional<PredictedWaypoint> waypoint) {
    if (forecast::Scheduling::Active()) return;
    std::lock_guard guard(lock);
    pending[shipId].push_back({kind, waypoint});
}

std::vector<PredictedWaypoint> Predicted(Object *ship) {
    std::vector<PredictedWaypoint> route;
    if (game::List<objects::Waypoint> *own = objects::Waypoints(ship)) {
        for (int i = 0; i < own->size; i++) {
            const objects::Waypoint &waypoint = own->items->m_Items[i];
            route.push_back({objects::FinalWaypointObjectId(waypoint), objects::FinalPosition(waypoint)});
        }
    }
    // PendingAction.EvaluateOnWaypointList.
    for (const Action &action : PendingFor(objects::ObjectId(ship))) {
        switch (action.Kind) {
            case Pending::AddWaypoint:
                route.push_back(*action.Waypoint);
                break;
            case Pending::CancelDepart:
                if (!route.empty()) route.erase(route.begin());
                break;
            case Pending::ClearLastWaypoint:
                if (route.size() > 1) route.pop_back();
                break;
            case Pending::DepartNow:
                break;
        }
    }
    return route;
}

bool IsPreparingToDepart(Object *ship) {
    Object *travel = objects::TravelComponent(ship);
    bool preparing = objects::IsPreparingToDepart(travel) && !objects::IsTravelling(travel);
    game::List<objects::Waypoint> *own = objects::Waypoints(ship);
    int count = own ? own->size : 0;
    for (const Action &action : PendingFor(objects::ObjectId(ship))) {
        switch (action.Kind) {
            case Pending::AddWaypoint:
                count++;
                preparing = count == 1;
                break;
            case Pending::ClearLastWaypoint:
                count--;
                preparing = count == 1;
                break;
            case Pending::CancelDepart:
                count = 0;
                preparing = false;
                break;
            case Pending::DepartNow:
                preparing = false;
                break;
        }
    }
    return preparing;
}

void Processed(Object *command) {
    std::optional<std::pair<Pending, int>> kind = KindOf(command);
    if (!kind) return;
    auto [runs, shipId] = *kind;
    std::lock_guard guard(lock);
    auto found = pending.find(shipId);
    if (found == pending.end()) return;
    // ShipMoveHelper2.OnCommandProcessed: the first in flight if it is this kind, or all of them otherwise.
    std::vector<Action> &actions = found->second;
    if (!actions.empty() && actions.front().Kind == runs) {
        actions.erase(actions.begin());
    } else {
        actions.clear();
    }
    if (actions.empty()) pending.erase(found);
}

void AreaTransition() {
    std::lock_guard guard(lock);
    pending.clear();
}

}  // namespace hslabs::unstable::move_record
