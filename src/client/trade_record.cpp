#include <hslabs/unstable/client/trade_record.hpp>

#include <hslabs/unstable/forecast.hpp>
#include <hslabs/unstable/game_names.hpp>

namespace hslabs::unstable::trade_record {

namespace {

using game::Object;

const game::ClassName Manager{"Assembly-CSharp", "", "TradeCommandManager"};
const game::MethodName Instance{Manager, "get_Instance", 0};
const game::MethodName NewManager{Manager, ".ctor", 0};
const game::FieldName StaticInstance{Manager, "s_instance"};
const game::MethodName GetAllJobsForShip{Manager, "GetAllJobsForShip", 1};
const game::MethodName GetAllJobsForStaticObject{Manager, "GetAllJobsForStaticObject", 1};
const game::MethodName OnShipmentsLoaded{Manager, "OnShipmentsLoaded", 3};
const game::MethodName OnShipmentsUnloaded{Manager, "OnShipmentsUnloaded", 3};
const game::MethodName OnArtifactAddedToQueue{Manager, "OnArtifactAddedToQueue", 3};
const game::MethodName OnCommandProcessed{Manager, "OnCommandProcessed", 3};
const game::MethodName OnAreaTransition{Manager, "OnAreaTransition", 0};
const game::ClassName TransportItem{"Logic", "Logic", "LogicTransportItem"};
const game::ClassName LoadCommand{"Logic", "Logic", "LogicLoadJobOnFleetCommand"};
const game::FieldName LoadShip{LoadCommand, "m_fleetId"};
const game::FieldName LoadHolder{LoadCommand, "m_outpostId"};
const game::FieldName LoadUids{LoadCommand, "m_jobUids"};
const game::ClassName UnloadCommand{"Logic", "Logic", "LogicUnloadJobFromFleetCommand"};
const game::FieldName UnloadShip{UnloadCommand, "m_fleetId"};
const game::FieldName UnloadHolder{UnloadCommand, "m_outpostId"};
const game::FieldName UnloadUids{UnloadCommand, "m_jobUids"};
const game::ClassName QueueCommand{"Logic", "Logic", "LogicCommandQueueArtifactForLoading"};
const game::FieldName QueueShip{QueueCommand, "m_fleetId"};
const game::FieldName QueueHolder{QueueCommand, "m_outpostId"};
const game::FieldName QueueUid{QueueCommand, "m_artifactJobUid"};
const game::MethodName GetCommandType{names::LogicCommand, "GetCommandType", 0};
const game::ClassName GenericList{"mscorlib", "System.Collections.Generic", "List`1"};
constexpr int Load = 31, Unload = 55, Queue = 96;     // the commands' TYPE
constexpr int AddShipments = 0, RemoveShipments = 1;  // TradeCommandManager.PendingAction.PendingActionType

Object *Record() { return game::RunStatic<Object *>(Instance); }

// On a copy of the star (forecast::Scheduling) the client's record is not read or written: it is of the client's star.
// An empty record of the game's own, made once and never written to, gives a copy's ships and objects what they hold
// with no order pending, as the game's record does for them.
Object *Read() {
    if (!forecast::Scheduling::Active()) return Record();
    static game::Handle empty = [] {
        Object *record = Manager.Get().CreateNewInstance();
        game::Run<void>(NewManager, record);
        return game::Handle(record);
    }();
    return empty.Get();
}

std::vector<Object *> Items(game::List<Object *> *list) {
    std::vector<Object *> items;
    for (int i = 0; list && i < list->size; i++) items.push_back(list->items->m_Items[i]);
    return items;
}

// A new List<LogicTransportItem> holding the shipments.
Object *NewItemList(const std::vector<Object *> &shipments) {
    game::List<Object *> *list = game::NewList(TransportItem);
    auto add = GenericList.Get().GetGeneric({TransportItem.Get()}).GetMethod("Add", 1).cast<void>();
    game::Invoke([&] {
        for (Object *item : shipments) add[(Object *)list](item);
    });
    return list;
}

void Processed(int shipId, int holderId, int shipSide, Object *uids) {
    Object *record = Record();
    game::Run<void>(OnCommandProcessed, record, shipId, shipSide, uids);
    game::Run<void>(OnCommandProcessed, record, holderId, shipSide == AddShipments ? RemoveShipments : AddShipments,
                    uids);
}

}  // namespace

std::vector<Object *> JobsForShip(Object *ship) {
    return Items(game::Run<game::List<Object *> *>(GetAllJobsForShip, Read(), ship));
}

std::vector<Object *> JobsForHolder(Object *holder) {
    return Items(game::Run<game::List<Object *> *>(GetAllJobsForStaticObject, Read(), holder));
}

void Loaded(int shipId, int holderId, const std::vector<Object *> &shipments) {
    if (forecast::Scheduling::Active()) return;
    game::Run<void>(OnShipmentsLoaded, Record(), shipId, holderId, NewItemList(shipments));
}

void Unloaded(int shipId, int holderId, const std::vector<Object *> &shipments) {
    if (forecast::Scheduling::Active()) return;
    game::Run<void>(OnShipmentsUnloaded, Record(), shipId, holderId, NewItemList(shipments));
}

void Queued(int shipId, int holderId, Object *artifact) {
    if (forecast::Scheduling::Active()) return;
    game::Run<void>(OnArtifactAddedToQueue, Record(), shipId, holderId, artifact);
}

void Processed(Object *command) {
    if (!StaticInstance.Read<Object *>(nullptr)) return;  // nothing recorded yet
    switch (game::CallVirtual<int>(command, GetCommandType)) {
        case Load:
            Processed(LoadShip.Read<int>(command), LoadHolder.Read<int>(command), AddShipments,
                      LoadUids.Read<Object *>(command));
            break;
        case Unload:
            Processed(UnloadShip.Read<int>(command), UnloadHolder.Read<int>(command), RemoveShipments,
                      UnloadUids.Read<Object *>(command));
            break;
        case Queue:
            Processed(QueueShip.Read<int>(command), QueueHolder.Read<int>(command), AddShipments,
                      game::NewIntList({QueueUid.Read<int>(command)}));
            break;
        default:
            break;
    }
}

void AreaTransition() {
    if (Object *record = StaticInstance.Read<Object *>(nullptr)) game::Run<void>(OnAreaTransition, record);
}

}  // namespace hslabs::unstable::trade_record
