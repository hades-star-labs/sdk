#include <hslabs/unstable/actions/artifact_storage.hpp>

#include <hslabs/unstable/client/client.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/client/outcomes.hpp>

#include <algorithm>

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using namespace objects;

const game::FieldName ObjectSystem{LogicGameObject, "m_solarSystem"};
const game::FieldName ObjectData{LogicGameObject, "m_data"};
const game::FieldName HexGrid{names::LogicSolarSystem, "HexGrid"};
const game::ClassName LogicHexGridMap{"Logic", "Logic", "LogicHexGridMap"};
const game::MethodName SectorAtPosition{LogicHexGridMap, "GetSectorAtPosition", 1};
const game::ClassName LogicSector{"Logic", "Logic", "LogicSector"};
const game::FieldName SectorShips{LogicSector, "SortedShips"};
const game::MethodName IsTransportFleet{LogicCapitalShip, "IsTransportFleet", 0};
const game::ClassName ArtifactStorage{"Logic", "Logic", "LogicArtifactStorageComponent"};
const game::FieldName StoredArtifacts{ArtifactStorage, "m_lstStoredArtifacts"};
const game::ClassName StoredArtifact{ArtifactStorage, "StoredArtifact"};
const game::FieldName StoredItem{StoredArtifact, "TransportItem"};
const game::FieldName PickupDisabled{StoredArtifact, "DisablePickup"};
const game::MethodName ManagedStorage{ArtifactStorage, "GetStorageManagedByPlayer", 2};
const game::ClassName SwapCommand{"Logic", "Logic", "LogicCommandSwapStorageItems"};
const game::FieldName SwapA{SwapCommand, "ItemAIndex"};
const game::FieldName SwapB{SwapCommand, "ItemBIndex"};
const game::ClassName LockCommand{"Logic", "Logic", "LogicCommandSetStorageItemLocked"};
const game::FieldName LockIndex{LockCommand, "ItemIndex"};
const game::FieldName LockWanted{LockCommand, "Locked"};
const game::ClassName ArtifactTransfer{"Logic", "Logic", "LogicArtifactTransferComponent"};
const game::FieldName HydrogenDeposit{ArtifactTransfer, "HydrogenDeposit"};
const game::FieldName AutoTransferEnabled{ArtifactTransfer, "AutoTransferEnabled"};
const game::ClassName SpaceBuildingData{"Logic", "Logic", "LogicSpaceBuildingData"};
const game::FieldName TransferCosts{SpaceBuildingData, "ArtifactTransferHydroCost"};
const game::MethodName TransferCost{SpaceBuildingData, "GetArtifactTransferHydroCost", 1};
const game::MethodName MaxTransferDeposit{SpaceBuildingData, "GetMaxArtifactTransferDeposit", 0};
const game::ClassName EconomyManager{"Logic", "Logic", "LogicEconomyManager"};
const game::FieldName MaxFuelStorageFP3{EconomyManager, "MaxFuelStorageFP3"};
const game::ClassName GateCommand{"Logic", "Logic", "LogicCommandLoadOrUnloadQSArtifact"};
// (position to load in the storage, position to unload among the transport's carried jobs, building, transport);
// -1 for none.
const game::MethodName NewGateCommand{GateCommand, ".ctor", 4};
const game::ClassName DepositCommand{"Logic", "Logic", "LogicCommandDepositArtifactTransferHydrogen"};
const game::MethodName NewDepositCommand{DepositCommand, ".ctor", 1};  // whole hydrogen; the order holds it as FP3
const game::ClassName AutoTransferCommand{"Logic", "Logic", "LogicCommandSetArtifactAutoTransfer"};
const game::FieldName AutoTransferWanted{AutoTransferCommand, "Enabled"};
const game::FieldName ErrorTID{names::LogicCommand, "ErrorTID"};
const game::FieldName ErrorParam{names::LogicCommand, "ErrorStringParam1"};
constexpr int GateCommandType = 137;  // LogicCommandLoadOrUnloadQSArtifact.TYPE
constexpr int FP3 = 1000;

std::string TextOf(game::String *text) { return text ? game::Text(text) : ""; }

PlannedStorageOrder Refuse(std::string why, std::optional<std::string> tid = std::nullopt, std::string param = "") {
    PlannedStorageOrder refused;
    refused.Refusal = tid ? outcomes::Text(*tid) : std::move(why);
    if (tid && !param.empty()) refused.Refusal += " [" + param + "]";
    refused.ReasonId = std::move(tid);
    return refused;
}

// The game's own checks of the order for the player and the star, with the reason they give.
PlannedStorageOrder Check(PlannedStorageOrder order, Object *player, Object *system) {
    Object *command = order.Command.Get();
    if (IsValidForPlayer(command, player) && IsValidForSolarSystem(command, system, names::PlayerId(player))) {
        return order;
    }
    std::string tid = TextOf(ErrorTID.Read<game::String *>(command));
    return Refuse("", tid.empty() ? "TID_CMD_FAILED_GENERIC" : tid, TextOf(ErrorParam.Read<game::String *>(command)));
}

// The position of the shipment among the items, -1 when it is not there.
int PositionOf(game::List<Object *> *items, int artifact, Object *(*item)(Object *)) {
    for (int i = 0; items && i < items->size; i++) {
        Object *entry = item(items->items->m_Items[i]);
        if (entry && ShipmentUid(entry) == artifact) return i;
    }
    return -1;
}

Object *BuildingData(Object *building) {
    Object *data = ObjectData.Read<Object *>(building);
    return data && game::IsA(data, SpaceBuildingData) ? data : nullptr;
}

// The transport the dialog loads or unloads: at a station the one picked among the player's docked transports, the
// first when none is picked; at a gate always the first.
Object *ChooseTransport(Object *player, Object *storage, Object *picked, std::string &why) {
    game::Refs docked = DockedTransports(player, storage);
    if (docked.empty()) {
        why = "none of the player's transports is docked there";
        return nullptr;
    }
    if (!picked) return docked.front().Get();
    if (IsArtifactStation(storage)) {
        for (const game::Ref &ship : docked) {
            if (ship.Get() == picked) return picked;
        }
        why = "the transport is not one of the player's docked there";
        return nullptr;
    }
    if (docked.front().Get() != picked) {
        why = "the gate's dialog loads only the first of the player's transports docked there";
        return nullptr;
    }
    return picked;
}

enum class Way { Load, Unload };

PlannedStorageOrder PlanTransfer(Object *player, Object *storage, int artifact, Object *picked, Way way) {
    Object *items = storage ? Component(storage, ArtifactStorage) : nullptr;
    if (!items) return Refuse("the object holds no artifacts");
    // The dialog's last load or unload runs before it offers another (m_opInProgress). Stricter than the dialog,
    // this waits for one at any building.
    if (outcomes::Awaiting(GateCommandType)) return Refuse("the last artifact load or unload has not run yet");
    std::string why;
    Object *transport = ChooseTransport(player, storage, picked, why);
    if (!transport) return Refuse(why);
    int load = -1, unload = -1;
    if (way == Way::Load) {
        load = PositionOf(StoredArtifacts.Read<game::List<Object *> *>(items), artifact,
                          [](Object *stored) { return StoredItem.Read<Object *>(stored); });
        if (load < 0) {
            return Refuse("artifact " + std::to_string(artifact) +
                          (IsArtifactStation(storage) ? " is not stored there" : " is not in that gate"));
        }
    } else {
        unload = PositionOf(CarriedJobs(transport), artifact, [](Object *item) { return item; });
        if (unload < 0) return Refuse("artifact " + std::to_string(artifact) + " is not aboard");
    }
    PlannedStorageOrder order;
    order.Transport = game::Ref(transport);
    order.Command = game::Handle(GateCommand.Get().CreateNewInstance());
    game::Run<void>(NewGateCommand, order.Command.Get(), load, unload, ObjectId(storage), ObjectId(transport));
    return Check(std::move(order), player, ShipSystem(transport));
}

// The player's own station's transfer component, or why the dialog offers no deposit or switch.
Object *OwnStation(Object *player, Object *station, std::string &why) {
    Object *transfer = station ? Component(station, ArtifactTransfer) : nullptr;
    if (!transfer) {
        why = "the object is not an Artifact Storage Station";
        return nullptr;
    }
    Object *system = ObjectSystem.Read<Object *>(station);
    if (!system || names::SolarSystemId.Read<int64_t>(system) != names::HomeSolarSystemId(player)) {
        why = "the station is not in the player's own star";
        return nullptr;
    }
    return transfer;
}

// The storage's list of stored artifacts when it is the one the player manages, or why the order is not offered. The
// dialog offers the drag and the lock buttons only in storage of the player's own (m_isStorageForLocalPlayer).
game::List<Object *> *ManagedStored(Object *player, Object *storage, std::string &why) {
    Object *items = storage ? Component(storage, ArtifactStorage) : nullptr;
    if (!items) {
        why = "the object holds no artifacts";
        return nullptr;
    }
    Object *system = ObjectSystem.Read<Object *>(storage);
    if (!system || game::RunStatic<Object *>(ManagedStorage, system, names::PlayerId(player)) != items) {
        why = "the storage is not the one the player manages";
        return nullptr;
    }
    return StoredArtifacts.Read<game::List<Object *> *>(items);
}

int StoredPosition(game::List<Object *> *stored, int artifact) {
    return PositionOf(stored, artifact, [](Object *entry) { return StoredItem.Read<Object *>(entry); });
}

}  // namespace

game::Refs DockedTransports(Object *player, Object *storage) {
    game::Refs found;
    Object *system = storage ? ObjectSystem.Read<Object *>(storage) : nullptr;
    if (!system) return found;
    Object *sector = game::Run<Object *>(SectorAtPosition, HexGrid.Read<Object *>(system), Position(storage));
    if (!sector) return found;
    int64_t me = names::PlayerId(player);
    for (const game::Ref &ship : SortedValues(SectorShips.Read<Object *>(sector))) {
        if (Owner(ship.Get()) == me && game::Run<bool>(IsTransportFleet, ship.Get()) &&
            DockedObjectId(ship.Get()) == ObjectId(storage)) {
            found.push_back(ship);
        }
    }
    return found;
}

bool IsArtifactStation(Object *storage) { return storage && Component(storage, ArtifactTransfer); }

PlannedStorageOrder PlanLoadArtifact(Object *player, Object *storage, int artifact, Object *transport) {
    return PlanTransfer(player, storage, artifact, transport, Way::Load);
}

PlannedStorageOrder PlanUnloadArtifact(Object *player, Object *storage, int artifact, Object *transport) {
    return PlanTransfer(player, storage, artifact, transport, Way::Unload);
}

PlannedStorageOrder PlanDepositTransferHydrogen(Object *player, Object *station) {
    std::string why;
    Object *transfer = OwnStation(player, station, why);
    if (!transfer) return Refuse(why);
    Object *data = BuildingData(station);
    if (!data) return Refuse("the station has no building data");
    int room = game::Run<int>(MaxTransferDeposit, data) - HydrogenDeposit.Read<int>(transfer);
    if (room <= 0) return Refuse("", "TID_ARTIFACT_STATION_DEPOSIT_FULL");
    // GetNextDepositAmount: the last cost in the table, or the cost for the highest level artifact stored.
    int amount = 0;
    if (auto *costs = TransferCosts.Read<game::Array<int> *>(data); costs && costs->capacity > 0) {
        amount = costs->m_Items[costs->capacity - 1];
    }
    int highest = -1;
    auto *stored = StoredArtifacts.Read<game::List<Object *> *>(Component(station, ArtifactStorage));
    for (int i = 0; stored && i < stored->size; i++) {
        Object *item = StoredItem.Read<Object *>(stored->items->m_Items[i]);
        if (item) highest = std::max(highest, ArtifactLevel(item));
    }
    if (highest >= 0) amount = game::Run<int>(TransferCost, data, highest);
    amount = std::min(amount, std::min(room, MaxFuelStorageFP3.Read<int>(Economy(player)) / FP3));
    PlannedStorageOrder order;
    order.HydrogenFP3 = amount * FP3;
    order.Command = game::Handle(DepositCommand.Get().CreateNewInstance());
    game::Run<void>(NewDepositCommand, order.Command.Get(), amount);
    return Check(std::move(order), player, ObjectSystem.Read<Object *>(station));
}

PlannedStorageOrder PlanSetQuantumTransfer(Object *player, Object *station, bool enabled) {
    std::string why;
    Object *transfer = OwnStation(player, station, why);
    if (!transfer) return Refuse(why);
    if (AutoTransferEnabled.Read<bool>(transfer) == enabled) {
        return Refuse(enabled ? "Quantum Transfer is on already" : "Quantum Transfer is off already");
    }
    PlannedStorageOrder order;
    order.Command = game::Handle(AutoTransferCommand.Get().CreateNewInstance());
    AutoTransferWanted.Write<bool>(order.Command.Get(), enabled);
    return Check(std::move(order), player, ObjectSystem.Read<Object *>(station));
}

PlannedStorageOrder PlanSwapStoredArtifacts(Object *player, Object *storage, int artifact, int other) {
    std::string why;
    game::List<Object *> *stored = ManagedStored(player, storage, why);
    if (!stored) return Refuse(why);
    int a = StoredPosition(stored, artifact), b = StoredPosition(stored, other);
    if (a < 0) return Refuse("artifact " + std::to_string(artifact) + " is not stored there");
    if (b < 0) return Refuse("artifact " + std::to_string(other) + " is not stored there");
    if (a == b) return Refuse("an artifact cannot swap places with itself");
    PlannedStorageOrder order;
    order.Command = game::Handle(SwapCommand.Get().CreateNewInstance());
    SwapA.Write<int>(order.Command.Get(), a);
    SwapB.Write<int>(order.Command.Get(), b);
    return Check(std::move(order), player, ObjectSystem.Read<Object *>(storage));
}

PlannedStorageOrder PlanLockStoredArtifact(Object *player, Object *storage, int artifact, bool locked) {
    std::string why;
    game::List<Object *> *stored = ManagedStored(player, storage, why);
    if (!stored) return Refuse(why);
    int position = StoredPosition(stored, artifact);
    if (position < 0) return Refuse("artifact " + std::to_string(artifact) + " is not stored there");
    if (PickupDisabled.Read<bool>(stored->items->m_Items[position]) == locked) {
        return Refuse("artifact " + std::to_string(artifact) +
                      (locked ? " is locked already" : " is unlocked already"));
    }
    PlannedStorageOrder order;
    order.Command = game::Handle(LockCommand.Get().CreateNewInstance());
    LockIndex.Write<int>(order.Command.Get(), position);
    LockWanted.Write<bool>(order.Command.Get(), locked);
    return Check(std::move(order), player, ObjectSystem.Read<Object *>(storage));
}

StorageOrderResult SendStorageOrder(Object *app, PlannedStorageOrder plan) {
    StorageOrderResult result;
    result.Plan = std::move(plan);
    if (result.Plan) result.Sent = client::SendCommand(app, result.Plan.Command.Get());
    if (result.Plan && !result.Sent) result.Plan.Refusal = "the game's client refused to send the order";
    return result;
}

}  // namespace hslabs::unstable::actions
