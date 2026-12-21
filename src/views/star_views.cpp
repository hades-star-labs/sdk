#include <hslabs/unstable/views/star_views.hpp>

#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/actions/module.hpp>
#include <hslabs/unstable/client/move_record.hpp>

namespace hslabs::views {

using namespace hslabs::unstable;

namespace {

using game::Object;
using namespace objects;

const game::FieldName StarOwner{names::LogicSolarSystem, "OwnerPlayerId"};
const game::MethodName GetStarType{names::LogicSolarSystem, "GetStarType", 0};
const game::FieldName SortedShips{names::LogicSolarSystem, "SortedShips"};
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
const game::ClassName LogicTime{"Logic", "Logic", "LogicTime"};
const game::FieldName TicksPerSecond{LogicTime, "TicksPerSecond"};

Point PointOf(Vector2 position);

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
    return view;
}

std::vector<SectorView> ReadSectors(Object *system, Object *player) {
    std::vector<SectorView> sectors;
    Object *grid = HexGrid.Read<Object *>(system);
    auto *list = grid ? GridSectors.Read<game::List<Object *> *>(grid) : nullptr;
    if (!list) return sectors;
    int64_t playerId = player ? names::PlayerId(player) : 0;
    for (const auto &stored : ListItems(list, "sectors")) {
        Object *sector = stored.Get();
        if (!sector) continue;
        SectorView view;
        view.Q = SectorQ.Read<int>(sector);
        view.R = SectorR.Read<int>(sector);
        view.Center = PointOf(game::Run<Vector2>(CenterPosition, sector, grid));
        view.Explored = player && game::Run<bool>(IsVisibleByPlayer, sector, playerId);
        view.Cerberus = game::Run<bool>(HasCerberus, sector);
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
    return shipment;
}

std::vector<ShipmentView> ReadShipments(game::List<Object *> *items) {
    std::vector<ShipmentView> shipments;
    for (int i = 0; items && i < items->size; i++) {
        if (Object *item = items->items->m_Items[i]) shipments.push_back(ReadShipment(item));
    }
    return shipments;
}

ShipView ReadShipObject(Object *ship, Object *player) {
    ShipView view;
    view.Id = ObjectId(ship);
    view.Owner = Owner(ship);
    view.Type = NameOfData(ShipData(ship)).value_or("");
    view.Level = ShipUpgradeLevel.Read<int>(ship);
    view.Drone = IsDrone(ship);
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
            if (own) {
                actions::ModuleReadiness readiness = actions::CheckModule(player, ship, module);
                seen.Ready = readiness.Ready;
                seen.NotReady = std::move(readiness.Refusal);
                seen.NotReadyId = std::move(readiness.ReasonId);
            }
            view.Modules.push_back(std::move(seen));
        }
        slot++;
    }
    return view;
}

ObjectView ReadObject(Object *item) {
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
    return view;
}

}  // namespace

StarView ReadStar(Object *system, Object *player) {
    StarView star;
    star.Id = names::SolarSystemId.Read<int64_t>(system);
    star.Type = static_cast<StarType>(game::Run<int>(GetStarType, system));
    star.Owner = StarOwner.Read<int64_t>(system);
    star.Subtick = names::CurrentSubtick(system);
    for (const game::Ref &ship : SortedValues(SortedShips.Read<Object *>(system))) {
        star.Ships.push_back(ReadShipObject(ship.Get(), player));
    }
    for (const game::Ref &item : StaticObjects(system)) star.Objects.push_back(ReadObject(item.Get()));
    star.Sectors = ReadSectors(system, player);
    return star;
}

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
    return view;
}

}  // namespace hslabs::views
