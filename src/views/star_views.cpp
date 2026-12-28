#include <hslabs/unstable/views/star_views.hpp>

#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/actions/module.hpp>
#include <hslabs/unstable/client/move_record.hpp>

#include "shipment_drone.hpp"
#include "star_details.hpp"

namespace hslabs::views {

using namespace hslabs::unstable;

namespace {

using game::Object;
using namespace objects;

const game::FieldName StarOwner{names::LogicSolarSystem, "OwnerPlayerId"};
const game::ClassName ReplaceShipModules{"Logic", "Logic", "LogicCommandReplaceShipModulesFromDesign"};
const game::MethodName RefitOffered{ReplaceShipModules, "IsValidCommandForShip", 1};
const game::MethodName GetStarType{names::LogicSolarSystem, "GetStarType", 0};
const game::FieldName SortedShips{names::LogicSolarSystem, "SortedShips"};
const game::FieldName SystemStar{names::LogicSolarSystem, "m_star"};
const game::ClassName LogicStaticObject{"Logic", "Logic", "LogicStaticObject"};
const game::FieldName CustomName{LogicStaticObject, "m_customName"};
const game::FieldName ShipUpgradeLevel{LogicCapitalShip, "ShipUpgradeLevel"};
const game::MethodName CurrentHP{LogicCapitalShip, "get_CurrentHP", 0};
const game::MethodName MaxHP{LogicCapitalShip, "get_MaxHP", 0};
const game::ClassName LogicModule{"Logic", "Logic", "LogicModule"};
const game::FieldName CooldownTimer{LogicModule, "ActivateCooldownTimer"};
const game::FieldName ActiveTimer{LogicModule, "ActiveEffectTimer"};
const game::ClassName ArtifactStorage{"Logic", "Logic", "LogicArtifactStorageComponent"};
const game::FieldName StoredArtifacts{ArtifactStorage, "m_lstStoredArtifacts"};
const game::ClassName StoredArtifact{ArtifactStorage, "StoredArtifact"};
const game::FieldName StoredItem{StoredArtifact, "TransportItem"};
const game::FieldName PickupDisabled{StoredArtifact, "DisablePickup"};
const game::FieldName HexGrid{names::LogicSolarSystem, "HexGrid"};
const game::ClassName HexGridMap{"Logic", "Logic", "LogicHexGridMap"};
const game::FieldName GridSectors{HexGridMap, "Sectors"};
const game::ClassName Sector{"Logic", "Logic", "LogicSector"};
const game::FieldName SectorQ{Sector, "q"};
const game::FieldName SectorR{Sector, "r"};
const game::MethodName CenterPosition{Sector, "GetCenterPosition", 1};
const game::MethodName HasCerberus{Sector, "HasCerberus", 0};
const game::MethodName IsVisibleByPlayer{Sector, "IsVisibleByPlayer", 1};
const game::ClassName ScannerComponent{"Logic", "Logic", "LogicSectorScannerComponent"};
const game::FieldName ScanningQ{ScannerComponent, "m_sectorQ"};
const game::FieldName ScanningR{ScannerComponent, "m_sectorR"};
const game::FieldName TicksForScout{ScannerComponent, "m_ticksRemainingForScout"};
const game::FieldName MiningSector{LogicMiningComponent, "m_miningSector"};
const game::FieldName LastAsteroidFieldId{LogicMiningComponent, "m_lastAsteroidFieldId"};
const game::FieldName CarriedHydrogenFP3{LogicMiningComponent, "CarriedHydrogenFP3"};
const game::FieldName AllowedMiningSectors{LogicMiningComponent, "AllowedMiningSectors"};
const game::MethodName GetIsMining{LogicMiningComponent, "get_IsMining", 0};
const game::MethodName HydrogenCapacityFP3{LogicMiningComponent, "GetTotalHydroCapacityFP3", 0};
const game::MethodName MaxMiningSectors{LogicMiningComponent, "GetMaxMiningSectorsToClear", 0};
const game::FieldName WaitingForStorage{LogicMiningComponent, "m_waitingForHydrogenStatus"};
const game::FieldName TicksToNextAsteroid{Sector, "m_ticksRemainingForNextAsteroidSpawn"};
const game::ClassName LogicModuleData{"Logic", "Logic", "LogicModuleData"};
const game::FieldName ModuleSlotType{LogicModuleData, "SlotType"};
const game::ClassName ModuleSlotTypes{LogicModuleData, "ModuleSlotType"};
const game::FieldName MiningSlot{ModuleSlotTypes, "Mining"};
const game::MethodName HasMiningSpeedModifier{LogicModuleData, "HasMiningSpeedModifier", 0};
const game::MethodName ModuleNeedsTarget{LogicModule, "NeedsTarget", 0};
const game::MethodName GetTechManager{names::LogicHumanPlayer, "get_TechManager", 0};
const game::ClassName LogicTechManager{"Logic", "Logic", "LogicTechManager"};
const game::MethodName GetModuleBaseUnlockLevel{LogicTechManager, "GetModuleBaseUnlockLevel", 1};
const game::FieldName LinkedObjectId{LogicWarpLaneComponent, "m_linkedObjectId"};
const game::FieldName LastLinkedObjectId{LogicWarpLaneComponent, "m_lastLinkedObjectId"};
const game::FieldName ActivationTicksRemaining{LogicWarpLaneComponent, "m_activationTicksRemaining"};
const game::FieldName ResearchItems{LogicResearchComponent, "m_lstResearchItems"};
const game::ClassName ResearchItem{LogicResearchComponent, "ResearchItem"};
const game::FieldName ResearchArtifact{ResearchItem, "Artifact"};
const game::FieldName ResearchTicksLeft{ResearchItem, "ticksLeft"};
const game::FieldName ResearchUnderWay{ResearchItem, "isUnderResearch"};
const game::FieldName ResearchReady{ResearchItem, "readyToCollect"};
const game::MethodName GetShipDesignLibrary{names::LogicHumanPlayer, "get_ShipDesignLibrary", 0};
const game::FieldName GenerationCounter{names::LogicSolarSystem, "m_planetGenerationSeed"};
const game::FieldName BSAnomaly{names::LogicSolarSystem, "BSAnomaly"};
const game::MethodName GetClosestCell{HexGridMap, "GetClosestCell", 1};
const game::FieldName SectorDataIndex{Sector, "SectorDataIndex"};
const game::FieldName SortedBuildings{Sector, "SortedBuildings"};
const game::FieldName SortedPlanetsAndMoons{Sector, "SortedPlanetsAndMoons"};
const game::FieldName SortedAsteroidFields{Sector, "SortedAsteroidFields"};
const game::ClassName LogicDataTables{"Logic", "Logic", "LogicDataTables"};
const game::FieldName TablesInstance{LogicDataTables, "Instance"};
const game::FieldName YellowStarSectors{LogicDataTables, "m_lstYellowStarSectors"};
const game::ClassName YellowStarSectorData{"Logic", "Logic", "LogicYellowStarSectorData"};
const game::MethodName GetPlanetTypes{YellowStarSectorData, "get_PlanetTypes", 0};
const game::FieldName NumBases{YellowStarSectorData, "NumBases"};
const game::FieldName SectorHasAnomaly{YellowStarSectorData, "BSAnomaly"};
const game::ClassName ShipDesignLibrary{"Logic", "Logic", "LogicPlayerShipDesignLibrary"};
const game::FieldName CustomShipDesigns{ShipDesignLibrary, "CustomShipDesigns"};
const game::ClassName ShipDesign{"Logic", "Logic", "LogicShipDesign"};
const game::FieldName DesignName{ShipDesign, "CustomName"};
const game::FieldName DesignShipDataIdx{ShipDesign, "ShipDataIdx"};
const game::FieldName DesignModules{ShipDesign, "Modules"};
const game::FieldName DesignModuleSlots{ShipDesign, "ModulesSlotIndex"};
const game::FieldName DesignQuantumTypes{ShipDesign, "ModulesQuantumTypes"};
const game::MethodName MatchesShip{ShipDesign, "MatchesShip", 1};
const game::ClassName DataTables{"Logic", "Logic", "LogicDataTables"};
const game::FieldName ModuleDataList{DataTables, "m_lstModuleData"};
const game::MethodName GetShipByIndex{DataTables, "GetShipByIndex", 1};
const game::ClassName LogicTime{"Logic", "Logic", "LogicTime"};
const game::FieldName TicksPerSecond{LogicTime, "TicksPerSecond"};

Point PointOf(Vector2 position);
ShipmentView ReadShipment(Object *item);

std::vector<Object *> DesignObjects(Object *player) {
    Object *library = player ? game::Run<Object *>(GetShipDesignLibrary, player) : nullptr;
    auto *designs = library ? CustomShipDesigns.Read<game::List<Object *> *>(library) : nullptr;
    if (!designs) return {};
    return std::vector<Object *>(designs->items->m_Items, designs->items->m_Items + designs->size);
}

std::vector<int> Ints(game::List<int> *list) {
    if (!list) return {};
    return std::vector<int>(list->items->m_Items, list->items->m_Items + list->size);
}

std::string ModuleDataName(int index) {
    auto *modules = ModuleDataList.Read<game::List<Object *> *>(Tables());
    if (!modules || index < 0 || index >= modules->size) return "";
    return NameOfData(modules->items->m_Items[index]).value_or("");
}

WarpLaneView LaneOf(Object *lane) {
    return WarpLaneView{LinkedObjectId.Read<int>(lane), LastLinkedObjectId.Read<int>(lane),
                        ActivationTicksRemaining.Read<int>(lane)};
}

std::optional<WarpLaneView> ReadLane(Object *item) {
    Object *lane = Component(item, LogicWarpLaneComponent);
    if (!lane) return std::nullopt;
    return LaneOf(lane);
}

std::optional<std::vector<ResearchSlotView>> ReadResearch(Object *item) {
    Object *research = Component(item, LogicResearchComponent);
    if (!research) return std::nullopt;
    std::vector<ResearchSlotView> slots;
    auto *items = ResearchItems.Read<game::List<Object *> *>(research);
    for (int i = 0; items && i < items->size; i++) {
        Object *entry = items->items->m_Items[i];
        if (!entry) continue;
        ResearchSlotView slot;
        slot.Slot = i;
        if (Object *artifact = ResearchArtifact.Read<Object *>(entry)) slot.Artifact = ReadShipment(artifact);
        slot.TicksLeft = ResearchTicksLeft.Read<int>(entry);
        slot.UnderResearch = ResearchUnderWay.Read<bool>(entry);
        slot.ReadyToCollect = ResearchReady.Read<bool>(entry);
        slots.push_back(slot);
    }
    return slots;
}

std::optional<MinerView> ReadMiner(Object *ship) {
    Object *mining = Component(ship, LogicMiningComponent);
    if (!mining) return std::nullopt;
    MinerView view;
    view.Mining = game::Run<bool>(GetIsMining, mining);
    if (Object *sector = view.Mining ? MiningSector.Read<Object *>(mining) : nullptr) {
        view.MiningSector = std::pair{SectorQ.Read<int>(sector), SectorR.Read<int>(sector)};
    }
    view.TargetField = LastAsteroidFieldId.Read<int>(mining);
    view.HydrogenFP3 = CarriedHydrogenFP3.Read<int>(mining);
    view.CapacityFP3 = game::Run<int>(HydrogenCapacityFP3, mining);
    auto *program = AllowedMiningSectors.Read<game::List<int> *>(mining);
    for (int i = 0; program && i + 1 < program->size; i += 2) {
        view.Program.emplace_back(program->items->m_Items[i], program->items->m_Items[i + 1]);
    }
    view.ProgramLength = game::Run<int>(MaxMiningSectors, mining);
    view.WaitingForStorage = WaitingForStorage.Read<bool>(mining);
    return view;
}

std::vector<int> Ids(Object *sorted) {
    std::vector<int> ids;
    if (!sorted) return ids;
    for (const game::Ref &item : SortedValues(sorted)) ids.push_back(ObjectId(item.Get()));
    return ids;
}

std::vector<SectorView> ReadSectors(Object *system, int64_t playerId) {
    std::vector<SectorView> sectors;
    Object *grid = HexGrid.Read<Object *>(system);
    auto *list = grid ? GridSectors.Read<game::List<Object *> *>(grid) : nullptr;
    if (!list) return sectors;
    for (const auto &stored : ListItems(list, "sectors")) {
        Object *sector = stored.Get();
        if (!sector) continue;
        SectorView view;
        view.Q = SectorQ.Read<int>(sector);
        view.R = SectorR.Read<int>(sector);
        view.Center = PointOf(game::Run<Vector2>(CenterPosition, sector, grid));
        view.Explored = playerId != 0 && game::Run<bool>(IsVisibleByPlayer, sector, playerId);
        details::AddSector(system, sector, playerId, view);
        view.Cerberus = game::Run<bool>(HasCerberus, sector);
        view.NextFieldTicks = TicksToNextAsteroid.Read<int>(sector);
        view.Data = ReadSectorData(sector);
        view.PlanetsAndMoons = Ids(SortedPlanetsAndMoons.Read<Object *>(sector));
        view.AsteroidFields = Ids(SortedAsteroidFields.Read<Object *>(sector));
        view.Buildings = Ids(SortedBuildings.Read<Object *>(sector));
        sectors.push_back(view);
    }
    // The player's scanners at work, each on the sector it reveals.
    for (const game::Ref &item : StaticObjects(system)) {
        Object *scanning = Component(item.Get(), ScannerComponent);
        if (!scanning || Owner(item.Get()) != playerId || TicksForScout.Read<int>(scanning) < 0) continue;
        for (SectorView &view : sectors) {
            if (view.Q == ScanningQ.Read<int>(scanning) && view.R == ScanningR.Read<int>(scanning)) {
                view.ScannedBy = ObjectId(item.Get());
                view.ScanSecondsLeft = TicksForScout.Read<int>(scanning) / TicksPerSecond.Read<int>(nullptr);
            }
        }
    }
    return sectors;
}

Point PointOf(Vector2 position) { return {position.x, position.y}; }

ShipmentView ReadShipment(Object *item) {
    ShipmentView shipment;
    shipment.Id = ShipmentUid(item);
    shipment.Destination = Destination(item);
    shipment.Reward = Reward(item);
    shipment.Slots = SlotsUsed(item);
    shipment.Relic = IsRelic(item);
    if (Artifact(item) && !shipment.Relic) shipment.ArtifactLevel = ArtifactLevel(item);
    shipment.PickupRestrictedTo = RestrictPickup(item);
    details::AddShipment(item, shipment);
    return shipment;
}

std::vector<ShipmentView> ReadShipments(game::List<Object *> *items) {
    std::vector<ShipmentView> shipments;
    for (int i = 0; items && i < items->size; i++) {
        if (Object *item = items->items->m_Items[i]) shipments.push_back(ReadShipment(item));
    }
    return shipments;
}

std::optional<std::pair<int, int>> SectorOf(Object *system, Vector2 position) {
    Object *grid = system ? HexGrid.Read<Object *>(system) : nullptr;
    Object *cell = grid ? game::Run<Object *>(GetClosestCell, grid, position) : nullptr;
    if (!cell) return std::nullopt;
    return std::pair{SectorQ.Read<int>(cell), SectorR.Read<int>(cell)};
}

ObjectView ReadObject(Object *system, Object *item, int64_t playerId) {
    ObjectView view;
    view.Id = ObjectId(item);
    view.Owner = Owner(item);
    view.Class = TypeName(item);
    view.Type = DataName(item);
    view.Position = PointOf(Position(item));
    view.Shipments = ReadShipments(TradeJobs(item));
    if (Object *storage = Component(item, ArtifactStorage)) {
        std::vector<StoredArtifactView> stored;
        auto *list = StoredArtifacts.Read<game::List<Object *> *>(storage);
        for (int i = 0; list && i < list->size; i++) {
            Object *entry = list->items->m_Items[i];
            Object *artifact = entry ? StoredItem.Read<Object *>(entry) : nullptr;
            if (artifact) stored.push_back({i, ReadShipment(artifact), PickupDisabled.Read<bool>(entry)});
        }
        view.Storage = std::move(stored);
    }
    view.UnderConstruction = game::IsA(item, LogicSpaceBuilding) && IsUnderConstruction(item);
    view.Lane = ReadLane(item);
    view.Research = ReadResearch(item);
    view.Sector = SectorOf(system, Position(item));
    details::AddObject(item, playerId, view);
    return view;
}

}  // namespace

ShipmentView ReadShipmentObject(Object *item) { return ReadShipment(item); }

ObjectView ReadStaticObject(Object *system, Object *item, Object *player) {
    return ReadObject(system, item, player ? names::PlayerId(player) : 0);
}

WarpLaneView ReadWarpLane(Object *lane) { return LaneOf(lane); }

// A revealed sector's row of the sector table, as the sector's own index names it.
ShipView ReadShipObject(Object *ship, Object *player) {
    ShipView view;
    view.Id = ObjectId(ship);
    view.Owner = Owner(ship);
    view.Type = NameOfData(ShipData(ship)).value_or("");
    view.Level = ShipUpgradeLevel.Read<int>(ship);
    view.Drone = IsDrone(ship);
    if (Object *system = ShipSystem(ship)) view.WhiteStarOnly = ForWhiteStarOnly(system, ship);
    view.Position = PointOf(Position(ship));
    view.HP = game::Run<int>(CurrentHP, ship);
    view.MaxHP = game::Run<int>(MaxHP, ship);
    view.DockedAt = DockedObjectId(ship);
    if (Object *travel = TravelComponent(ship)) {
        view.Travelling = IsTravelling(travel);
        view.PreparingToDepart = move_record::IsPreparingToDepart(ship);
        for (const move_record::PredictedWaypoint &waypoint : move_record::Predicted(ship)) {
            view.Route.push_back({waypoint.ObjectId, PointOf(waypoint.Position)});
        }
    }
    view.Cargo = ReadShipments(CarriedJobs(ship));
    view.Miner = ReadMiner(ship);
    view.Refittable = game::IsA(ship, LogicCapitalShip) && game::RunStatic<bool>(RefitOffered, ship);
    details::AddShip(ship, view);
    bool own = player && view.Owner == names::PlayerId(player);
    int slot = 0;
    for (const game::Ref &ref : SlotModules(ship)) {
        Object *module = ref.Get();
        if (module) {
            ModuleView seen;
            seen.Type = NameOfData(ModuleData(module)).value_or("");
            seen.Slot = slot;
            seen.Level = ModuleLevel(module);
            seen.CooldownTicks = CooldownTimer.Read<int>(module);
            seen.ActiveTicks = ActiveTimer.Read<int>(module);
            Object *data = ModuleData(module);
            seen.SpeedsMining = data && ModuleSlotType.Read<int>(data) == MiningSlot.Constant<int>() &&
                                game::Run<bool>(HasMiningSpeedModifier, data);
            seen.NeedsTarget = game::Run<bool>(ModuleNeedsTarget, module);
            if (own) {
                Object *tech = game::Run<Object *>(GetTechManager, player);
                seen.Unlocked = data && tech && game::Run<int>(GetModuleBaseUnlockLevel, tech, DataIndex(data)) >= 0;
                actions::ModuleReadiness readiness = actions::CheckModule(player, ship, module);
                seen.Ready = readiness.Ready;
                seen.NotReady = std::move(readiness.Refusal);
                seen.NotReadyId = std::move(readiness.ReasonId);
            }
            view.Modules.push_back(std::move(seen));
        }
        slot++;
    }
    view.SlotTypes = SlotTypesOf(ship);
    details::AddDroneBay(ShipSystem(ship), player, ship, view);
    if (own) {
        std::vector<Object *> designs = DesignObjects(player);
        for (int i = 0; i < (int)designs.size(); i++) {
            if (designs[i] && game::Run<bool>(MatchesShip, designs[i], ship)) view.Wears.push_back(i);
        }
    }
    return view;
}

std::optional<SectorDataView> ReadSectorData(Object *sector) {
    int index = SectorDataIndex.Read<int>(sector);
    if (index < 0) return std::nullopt;
    auto *rows = YellowStarSectors.Read<game::List<Object *> *>(TablesInstance.Read<Object *>(nullptr));
    if (!rows || index >= rows->size) return std::nullopt;
    Object *data = rows->items->m_Items[index];
    if (!data) return std::nullopt;
    SectorDataView view;
    view.Index = index;
    view.Name = NameOfData(data).value_or("");
    auto *types = game::CallVirtual<game::Array<game::String *> *>(data, GetPlanetTypes);
    for (size_t i = 0; types && i < types->capacity; i++) {
        view.PlanetTypes.push_back(types->m_Items[i] ? game::Text(types->m_Items[i]) : "");
    }
    view.Bases = NumBases.Read<int>(data);
    view.BlueStarAnomaly = SectorHasAnomaly.Read<bool>(data);
    return view;
}

namespace {

// ReadStar for `player`, whose id is `playerId`; `player` may be null for a player known only by id.
StarView ReadStarAs(Object *system, Object *player, int64_t playerId) {
    StarView star;
    star.Id = names::SolarSystemId.Read<int64_t>(system);
    star.Type = static_cast<StarType>(game::Run<int>(GetStarType, system));
    star.Owner = StarOwner.Read<int64_t>(system);
    star.Subtick = names::CurrentSubtick(system);
    for (const game::Ref &ship : SortedValues(SortedShips.Read<Object *>(system))) {
        star.Ships.push_back(ReadShipObject(ship.Get(), player));
    }
    for (const game::Ref &item : StaticObjects(system)) {
        star.Objects.push_back(ReadObject(system, item.Get(), playerId));
    }
    star.Sectors = ReadSectors(system, playerId);
    star.Counter = GenerationCounter.Read<int>(system);
    if (Object *anomaly = BSAnomaly.Read<Object *>(system)) {
        star.Anomaly = AnomalyView{ObjectId(anomaly), PointOf(Position(anomaly)), SectorOf(system, Position(anomaly))};
    }
    star.PlayersWithAccess = details::PlayersWithAccess(system);
    star.Players = details::Players(system);
    star.Quantum = details::Quantum(system);
    star.Log = details::Log(system);
    star.RedStarScannerLevel = details::RedStarScannerLevel(system);
    if (Object *sun = SystemStar.Read<Object *>(system)) {
        if (auto *name = CustomName.Read<game::String *>(sun)) star.Name = game::Text(name);
    }
    return star;
}

}  // namespace

StarView ReadStar(Object *system, Object *player) {
    return ReadStarAs(system, player, player ? names::PlayerId(player) : 0);
}

StarView ReadStarForPlayerId(Object *system, int64_t playerId) { return ReadStarAs(system, nullptr, playerId); }

std::optional<ShipView> ReadShip(Object *system, Object *player, int shipId) {
    Object *ship = Ship(system, shipId);
    if (!ship) return std::nullopt;
    return ReadShipObject(ship, player);
}

PlayerView ReadPlayer(Object *player) {
    PlayerView view;
    view.Id = names::PlayerId(player);
    view.HomeStar = names::HomeSolarSystemId(player);
    view.Credits = StoredCredits(player);
    view.HydrogenFP3 = StoredHydrogenFP3(player);
    static const game::FieldName PlayerAllianceId{names::LogicHumanPlayer, "AllianceId"};
    view.Corporation = PlayerAllianceId.Read<int64_t>(player);
    details::AddPlayer(player, view);
    return view;
}

std::vector<DesignView> ReadDesigns(Object *player) {
    std::vector<DesignView> views;
    std::vector<Object *> designs = DesignObjects(player);
    for (int i = 0; i < (int)designs.size(); i++) {
        Object *design = designs[i];
        if (!design) continue;
        DesignView view;
        view.Index = i;
        auto *name = DesignName.Read<game::String *>(design);
        view.Name = name ? game::Text(name) : "";
        Object *ship = game::Run<Object *>(GetShipByIndex, Tables(), DesignShipDataIdx.Read<int>(design));
        view.ShipType = NameOfData(ship).value_or("");
        std::vector<int> modules = Ints(DesignModules.Read<game::List<int> *>(design));
        std::vector<int> slots = Ints(DesignModuleSlots.Read<game::List<int> *>(design));
        std::vector<int> quantum = Ints(DesignQuantumTypes.Read<game::List<int> *>(design));
        for (size_t j = 0; j < modules.size(); j++) {
            // As AddModulesToShip places them: a module with no slot index goes in the slot of its place.
            view.Modules.push_back({j < slots.size() ? slots[j] : (int)j, ModuleDataName(modules[j]),
                                    j < quantum.size() ? quantum[j] : 0});
        }
        views.push_back(std::move(view));
    }
    return views;
}

}  // namespace hslabs::views
