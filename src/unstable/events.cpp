#include <hslabs/unstable/events.hpp>

#include <hslabs/common/log.hpp>
#include <hslabs/unstable/client/held_orders.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>

#include <exception>
#include <map>
#include <mutex>
#include <utility>
#include <vector>

namespace hslabs::unstable::events {

namespace {

using game::Object;

const game::MethodName RemoveFleet{names::LogicSolarSystem, "RemoveFleet", 4};
const game::MethodName DestroyFromCombat{objects::LogicCapitalShip, "DestroyFromCombat", 0};
const game::MethodName DestroyFleet{objects::LogicCapitalShip, "DestroyFleet", 1};
const game::FieldName LastDamager{objects::LogicCapitalShip, "LastDamagerPlayerId"};
const game::ClassName CommandManager{"Logic", "Logic", "LogicCommandManager"};
const game::MethodName ExecuteCommand{CommandManager, "ExecuteCommand", 2};
const game::FieldName ManagerSystem{CommandManager, "m_solarSystem"};
const game::FieldName CommandPlayer{names::LogicCommand, "m_playerId"};
const game::MethodName TargetObject{names::LogicCommand, "client_GetFutureCommandTargetObjectId", 0};
const game::FieldName Loading{names::LogicSolarSystem, "m_loading"};
const game::MethodName AddShip{names::LogicSolarSystem, "AddShip", 4};
const game::MethodName SpawnShip{names::LogicSolarSystem, "SpawnShip", 11};
const game::ClassName ProductionComponent{"Logic", "Logic", "LogicShipProductionComponent"};
const game::MethodName ProduceShip{ProductionComponent, "ProduceShip", 3};
const game::ClassName IncomingJump{"Logic", "Logic", "LogicAddIncomingJumpFleetCommand"};
const game::MethodName ExecuteIncomingJump{IncomingJump, "ExecuteForSolarSystem", 1};
const game::ClassName AddFlagshipCommand{"Logic", "Logic", "LogicCommandAddFlagship"};
const game::MethodName ExecuteAddFlagship{AddFlagshipCommand, "ExecuteForSolarSystem", 1};
const game::ClassName QuantumStarData{"Logic", "Logic", "LogicQuantumStarInstanceData"};
const game::MethodName SetFlagshipStatus{QuantumStarData, "SetFlagshipStatus", 4};

void *originalRemoveFleet, *originalDestroyFromCombat, *originalDestroyFleet, *originalAddShip, *originalExecuteCommand;

std::mutex lock;
std::function<void(const ShipLeft &)> shipLeft;
std::function<void(const ShipArrived &)> shipArrived;
std::function<void(const OrderRun &)> orderRun;
bool hooked = false, hookedArrivals = false, hookedOrders = false;
std::map<int, std::function<void(const ShipLeft &)>> extraLeft;
std::map<int, std::function<void(const ShipArrived &)>> extraArrived;
std::map<int, std::function<void(const OrderRun &)>> extraOrders;
int nextId = 1;

// The On... listener and those added beside it, as one (empty when there are none); called under `lock`.
template <typename Event>
std::function<void(const Event &)> Combined(const std::function<void(const Event &)> &first,
                                            const std::map<int, std::function<void(const Event &)>> &extra) {
    if (extra.empty()) return first;
    std::vector<std::function<void(const Event &)>> all;
    if (first) all.push_back(first);
    for (const auto &[id, listener] : extra) all.push_back(listener);
    return [all](const Event &event) {
        for (const auto &listener : all) {
            try {
                listener(event);
            } catch (const std::exception &error) {
                log::Line(std::string("LOCAL: an event's listener failed: ") + error.what());
            }
        }
    };
}

thread_local int dispatching = 0;
// The ship this thread's DestroyFromCombat or DestroyFleet was last called for: its removal, if it comes, is that.
thread_local Object *destroyedInCombat = nullptr;
thread_local Object *destroyedOtherwise = nullptr;
// Its LastDamagerPlayerId as DestroyFleet began: the method clears it on awarding a Quantum Star's influence.
thread_local Object *creditedShip = nullptr;
thread_local int64_t credited = 0;

template <typename Event>
void Dispatch(const std::function<void(const Event &)> &listener, const Event &event) {
    dispatching++;
    try {
        listener(event);
    } catch (...) {
        dispatching--;
        throw;
    }
    dispatching--;
}

Departure HowItLeft(Object *ship, bool fromJumpingAway, bool fromDisband) {
    Departure how = Departure::Removed;
    if (fromDisband) {
        how = Departure::Disbanded;
    } else if (fromJumpingAway) {
        how = Departure::JumpedAway;
    } else if (ship == destroyedInCombat) {
        how = Departure::Destroyed;
    } else if (ship == destroyedOtherwise) {
        how = Departure::Expired;
    }
    if (ship == destroyedInCombat) destroyedInCombat = nullptr;
    if (ship == destroyedOtherwise) destroyedOtherwise = nullptr;
    return how;
}

void RemoveFleetHook(Object *system, Object *ship, bool decreasePlayerFleetSize, bool fromJumpingAway,
                     bool fromDisband) {
    try {
        Departure how = HowItLeft(ship, fromJumpingAway, fromDisband);
        std::function<void(const ShipLeft &)> listener;
        {
            std::lock_guard guard(lock);
            listener = Combined(shipLeft, extraLeft);
        }
        int64_t creditedHere = ship == creditedShip ? credited : 0;
        if (ship == creditedShip) creditedShip = nullptr;
        if (listener && system && ship) {
            ShipLeft left;
            left.System = system;
            left.Star = names::SolarSystemId.Read<int64_t>(system);
            left.Subtick = names::CurrentSubtick(system);
            left.Ship = objects::ObjectId(ship);
            left.Owner = objects::Owner(ship);
            left.Type = objects::NameOfData(objects::ShipData(ship)).value_or("");
            left.Drone = objects::IsDrone(ship);
            left.LastDamager = LastDamager.Read<int64_t>(ship);
            if (creditedHere != 0) left.LastDamager = creditedHere;
            left.How = how;
            Dispatch(listener, left);
        }
    } catch (const std::exception &error) {
        log::Line(std::string("LOCAL: the listener for a ship leaving failed: ") + error.what());
    }
    [[clang::musttail]] return reinterpret_cast<void (*)(Object *, Object *, bool, bool, bool)>(originalRemoveFleet)(
        system, ship, decreasePlayerFleetSize, fromJumpingAway, fromDisband);
}

// How a ship came, by the method that called AddShip.
Arrival HowItCame(uintptr_t caller) {
    static const uintptr_t jumpedIn[] = {(uintptr_t)ExecuteIncomingJump.Code(), (uintptr_t)ExecuteAddFlagship.Code(),
                                         (uintptr_t)SetFlagshipStatus.Code()};
    static const uintptr_t built = (uintptr_t)ProduceShip.Code(), spawned = (uintptr_t)SpawnShip.Code();
    uintptr_t start = game::CodeStart(caller);
    for (uintptr_t code : jumpedIn) {
        if (start == code) return Arrival::JumpedIn;
    }
    if (start == built) return Arrival::Built;
    if (start == spawned) return Arrival::Spawned;
    return Arrival::Placed;
}

void AddShipHook(Object *system, Object *ship, bool duringLoad, Object *dockWith, uint8_t dockAngle) {
    auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    bool known = system && ship && objects::ShipSystem(ship) == system;
    reinterpret_cast<void (*)(Object *, Object *, bool, Object *, uint8_t)>(originalAddShip)(system, ship, duringLoad,
                                                                                             dockWith, dockAngle);
    try {
        std::function<void(const ShipArrived &)> listener;
        {
            std::lock_guard guard(lock);
            listener = Combined(shipArrived, extraArrived);
        }
        // Added now, not already there, and not as the star loads.
        if (!listener || !system || !ship || known || duringLoad || Loading.Read<bool>(system)) return;
        if (objects::ShipSystem(ship) != system) return;
        ShipArrived came;
        came.System = system;
        came.Star = names::SolarSystemId.Read<int64_t>(system);
        came.Subtick = names::CurrentSubtick(system);
        came.Ship = objects::ObjectId(ship);
        came.Owner = objects::Owner(ship);
        came.Type = objects::NameOfData(objects::ShipData(ship)).value_or("");
        came.Drone = objects::IsDrone(ship);
        came.How = HowItCame(caller);
        Dispatch(listener, came);
    } catch (const std::exception &error) {
        log::Line(std::string("LOCAL: the listener for a ship arriving failed: ") + error.what());
    }
}

bool ExecuteCommandHook(Object *manager, Object *command, int subtick) {
    std::function<void(const OrderRun &)> listener;
    {
        std::lock_guard guard(lock);
        listener = Combined(orderRun, extraOrders);
    }
    OrderRun order;
    try {
        if (listener && manager && command) {
            order.System = ManagerSystem.Read<Object *>(manager);
            order.Star = order.System ? names::SolarSystemId.Read<int64_t>(order.System) : 0;
            order.Subtick = subtick;
            order.Player = CommandPlayer.Read<int64_t>(command);
            order.Command = held_orders::CommandName(command);
            order.Target = game::CallVirtual<int>(command, TargetObject);
        }
    } catch (const std::exception &error) {
        log::Line(std::string("LOCAL: reading an order for its listener failed: ") + error.what());
        listener = nullptr;
    }
    bool ran = reinterpret_cast<bool (*)(Object *, Object *, int)>(originalExecuteCommand)(manager, command, subtick);
    if (listener && order.System) {
        try {
            order.Ran = ran;
            Dispatch(listener, order);
        } catch (const std::exception &error) {
            log::Line(std::string("LOCAL: the listener for an order failed: ") + error.what());
        }
    }
    return ran;
}

void DestroyFromCombatHook(Object *ship) {
    destroyedInCombat = ship;
    [[clang::musttail]] return reinterpret_cast<void (*)(Object *)>(originalDestroyFromCombat)(ship);
}

void DestroyFleetHook(Object *ship, bool fromDisband) {
    if (ship != destroyedInCombat) destroyedOtherwise = ship;
    creditedShip = ship;
    credited = ship ? LastDamager.Read<int64_t>(ship) : 0;
    [[clang::musttail]] return reinterpret_cast<void (*)(Object *, bool)>(originalDestroyFleet)(ship, fromDisband);
}

}  // namespace

namespace {

// The hooks each kind of event needs, once; called under `lock`.
void HookLeaving() {
    if (hooked) return;
    game::HookAddress(DestroyFromCombat, (void *)DestroyFromCombatHook, &originalDestroyFromCombat);
    game::HookAddress(DestroyFleet, (void *)DestroyFleetHook, &originalDestroyFleet);
    game::HookAddress(RemoveFleet, (void *)RemoveFleetHook, &originalRemoveFleet);
    hooked = true;
}
void HookArrivals() {
    if (hookedArrivals) return;
    game::HookAddress(AddShip, (void *)AddShipHook, &originalAddShip);
    hookedArrivals = true;
}
void HookOrders() {
    if (hookedOrders) return;
    game::HookAddress(ExecuteCommand, (void *)ExecuteCommandHook, &originalExecuteCommand);
    hookedOrders = true;
}

}  // namespace

void OnShipLeft(std::function<void(const ShipLeft &)> listener) {
    std::lock_guard guard(lock);
    if (listener) HookLeaving();
    shipLeft = std::move(listener);
}

void OnShipArrived(std::function<void(const ShipArrived &)> listener) {
    std::lock_guard guard(lock);
    if (listener) HookArrivals();
    shipArrived = std::move(listener);
}

void OnOrderRun(std::function<void(const OrderRun &)> listener) {
    std::lock_guard guard(lock);
    if (listener) HookOrders();
    orderRun = std::move(listener);
}

int ListenShipLeft(std::function<void(const ShipLeft &)> listener) {
    std::lock_guard guard(lock);
    HookLeaving();
    extraLeft[nextId] = std::move(listener);
    return nextId++;
}

int ListenShipArrived(std::function<void(const ShipArrived &)> listener) {
    std::lock_guard guard(lock);
    HookArrivals();
    extraArrived[nextId] = std::move(listener);
    return nextId++;
}

int ListenOrderRun(std::function<void(const OrderRun &)> listener) {
    std::lock_guard guard(lock);
    HookOrders();
    extraOrders[nextId] = std::move(listener);
    return nextId++;
}

void StopListening(int id) {
    std::lock_guard guard(lock);
    extraLeft.erase(id);
    extraArrived.erase(id);
    extraOrders.erase(id);
}

bool Dispatching() { return dispatching > 0; }

}  // namespace hslabs::unstable::events
