#include <hslabs/unstable/forecast.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>

namespace hslabs::unstable::forecast {

using game::Object;

namespace {

const game::ClassName FlatBufferBuilder{"Logic", "FlatBuffers", "FlatBufferBuilder"};
const game::MethodName NewBuilder{FlatBufferBuilder, ".ctor", {"System.Int32"}};
const game::ClassName ByteBuffer{"Logic", "FlatBuffers", "ByteBuffer"};
const game::MethodName NewByteBuffer{ByteBuffer, ".ctor", {"System.Byte[]"}};
const game::ClassName FlatBufferHelper{"Logic", "Logic.Utils", "FlatBufferHelper"};
const game::MethodName GetArrayFromFB{FlatBufferHelper, "GetArrayFromFB", 2};
const game::MethodName SaveToFB{names::LogicSolarSystem, "SaveToFB", 2};
const game::MethodName NewSolarSystem{names::LogicSolarSystem, ".ctor", {"System.Int64"}};
const game::MethodName LoadFromFB{names::LogicSolarSystem, "LoadFromFB", {"FlatBuffers.ByteBuffer"}};
const game::FieldName CurrentSubtickField{names::LogicSolarSystem, "m_currentSubtick"};
const game::FieldName ListenerField{names::LogicSolarSystem, "Listener"};
const game::ClassName LogicSolarSystemListener{"Logic", "Logic", "LogicSolarSystemListener"};
const game::MethodName NewListener{LogicSolarSystemListener, ".ctor", 0};
const game::MethodName SystemTick{names::LogicSolarSystem, "Tick", 0};
const game::FieldName PlayerIdField{names::LogicCommand, "m_playerId"};
const game::FieldName SkipSystemValidation{names::LogicCommand, "SkipSolarSystemValidationOnClient"};
const game::FieldName ErrorTID{names::LogicCommand, "ErrorTID"};
const game::MethodName ServerInit{names::LogicCommand, "ServerInit", 1};
const game::MethodName GetCommandManager{names::LogicSolarSystem, "get_CommandManager", 0};
const game::ClassName LogicCommandManager{"Logic", "Logic", "LogicCommandManager"};
const game::MethodName ScheduleCommand{LogicCommandManager, "ScheduleCommand", 2};
const game::MethodName GetCurrentSubtick{names::LogicSolarSystem, "get_CurrentSubtick", 0};
const game::MethodName CreateNewRandom{names::LogicSolarSystem, "CreateNewRandom", 0};
const game::ClassName ScannerComponent{"Logic", "Logic", "LogicSectorScannerComponent"};
const game::FieldName ScanningQ{ScannerComponent, "m_sectorQ"};
const game::FieldName ScanningR{ScannerComponent, "m_sectorR"};
const game::MethodName FinishSectorReveal{ScannerComponent, "FinishSectorReveal", 0};

const game::ClassName LogicDataTables{"Logic", "Logic", "LogicDataTables"};
const game::MethodName SpaceBuildingByName{LogicDataTables, "GetSpaceBuildingByName", 1};
const game::MethodName NewBuilding{objects::LogicSpaceBuilding, ".ctor", 2};
const game::MethodName StartConstruction{objects::LogicSpaceBuilding, "StartConstructionOrUpgradeToNextLevel", 0};
const game::MethodName FinishConstructionNow{objects::LogicSpaceBuilding, "FinishConstructionNow", 0};
const game::ClassName LogicGameObject{"Logic", "Logic", "LogicGameObject"};
const game::MethodName SetPosition{LogicGameObject, "SetPosition", 1};
const game::FieldName GameObjectOwner{LogicGameObject, "OwnerPlayerId"};
const game::MethodName AddStaticObject{names::LogicSolarSystem, "AddStaticObject", 2};
const game::ClassName LogicHumanPlayer{"Logic", "Logic", "LogicHumanPlayer"};
const game::MethodName NewPlayer{LogicHumanPlayer, ".ctor", 0};
const game::MethodName SavePlayer{LogicHumanPlayer, "SaveToFB", 3};
const game::MethodName LoadPlayer{LogicHumanPlayer, "LoadFromFB", 2};
const game::ClassName LogicPlayer{"Logic", "Logic", "LogicPlayer"};
const game::FieldName PlayerIdOf{LogicPlayer, "m_id"};
const int AllPlayerFields = 0x7fffffff;  // PlayerSaveFields.All
const game::MethodName FastForwardSystem{names::LogicSolarSystem, "FastForwardSystem", 1};
const game::ClassName LogicEconomyManager{"Logic", "Logic", "LogicEconomyManager"};
const game::MethodName AddCreditsMethod{LogicEconomyManager, "AddCredits", 10};
const game::MethodName StoredBC{LogicEconomyManager, "get_StoredBC", 0};
const game::FieldName StoredFuelFP3{LogicEconomyManager, "m_storedFuelFP3"};
const int OtherIncome = 2;  // ReportedIncomeType.Other
const game::ClassName GenericList{"mscorlib", "System.Collections.Generic", "List`1"};
const game::ClassName LogicTransportItem{"Logic", "Logic", "LogicTransportItem"};
const game::MethodName NewTransportItem{LogicTransportItem, ".ctor", 0};
const game::FieldName ShipmentUid{LogicTransportItem, "ShipmentUID"};
const game::FieldName ShipmentDestination{LogicTransportItem, "ShipmentDestinationObjectId"};
const game::FieldName ShipmentReward{LogicTransportItem, "ShipmentReward"};
const game::ClassName LogicArtifactDescription{"Logic", "Logic", "LogicArtifactDescription"};
const game::FieldName ArtifactLevel{LogicArtifactDescription, "ModuleRSLevel_ZeroBased"};
const game::FieldName ArtifactSlots{LogicArtifactDescription, "TransportSlotsUsed"};
const game::ClassName LogicResearchComponent{"Logic", "Logic", "LogicResearchComponent"};
const game::ClassName ResearchItem{LogicResearchComponent, "ResearchItem"};
const game::FieldName ResearchItems{LogicResearchComponent, "m_lstResearchItems"};
const game::FieldName ItemArtifact{ResearchItem, "Artifact"};
const game::FieldName UnderResearch{ResearchItem, "isUnderResearch"};
const game::MethodName RemoveResearchItem{LogicResearchComponent, "RemoveResearchItem", 1};

const game::ClassName LogicShipDesign{"Logic", "Logic", "LogicShipDesign"};
const game::ClassName ShipDesignLibrary{"Logic", "Logic", "LogicPlayerShipDesignLibrary"};
const game::FieldName CustomShipDesigns{ShipDesignLibrary, "CustomShipDesigns"};
const game::MethodName GetShipDesignLibrary{LogicHumanPlayer, "get_ShipDesignLibrary", 0};

game::Class DesignList() { return GenericList.Get().GetGeneric({LogicShipDesign.Get()}); }

game::Class ShipmentList() { return GenericList.Get().GetGeneric({LogicTransportItem.Get()}); }

// AddCredits(amount, respectMax, recordAsIncome, removeFromSpent, timestamp, type, ...) as income of another kind.
void Credit(Object *player, int amount, bool respectMax) {
    game::Run<void>(AddCreditsMethod, objects::Economy(player), amount, respectMax, false, false, -1, OtherIncome,
                    (int64_t)0, -1, true, (uint8_t)0);
}

std::string Reason(Object *command) {
    game::String *tid = ErrorTID.Read<game::String *>(command);
    std::string text = tid ? game::Text(tid) : "";
    return text.empty() ? "TID_CMD_FAILED_GENERIC" : text;
}

}  // namespace

Object *Copy(Object *system) {
    Object *builder = FlatBufferBuilder.Get().CreateNewInstance();
    game::Run<void>(NewBuilder, builder, 32768);
    game::Run<void>(SaveToFB, system, builder, true);
    game::ByteArray *saved = nullptr;
    game::RunStatic<void>(GetArrayFromFB, builder, &saved);
    Object *copy = names::LogicSolarSystem.Get().CreateNewInstance();
    game::Run<void>(NewSolarSystem, copy, names::SolarSystemId.Read<int64_t>(system));
    Object *buffer = ByteBuffer.Get().CreateNewInstance();
    game::Run<void>(NewByteBuffer, buffer, saved);
    game::Run<void>(LoadFromFB, copy, buffer);
    CurrentSubtickField.Write(copy, names::CurrentSubtick(system));
    Object *listener = LogicSolarSystemListener.Get().CreateNewInstance();
    game::Run<void>(NewListener, listener);
    ListenerField.Write(copy, listener);
    return copy;
}

std::optional<std::string> Schedule(Object *copy, Object *player, Object *command) {
    int64_t playerId = names::PlayerId(player);
    PlayerIdField.Write<int64_t>(command, playerId);
    if (!objects::IsValidForPlayer(command, player)) return Reason(command);
    if (!SkipSystemValidation.Read<bool>(command) && !objects::IsValidForSolarSystem(command, copy, playerId)) {
        return Reason(command);
    }
    game::CallVirtual<void>(command, ServerInit, player);
    Object *manager = game::Run<Object *>(GetCommandManager, copy);
    game::Run<void>(ScheduleCommand, manager, command, game::Run<int>(GetCurrentSubtick, copy) + 1);
    return std::nullopt;
}

void Tick(Object *copy, int ticks) {
    for (int i = 0; i < ticks; i++) game::Run<void>(SystemTick, copy);
}

void RollCounter(Object *copy, int rolls) {
    for (int i = 0; i < rolls; i++) game::Run<Object *>(CreateNewRandom, copy);
}

bool RevealSector(Object *copy, int scanner, int q, int r) {
    Object *building = objects::StaticObject(copy, scanner);
    Object *scan = building ? objects::Component(building, ScannerComponent) : nullptr;
    if (!scan) return false;
    ScanningQ.Write<int>(scan, q);
    ScanningR.Write<int>(scan, r);
    game::Run<void>(FinishSectorReveal, scan);
    return true;
}

Object *CopyPlayer(Object *player) {
    Object *builder = FlatBufferBuilder.Get().CreateNewInstance();
    game::Run<void>(NewBuilder, builder, 32768);
    game::Run<void>(SavePlayer, player, builder, false, AllPlayerFields);
    game::ByteArray *saved = nullptr;
    game::RunStatic<void>(GetArrayFromFB, builder, &saved);
    Object *copy = LogicHumanPlayer.Get().CreateNewInstance();
    game::Run<void>(NewPlayer, copy);
    PlayerIdOf.Write<int64_t>(copy, names::PlayerId(player));
    Object *buffer = ByteBuffer.Get().CreateNewInstance();
    game::Run<void>(NewByteBuffer, buffer, saved);
    game::Run<void>(LoadPlayer, copy, buffer, AllPlayerFields);
    return copy;
}

void PlayTimeAway(Object *copy, int seconds) { game::Run<void>(FastForwardSystem, copy, seconds); }

void SetCredits(Object *player, int credits) {
    Credit(player, credits - game::Run<int>(StoredBC, objects::Economy(player)), false);
}

void AddCredits(Object *player, int credits) { Credit(player, credits, true); }

void SetHydrogen(Object *player, int hydrogen) {
    StoredFuelFP3.Write<int>(objects::Economy(player), hydrogen * objects::FuelFPUnit());
}

game::List<Object *> *Shipments(Object *copy, int holder) {
    if (Object *item = objects::StaticObject(copy, holder)) return objects::TradeJobs(item);
    if (Object *ship = objects::Ship(copy, holder)) return objects::CarriedJobs(ship);
    return nullptr;
}

Object *FindShipment(game::List<Object *> *list, int shipment) {
    if (!list) return nullptr;
    for (Object *item : objects::ListItems(list, "shipments")) {
        if (ShipmentUid.Read<int>(item) == shipment) return item;
    }
    return nullptr;
}

Object *NewShipment(int id, int destination, int reward) {
    Object *item = LogicTransportItem.Get().CreateNewInstance();
    game::Run<void>(NewTransportItem, item);
    ShipmentUid.Write<int>(item, id);
    ShipmentDestination.Write<int>(item, destination);
    ShipmentReward.Write<int>(item, reward);
    return item;
}

void AddShipment(game::List<Object *> *list, Object *shipment) {
    auto add = ShipmentList().GetMethod("Add", 1).cast<void>();
    game::Invoke([&] { add[(Object *)list](shipment); });
}

void RemoveShipment(game::List<Object *> *list, Object *shipment) {
    auto remove = ShipmentList().GetMethod("Remove", 1).cast<bool>();
    game::Invoke([&] { remove[(Object *)list](shipment); });
}

void SetDestination(Object *shipment, int destination) { ShipmentDestination.Write<int>(shipment, destination); }

bool SetArtifact(Object *shipment, int level, int slots) {
    Object *artifact = objects::Artifact(shipment);
    if (!artifact) return false;
    ArtifactLevel.Write<int>(artifact, level);
    ArtifactSlots.Write<int>(artifact, slots);
    return true;
}

bool RemoveWaitingArtifact(Object *copy, int station) {
    Object *building = objects::StaticObject(copy, station);
    Object *research = building ? objects::Component(building, LogicResearchComponent) : nullptr;
    if (!research) return false;
    auto *items = ResearchItems.Read<game::List<Object *> *>(research);
    if (!items) return false;
    Object *last = nullptr;
    for (Object *item : objects::ListItems(items, "research items")) {
        if (ItemArtifact.Read<Object *>(item) && !UnderResearch.Read<bool>(item)) last = item;
    }
    if (!last) return false;
    game::Run<void>(RemoveResearchItem, research, last);
    return true;
}

bool RemoveDesign(Object *player, int design) {
    Object *library = game::Run<Object *>(GetShipDesignLibrary, player);
    auto *designs = library ? CustomShipDesigns.Read<game::List<Object *> *>(library) : nullptr;
    if (!designs || design < 0 || design >= designs->size) return false;
    auto removeAt = DesignList().GetMethod("RemoveAt", 1).cast<void>();
    game::Invoke([&] { removeAt[(Object *)designs](design); });
    return true;
}

Object *PlaceBuilding(Object *copy, int64_t owner, const std::string &type, int x, int y) {
    Object *data = game::Run<Object *>(SpaceBuildingByName, objects::Tables(), game::NewString(type));
    if (!data) return nullptr;
    Object *building = objects::LogicSpaceBuilding.Get().CreateNewInstance();
    game::Run<void>(NewBuilding, building, data, true);
    game::Run<void>(SetPosition, building, objects::Vector2{x, y});
    GameObjectOwner.Write<int64_t>(building, owner);
    game::Run<void>(AddStaticObject, copy, building, false);
    game::Run<void>(StartConstruction, building);
    game::Run<void>(FinishConstructionNow, building);
    return building;
}

namespace {
thread_local const Scheduling *active = nullptr;
}  // namespace

Scheduling::Scheduling(Object *copy, Object *player) : copy_(copy), player_(player), previous_(active) {
    active = this;
}

Scheduling::~Scheduling() { active = previous_; }

const Scheduling *Scheduling::Active() { return active; }

}  // namespace hslabs::unstable::forecast
