#include <hslabs/unstable/actions/shipments.hpp>

#include <hslabs/unstable/client/client.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/client/outcomes.hpp>
#include <hslabs/unstable/client/trade_record.hpp>

#include <algorithm>
#include <set>

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using namespace objects;

const game::MethodName IsTransportFleet{LogicCapitalShip, "IsTransportFleet", 0};
const game::MethodName TotalCapacity{LogicCapitalShip, "GetTotalCapacityIncludingCBE", 0};
const game::MethodName MaxShipmentAndArtifactCapacity{LogicGameObject, "GetMaxShipmentAndArtifactCapacity", 0};
const game::ClassName TransportItem{"Logic", "Logic", "LogicTransportItem"};
const game::MethodName IsArtifactOrRelic{TransportItem, "IsArtifactOrRelic", 0};
const game::MethodName TimeToLoad{TransportItem, "GetTimeToLoadInTicks", 0};
const game::FieldName ClientLoadingTicks{TransportItem, "client_LoadingTimerTicks"};
const game::ClassName LogicGlobals{"Logic", "Logic", "LogicGlobals"};
const game::FieldName AllShipmentInstaLoadYS{LogicGlobals, "AllShipmentInstaLoadYS"};
const game::FieldName StarOwner{names::LogicSolarSystem, "OwnerPlayerId"};
const game::ClassName LoadCommand{"Logic", "Logic", "LogicLoadJobOnFleetCommand"};
const game::MethodName NewLoad{LoadCommand, ".ctor", 2};
const game::FieldName LoadUids{LoadCommand, "m_jobUids"};
const game::ClassName UnloadCommand{"Logic", "Logic", "LogicUnloadJobFromFleetCommand"};
const game::MethodName NewUnload{UnloadCommand, ".ctor", 2};
const game::FieldName UnloadUids{UnloadCommand, "m_jobUids"};
const game::ClassName QueueCommand{"Logic", "Logic", "LogicCommandQueueArtifactForLoading"};
const game::MethodName NewQueue{QueueCommand, ".ctor", 3};
const game::MethodName FreeOutpostCapacity{UnloadCommand, "GetFreeOutpostCapacity", 1};
const game::ClassName JobItem{"Assembly-CSharp", "", "JobItem"};
const game::FieldName JobItemJob{JobItem, "m_job"};
const game::FieldName JobItemDistance{JobItem, "m_distance"};
const game::ClassName JobItemComparer{"Assembly-CSharp", "", "JobItemComparer"};
const game::MethodName NewJobItemComparer{JobItemComparer, ".ctor", 1};
const game::ClassName ClientUtils{"client_lib", "client_lib", "ClientUtils"};
const game::MethodName DisplayDistance{
    ClientUtils,
    "GetClientDisplayDistanceBetweenSolarSystemObjects",
    {"Logic.LogicGameObject", "System.Byte", "Logic.LogicStaticObject", "System.Byte"}};
const game::FieldName ObjectSystem{LogicGameObject, "m_solarSystem"};
const game::ClassName GenericList{"mscorlib", "System.Collections.Generic", "List`1"};
const game::FieldName ErrorTID{names::LogicCommand, "ErrorTID"};
const game::FieldName ErrorParam{names::LogicCommand, "ErrorStringParam1"};

std::string TextOf(game::String *text) { return text ? game::Text(text) : ""; }

PlannedShipmentOrder Refuse(std::string why, std::optional<std::string> tid = std::nullopt, std::string param = "") {
    PlannedShipmentOrder refused;
    refused.Refusal = tid ? outcomes::Text(*tid) : std::move(why);
    if (tid && !param.empty()) refused.Refusal += " [" + param + "]";
    refused.ReasonId = std::move(tid);
    return refused;
}

PlannedShipmentOrder Check(PlannedShipmentOrder order, Object *player) {
    Object *command = order.Command.Get();
    if (IsValidForPlayer(command, player) &&
        IsValidForSolarSystem(command, ShipSystem(order.Transport.Get()), names::PlayerId(player))) {
        return order;
    }
    std::string tid = TextOf(ErrorTID.Read<game::String *>(command));
    return Refuse("", tid.empty() ? "TID_CMD_FAILED_GENERIC" : tid, TextOf(ErrorParam.Read<game::String *>(command)));
}

Object *Find(const std::vector<Object *> &items, int shipment) {
    for (Object *item : items) {
        if (ShipmentUid(item) == shipment) return item;
    }
    return nullptr;
}

// The dialog's transport and the object it is docked at, or why the dialog has none (SetTransportFleet).
std::optional<PlannedShipmentOrder> CheckTransport(Object *player, Object *transport, Object *&holder) {
    if (!transport || Owner(transport) != names::PlayerId(player) || !game::Run<bool>(IsTransportFleet, transport)) {
        return Refuse("", "TID_TRADE_DLG_BRING_TRANSPORT");
    }
    holder = StaticObject(ShipSystem(transport), DockedObjectId(transport));
    if (!holder) return Refuse("the transport is not docked at a planet or station");
    return std::nullopt;
}

bool IsRelicOrArtifact(Object *item) { return game::Run<bool>(IsArtifactOrRelic, item); }

bool Contains(game::List<Object *> *list, Object *item) {
    for (int i = 0; list && i < list->size; i++) {
        if (list->items->m_Items[i] == item) return true;
    }
    return false;
}

// The room left in the transport's hold, counting the orders in flight, as the dialog counts it.
int FreeSlots(Object *transport) {
    int used = 0;
    for (Object *item : trade_record::JobsForShip(transport)) used += SlotsUsed(item);
    return game::Run<int>(TotalCapacity, transport) - used;
}

std::string Describe(Object *item) { return "shipment " + std::to_string(ShipmentUid(item)); }

// A load or unload of the shipments in one order, as the dialog's buttons build it.
PlannedShipmentOrder Several(Object *player, Object *transport, Object *holder, const std::vector<Object *> &taken,
                             bool load) {
    PlannedShipmentOrder order;
    order.Transport = game::Ref(transport);
    order.Holder = game::Ref(holder);
    order.StartsLoadingTime = false;
    std::vector<int> uids;
    for (Object *item : taken) {
        order.Shipments.emplace_back(item);
        uids.push_back(ShipmentUid(item));
    }
    order.Command = game::Handle((load ? LoadCommand : UnloadCommand).Get().CreateNewInstance());
    game::Run<void>(load ? NewLoad : NewUnload, order.Command.Get(), transport, holder);
    (load ? LoadUids : UnloadUids).Write(order.Command.Get(), NewIntList(uids));
    return Check(std::move(order), player);
}

// A shipment the dialog shows as pending: an order for it not yet run. The buttons send nothing when they reach one.
PlannedShipmentOrder Pending(Object *item) {
    return Refuse(Describe(item) + " has an order not yet run, and the dialog's button waits for it");
}

}  // namespace

std::vector<Object *> OfferedInDialogOrder(Object *holder, ShipmentSort sort) {
    std::vector<Object *> offered = trade_record::JobsForHolder(holder);
    if (offered.size() < 2) return offered;
    // The dialog's own items, sorted by the game's comparer as RefreshTradeItems sorts them. An item's distance is
    // its destination's from the holder (JobItem.RefreshDistance); an artifact's is not read.
    Object *system = ObjectSystem.Read<Object *>(holder);
    std::vector<game::Handle> items;
    game::List<Object *> *list = game::NewList(JobItem);
    auto add = GenericList.Get().GetGeneric({JobItem.Get()}).GetMethod("Add", 1).cast<void>();
    auto sortList = GenericList.Get().GetGeneric({JobItem.Get()}).GetSharedMethod("Sort", 3).cast<void>();
    game::Handle held((Object *)list);
    game::Handle comparer(JobItemComparer.Get().CreateNewInstance());
    game::Run<void>(NewJobItemComparer, comparer.Get(), static_cast<int>(sort));
    for (Object *job : offered) {
        items.emplace_back(JobItem.Get().CreateNewInstance());
        Object *item = items.back().Get();
        JobItemJob.Write(item, job);
        if (!IsRelicOrArtifact(job)) {
            Object *destination = StaticObject(system, Destination(job));
            JobItemDistance.Write<int>(
                item, game::RunStatic<int>(DisplayDistance, holder, (uint8_t)0, destination, (uint8_t)0));
        }
    }
    game::Invoke([&] {
        for (const game::Handle &item : items) add[(Object *)list](item.Get());
        sortList[(Object *)list](0, list->size, comparer.Get());
    });
    std::vector<Object *> sorted;
    for (int i = 0; i < list->size; i++) sorted.push_back(JobItemJob.Read<Object *>(list->items->m_Items[i]));
    return sorted;
}

std::vector<Object *> AboardInDialogOrder(Object *transport) {
    std::vector<Object *> aboard = trade_record::JobsForShip(transport);
    if (!IsRedStar(ShipSystem(transport))) std::reverse(aboard.begin(), aboard.end());
    return aboard;
}

PlannedShipmentOrder PlanLoadAllShipments(Object *player, Object *transport, ShipmentSort sort) {
    if (sort == ShipmentSort::NameAscending || sort == ShipmentSort::NameDescending) {
        return Refuse("the dialog's sort by name is not supported yet");
    }
    Object *holder = nullptr;
    if (auto refused = CheckTransport(player, transport, holder)) return std::move(*refused);
    int free = FreeSlots(transport);
    if (free <= 0) return Refuse("", "TID_TRADE_DLG_NOT_ENOUGH_CAPACITY");
    std::vector<Object *> taken;
    bool artifact = false;
    game::List<Object *> *offeredThere = TradeJobs(holder);
    for (Object *item : OfferedInDialogOrder(holder, sort)) {
        if (!Contains(offeredThere, item)) return Pending(item);
        int slots = SlotsUsed(item);
        if (slots > free) break;
        free -= slots;
        taken.push_back(item);
        artifact = artifact || IsRelicOrArtifact(item);
    }
    if (taken.empty()) return Refuse("", "TID_TRADE_DLG_NOT_ENOUGH_CAPACITY");
    // An artifact among them while one in flight is not aboard yet: the dialog waits.
    if (artifact) {
        game::List<Object *> *carried = CarriedJobs(transport);
        for (Object *item : trade_record::JobsForShip(transport)) {
            if (IsRelicOrArtifact(item) && !Contains(carried, item)) {
                return Refuse("", "TID_MUST_WAIT_UNTIL_ARTIFACT_LOADS");
            }
        }
    }
    return Several(player, transport, holder, taken, true);
}

PlannedShipmentOrder PlanLoadSimilarShipments(Object *player, Object *transport, ShipmentSort sort) {
    if (sort == ShipmentSort::NameAscending || sort == ShipmentSort::NameDescending) {
        return Refuse("the dialog's sort by name is not supported yet");
    }
    Object *holder = nullptr;
    if (auto refused = CheckTransport(player, transport, holder)) return std::move(*refused);
    int free = FreeSlots(transport);
    if (free <= 0) return Refuse("", "TID_TRADE_DLG_NOT_ENOUGH_CAPACITY");
    std::set<int> bound;
    for (Object *item : trade_record::JobsForShip(transport)) {
        if (!IsRelicOrArtifact(item) && Destination(item) != -1) bound.insert(Destination(item));
    }
    if (bound.empty()) return Refuse("", "TID_TRADE_DLG_NO_SIMILAR_SHIPMENTS_FOUND");
    std::vector<Object *> taken;
    game::List<Object *> *offeredThere = TradeJobs(holder);
    for (Object *item : OfferedInDialogOrder(holder, sort)) {
        if (!Contains(offeredThere, item)) return Pending(item);
        if (IsRelicOrArtifact(item) || !bound.count(Destination(item))) continue;
        int slots = SlotsUsed(item);
        if (slots > free) break;
        free -= slots;
        taken.push_back(item);
    }
    if (taken.empty()) return Refuse("", "TID_TRADE_DLG_NO_SIMILAR_SHIPMENTS_FOUND");
    return Several(player, transport, holder, taken, true);
}

PlannedShipmentOrder PlanUnloadAllShipments(Object *player, Object *transport) {
    Object *holder = nullptr;
    // With no transport the button does nothing, and says nothing.
    if (CheckTransport(player, transport, holder)) return Refuse("the dialog has no transport of the player's");
    int free = game::RunStatic<int>(FreeOutpostCapacity, holder);
    if (free <= 0) return Refuse("", "TID_CMD_FAIL_CANNOT_UNLOAD_SHIPMENT");
    std::vector<Object *> aboard = AboardInDialogOrder(transport);
    if (aboard.empty()) return Refuse("nothing is aboard the transport");
    std::vector<Object *> taken;
    game::List<Object *> *carried = CarriedJobs(transport);
    for (Object *item : aboard) {
        if (free <= 0) break;
        if (!Contains(carried, item)) return Pending(item);
        free--;
        taken.push_back(item);
    }
    if (taken.empty()) return Refuse("", "TID_CMD_FAIL_CANNOT_UNLOAD_SHIPMENT");
    return Several(player, transport, holder, taken, false);
}

PlannedShipmentOrder PlanLoadShipment(Object *player, Object *transport, int shipment) {
    Object *holder = nullptr;
    if (auto refused = CheckTransport(player, transport, holder)) return std::move(*refused);
    Object *job = Find(trade_record::JobsForHolder(holder), shipment);
    if (!job) return Refuse("shipment " + std::to_string(shipment) + " is not offered there");
    if (IsRelic(job)) return Refuse("the trade dialog does not load a relic");
    std::vector<Object *> aboard = trade_record::JobsForShip(transport);
    int used = 0;
    for (Object *item : aboard) used += SlotsUsed(item);
    if (used + SlotsUsed(job) > game::Run<int>(TotalCapacity, transport)) {
        return Refuse("", "TID_TRADE_DLG_NOT_ENOUGH_CAPACITY");
    }
    // An artifact while another aboard is still loading: queued in a Red Star, refused elsewhere.
    bool waiting = false;
    if (IsRelicOrArtifact(job)) {
        for (Object *item : aboard) {
            if (IsRelicOrArtifact(item) && ClientLoadingTicks.Read<int>(item) > 0) waiting = true;
        }
    }
    Object *system = ShipSystem(transport);
    if (waiting && !IsRedStar(system)) return Refuse("", "TID_MUST_WAIT_UNTIL_ARTIFACT_LOADS");
    PlannedShipmentOrder order;
    order.Transport = game::Ref(transport);
    order.Holder = game::Ref(holder);
    order.Shipment = game::Ref(job);
    order.Shipments.emplace_back(job);
    order.Queued = waiting;
    if (waiting) {
        order.Command = game::Handle(QueueCommand.Get().CreateNewInstance());
        game::Run<void>(NewQueue, order.Command.Get(), transport, holder, shipment);
    } else {
        order.Command = game::Handle(LoadCommand.Get().CreateNewInstance());
        game::Run<void>(NewLoad, order.Command.Get(), transport, holder);
        LoadUids.Write(order.Command.Get(), NewIntList({shipment}));
    }
    return Check(std::move(order), player);
}

PlannedShipmentOrder PlanUnloadShipment(Object *player, Object *transport, int shipment) {
    Object *holder = nullptr;
    if (auto refused = CheckTransport(player, transport, holder)) return std::move(*refused);
    Object *job = Find(trade_record::JobsForShip(transport), shipment);
    if (!job) return Refuse("shipment " + std::to_string(shipment) + " is not aboard");
    if (IsRelic(job)) return Refuse("the trade dialog does not unload a relic");
    if (static_cast<int>(trade_record::JobsForHolder(holder).size()) >=
        game::CallVirtual<int>(holder, MaxShipmentAndArtifactCapacity)) {
        return Refuse("", "TID_CMD_FAIL_CANNOT_UNLOAD_SHIPMENT");
    }
    PlannedShipmentOrder order;
    order.Transport = game::Ref(transport);
    order.Holder = game::Ref(holder);
    order.Shipment = game::Ref(job);
    order.Shipments.emplace_back(job);
    order.Command = game::Handle(UnloadCommand.Get().CreateNewInstance());
    game::Run<void>(NewUnload, order.Command.Get(), transport, holder);
    UnloadUids.Write(order.Command.Get(), NewIntList({shipment}));
    return Check(std::move(order), player);
}

ShipmentOrderResult SendShipmentOrder(Object *app, PlannedShipmentOrder plan) {
    ShipmentOrderResult result;
    result.Plan = std::move(plan);
    if (!result.Plan) return result;
    result.Sent = client::SendCommand(app, result.Plan.Command.Get());
    if (!result.Sent) {
        result.Plan.Refusal = "the game's client refused to send the order";
        return result;
    }
    RecordShipmentOrder(result.Plan);
    return result;
}

void RecordShipmentOrder(const PlannedShipmentOrder &plan) {
    Object *transport = plan.Transport.Get();
    int shipId = ObjectId(transport), holderId = ObjectId(plan.Holder.Get());
    bool loads = game::ShortClassOf(plan.Command.Get()) != "LogicUnloadJobFromFleetCommand";
    std::vector<Object *> shipments;
    for (const game::Ref &item : plan.Shipments) shipments.push_back(item.Get());
    if (plan.StartsLoadingTime) {
        // The loading time one shipment's own button starts; none in a Yellow Star when the game loads at once there,
        // and none for an unload.
        Object *system = ShipSystem(transport);
        bool atOnce = AllShipmentInstaLoadYS.Read<bool>(Globals()) && StarOwner.Read<int64_t>(system) != 0;
        for (Object *job : shipments) {
            ClientLoadingTicks.Write<int>(job, loads && !atOnce ? game::Run<int>(TimeToLoad, job) : 0);
        }
    }
    if (plan.Queued) {
        trade_record::Queued(shipId, holderId, shipments.front());
    } else if (loads) {
        trade_record::Loaded(shipId, holderId, shipments);
    } else {
        trade_record::Unloaded(shipId, holderId, shipments);
    }
}

}  // namespace hslabs::unstable::actions
