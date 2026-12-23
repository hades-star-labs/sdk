#include "star_details.hpp"

#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>

#include <stdexcept>

namespace hslabs::views::details {

using namespace hslabs::unstable;
using namespace hslabs::unstable::objects;
using game::Object;

namespace {

const game::ClassName LogicTime{"Logic", "Logic", "LogicTime"};
const game::FieldName TicksPerSecondField{LogicTime, "TicksPerSecond"};

const game::ClassName LogicTransportItem{"Logic", "Logic", "LogicTransportItem"};
const game::FieldName ItemArtifact{LogicTransportItem, "Artifact"};
const game::FieldName EverBoosted{LogicTransportItem, "HasEverBeenAppliedArtifactBoost"};
const game::MethodName IsPaidCrystalShipment{LogicTransportItem, "IsPaidCrystalShipment", 0};
const game::ClassName LogicArtifactDescription{"Logic", "Logic", "LogicArtifactDescription"};
const game::FieldName ArtifactModuleType{LogicArtifactDescription, "ModuleType"};
const game::FieldName CreditResearchReward{LogicArtifactDescription, "CreditResearchReward"};
const game::FieldName TimeToResearch{LogicArtifactDescription, "TimeToResearchInSec"};
const game::ClassName LogicModuleData{"Logic", "Logic", "LogicModuleData"};
const game::ClassName SlotTypes{LogicModuleData, "ModuleSlotType"};

const game::FieldName JobRefreshEnabled{LogicStaticObject, "m_jobRefreshEnabled"};
const game::MethodName CanGenerateNow{LogicStaticObject, "CanGenerateShipmentsNow", 0};
const game::MethodName CanGenerateForArtifacts{LogicStaticObject, "CanGenerateShipmentsBecauseOfArtifacts", 0};
const game::ClassName ShipmentGeneration{"Logic", "Logic", "LogicShipmentGenerationComponent"};
const game::FieldName TicksForNext{ShipmentGeneration, "m_ticksForNextShipment"};
const game::ClassName LogicGameObject{"Logic", "Logic", "LogicGameObject"};
const game::MethodName GetShipmentGenerationPeriod{LogicGameObject, "GetShipmentGenerationPeriod", 1};
const game::ClassName LogicSpaceBuildingData{"Logic", "Logic", "LogicSpaceBuildingData"};
const game::FieldName SectorUnlockTime{LogicSpaceBuildingData, "SectorUnlockTime"};
const game::MethodName BuildingUpgradeLevel{LogicSpaceBuilding, "get_UpgradeLevel", 0};
const game::MethodName RemainingBuildSeconds{LogicSpaceBuilding, "GetRemainingConstructionOrUpgradeTimeInSeconds", 0};
const game::MethodName TotalBuildSeconds{LogicSpaceBuilding, "GetTotalTimeToConstructOrUpgradeToNextLevel", 0};
const game::ClassName LogicSectorScannerComponent{"Logic", "Logic", "LogicSectorScannerComponent"};
const game::FieldName ScanSectorQ{LogicSectorScannerComponent, "m_sectorQ"};
const game::FieldName ScanSectorR{LogicSectorScannerComponent, "m_sectorR"};
const game::FieldName TicksForScout{LogicSectorScannerComponent, "m_ticksRemainingForScout"};
const game::ClassName LogicGlobals{"Logic", "Logic", "LogicGlobals"};
const game::FieldName WarpLaneActivationHrs{LogicGlobals, "WarpLaneActivationTimeHrs"};

const game::ClassName LogicPlanet{"Logic", "Logic", "LogicPlanet"};
const game::MethodName PlanetUpgradeLevel{LogicPlanet, "get_UpgradeLevel", 0};
const game::ClassName LogicMoon{"Logic", "Logic", "LogicMoon"};
const game::MethodName GetMoonSize{LogicMoon, "get_MoonSize", 0};
const game::FieldName OrbitingPlanetId{LogicMoon, "m_orbitingPlanetId"};
const game::MethodName GetOrbitComponent{LogicMoon, "GetOrbitComponent", 0};
const game::ClassName LogicOrbitComponent{"Logic", "Logic", "LogicOrbitComponent"};
const game::MethodName OrbitCenter{LogicOrbitComponent, "get_OrbitCenter", 0};
const game::MethodName OrbitRadius{LogicOrbitComponent, "get_OrbitRadius", 0};
const game::MethodName RotationAngle{LogicOrbitComponent, "get_RotationAngle", 0};
const game::MethodName PeriodInSeconds{LogicOrbitComponent, "get_PeriodInSeconds", 0};
const game::ClassName LogicAsteroidField{"Logic", "Logic", "LogicAsteroidField"};
const game::MethodName HydroRemainingInteger{LogicAsteroidField, "client_HydroQuantityRemainingIntegerForPlayer", 1};
const game::MethodName HydroRemainingFP3{LogicAsteroidField, "HydroQuantityRemainingFP3ForPlayer", 1};

const game::FieldName AIHandler{LogicCapitalShip, "AIHandler"};
const game::FieldName RushYSSpeedIncr{LogicModuleData, "RushYSSpeedIncr"};
const game::FieldName RushYSHydroDc{LogicModuleData, "RushYSHydroDc"};
const game::FieldName DroneLifetimeTicks{LogicCapitalShip, "m_droneLifetimeTicks"};
const game::MethodName GetTradeJobCapacity{LogicCapitalShip, "GetTradeJobCapacity", 2};
const game::ClassName LogicShipmentDroneAIHandler{"Logic", "Logic", "LogicShipmentDroneAIHandler"};
const game::FieldName HydroOnBoard{LogicShipmentDroneAIHandler, "m_hydroOnBoard"};

const game::ClassName LogicSector{"Logic", "Logic", "LogicSector"};
const game::MethodName CanBeUnlocked{LogicSector, "CanBeUnlocked", 2};
const game::FieldName PlayersWithAccessField{names::LogicSolarSystem, "PlayersWithAccess"};

const game::FieldName PlayerName{names::LogicPlayer, "Name"};
const game::MethodName GetXPManager{names::LogicHumanPlayer, "get_XPManager", 0};
const game::MethodName GetPremiumCurrency{names::LogicHumanPlayer, "get_PremiumCurrency", 0};
const game::FieldName AllianceLevel{names::LogicHumanPlayer, "AllianceLevel"};
const game::ClassName LogicXPManager{"Logic", "Logic", "LogicXPManager"};
const game::MethodName GetLevel{LogicXPManager, "GetLevel", 0};
const game::MethodName XPForLevel{LogicXPManager, "GetXPForLevel", 1};
const game::MethodName GetXP{LogicXPManager, "get_XP", 0};
const game::ClassName LogicAlliance{"Logic", "Logic", "LogicAlliance"};
const game::MethodName ModifyPassiveIncome{LogicAlliance, "ModifyPassiveIncomeAmount", 2};
const game::ClassName LogicEconomyManager{"Logic", "Logic", "LogicEconomyManager"};
const game::FieldName MaxBCStorage{LogicEconomyManager, "MaxBCStorage"};
const game::MethodName StoredFuelInt{LogicEconomyManager, "get_StoredFuelInt", 0};
const game::MethodName MaxFuelStorageInt{LogicEconomyManager, "get_MaxFuelStorageInt", 0};
const game::FieldName TotalBCPerHour{LogicEconomyManager, "TotalBCChangePerHr"};
const game::FieldName TotalFuelPerHour{LogicEconomyManager, "TotalFuelChangePerHr"};
const game::MethodName SecondsToHourlyDrop{LogicEconomyManager, "Client_GetSecondsRemainingForHourlyDrop", 0};
const game::FieldName ShipSlotsUsed{LogicEconomyManager, "ShipSlotsUsed"};
const game::FieldName MaxFleetSlots{LogicEconomyManager, "MaxFleetSlots"};

const game::FieldName ArtifactYield{LogicArtifactDescription, "ArtifactYieldBonus"};
const game::FieldName ArtifactQuantum{LogicArtifactDescription, "QuantumData"};
const game::FieldName QuantumBoosted{LogicTransportItem, "HasEverBeenQuantumBoosted"};
const game::FieldName QuantumCredits{LogicTransportItem, "QuantumCreditReward"};
const game::FieldName Origin{LogicTransportItem, "ShipmentOriginPlayerId"};

const game::ClassName StorageComponent{"Logic", "Logic", "LogicArtifactStorageComponent"};
const game::FieldName MaxArtifacts{StorageComponent, "MaxArtifacts"};
const game::ClassName TransferComponent{"Logic", "Logic", "LogicArtifactTransferComponent"};
const game::FieldName TransferDeposit{TransferComponent, "HydrogenDeposit"};
const game::FieldName TransferAuto{TransferComponent, "AutoTransferEnabled"};
const game::ClassName BoostComponent{"Logic", "Logic", "LogicArtifact2xBoostComponent"};
const game::FieldName BoostMax{BoostComponent, "MaxArtifactsToBoost"};
const game::FieldName BoostCurrent{BoostComponent, "CurrentNumArtifactsBoosted"};
const game::ClassName CerberusStation{"Logic", "Logic", "LogicCerberusStation"};
const game::FieldName StationHp{CerberusStation, "m_hp"};
const game::FieldName StationShield{CerberusStation, "m_shield"};
const game::FieldName StationVulnerableTo{CerberusStation, "VulnerableToPlayer"};

const game::ClassName PlayerInfo{"Logic", "Logic", "LogicPlayerInfo"};
const game::FieldName InfoPlayerId{PlayerInfo, "PlayerID"};
const game::FieldName InfoPlayerName{PlayerInfo, "PlayerName"};
const game::FieldName InfoRSLevel{PlayerInfo, "RSLevel"};
const game::FieldName AllPlayers{names::LogicSolarSystem, "m_lstAllPlayersInThisSystem"};

const game::FieldName QuantumStarField{names::LogicSolarSystem, "QuantumStar"};
const game::ClassName InstanceData{"Logic", "Logic", "LogicQuantumStarInstanceData"};
const game::FieldName StarLevel{InstanceData, "StarLevel"};
const game::FieldName AllianceId{InstanceData, "AllianceID"};
const game::FieldName Gates{InstanceData, "m_lstGates"};
const game::FieldName NumDaysPerReveal{InstanceData, "NumDaysPerReveal"};
const game::FieldName TicksToReveal{InstanceData, "TicksRemainingUntilDarkNebulaAreaIsRevealed"};
const game::FieldName TicksToConceal{InstanceData, "TicksRemainingUntilDarkNebulaAreaIsConcealed"};
const game::FieldName HoursRushed{InstanceData, "NumHoursAlreadyRushed"};
const game::FieldName SupernovaTimestamp{InstanceData, "SupernovaTimestamp"};
const game::FieldName LastTotalHydro{InstanceData, "LastFlareupTotalHydro"};
const game::FieldName LastCollectedHydro{InstanceData, "LastFlareupCollectedHydro"};
const game::FieldName ShipmentMultiplier{InstanceData, "ShipmentValueMultiplierFP"};
const game::FieldName ShipmentsCollected{InstanceData, "ShipmentsCollectedOnLastFlareup"};
const game::FieldName BasesDestroyed{InstanceData, "CerberusBasesDestroyedCounter"};
const game::FieldName ShowIcePlanet{InstanceData, "ShowIcePlanetOnNextFlareup"};
const game::ClassName IncomingGate{"Logic", "Logic", "LogicQuantumStarIncomingGate"};
const game::FieldName GateObjectId{IncomingGate, "GateObjectID"};
const game::FieldName GateMember{IncomingGate, "Member"};
const game::FieldName GateBoosts{IncomingGate, "EnableQuantumBoostsDuringFlareup"};

const game::FieldName SystemLog{names::LogicSolarSystem, "SystemLog"};
const game::ClassName LogEntry{"Logic", "Logic", "LogicStarSystemLogEntry"};
const game::ClassName LogEntryType{LogEntry, "LogEntryType"};
const game::FieldName EntryType{LogEntry, "EntryType"};
const game::FieldName EntryPlayer{LogEntry, "PlayerInfo"};
const game::FieldName EntryPlayer2{LogEntry, "PlayerInfo2"};
const game::FieldName EntryPlayerIdOld{LogEntry, "PlayerID_deprecated_use_info_if_available"};
const game::FieldName EntryTimestamp{LogEntry, "Timestamp"};
const game::FieldName EntryObjectId{LogEntry, "ObjectID"};
const game::FieldName EntryDataIdx{LogEntry, "DataIdx"};
const game::FieldName EntryPosition{LogEntry, "Position"};
const game::FieldName EntryChannel{LogEntry, "ChannelIdx"};

const game::FieldName TicksLeftToColonizeOrUpgrade{LogicPlanet, "m_ticksLeftToColonizeOrUpgrade"};
const game::MethodName GetOwnerPlayerBuilding{names::LogicSolarSystem, "GetOwnerPlayerBuilding", 2};
const game::ClassName LogicDataTables{"Logic", "Logic", "LogicDataTables"};
const game::MethodName GetRedStarScanner{LogicDataTables, "GetRedStarScanner", 0};

int TicksPerSecond() { return TicksPerSecondField.Read<int>(nullptr); }

std::optional<PlayerInfoView> Info(Object *info) {
    if (!info) return std::nullopt;
    auto *name = InfoPlayerName.Read<game::String *>(info);
    return PlayerInfoView{InfoPlayerId.Read<int64_t>(info), name ? game::Text(name) : "",
                          InfoRSLevel.Read<uint8_t>(info)};
}

}  // namespace

void AddShipment(Object *item, ShipmentView &view) {
    view.ResourceType = ResourceType(item);
    view.PaidCrystal = game::Run<bool>(IsPaidCrystalShipment, item);
    view.EverBoosted = EverBoosted.Read<bool>(item);
    if (Object *artifact = ItemArtifact.Read<Object *>(item)) {
        view.ArtifactSlotType = ArtifactModuleType.Read<int>(artifact);
        view.ArtifactSlotTypeName = game::EnumName(SlotTypes, view.ArtifactSlotType);
        view.ArtifactCreditReward = CreditResearchReward.Read<int>(artifact);
        view.ArtifactResearchSeconds = TimeToResearch.Read<int>(artifact);
        view.ArtifactYield = ArtifactYield.Read<int>(artifact);
        view.QuantumArtifact = ArtifactQuantum.Read<Object *>(artifact) != nullptr;
    }
    view.QuantumBoosted = QuantumBoosted.Read<bool>(item);
    view.QuantumCredits = QuantumCredits.Read<int>(item);
    view.Origin = Origin.Read<int64_t>(item);
}

void AddObject(Object *item, int64_t playerId, ObjectView &view) {
    view.MakesShipments = JobRefreshEnabled.Read<bool>(item);
    view.MaxShipments = MaxShipments(item);
    view.HoldsShipments = SupportsShipments(item);
    if (view.HoldsShipments) view.FreeRoom = FreeOutpostCapacity(item);
    Vector2 dock = DockPosition(item);
    view.Dock = {dock.x, dock.y};
    if (Object *timer = Component(item, ShipmentGeneration)) {
        view.ShipmentTimer = ShipmentTimerView{TicksForNext.Read<int>(timer),
                                               game::CallVirtual<int>(item, GetShipmentGenerationPeriod, -1),
                                               game::CallVirtual<bool>(item, CanGenerateNow)};
    }
    view.CanMakeShipmentsNow =
        game::CallVirtual<bool>(item, CanGenerateNow) && game::CallVirtual<bool>(item, CanGenerateForArtifacts);
    if (view.Lane) view.Lane->ActivationSeconds = LaneActivationSeconds();
    if (game::IsA(item, LogicPlanet)) {
        view.Level = game::Run<int>(PlanetUpgradeLevel, item);
        view.Upgrading = TicksLeftToColonizeOrUpgrade.Read<int>(item) > 0;
    }
    if (game::IsA(item, LogicSpaceBuilding)) {
        int level = game::Run<int>(BuildingUpgradeLevel, item);
        view.Level = level;
        if (IsUnderConstruction(item)) {
            view.Construction =
                ConstructionView{game::Run<int>(RemainingBuildSeconds, item), game::Run<int>(TotalBuildSeconds, item)};
        }
        if (Object *scanner = Component(item, LogicSectorScannerComponent)) {
            ScannerView scan;
            Object *data = Data(item);
            scan.ScanSeconds = 3600;
            if (data && game::IsA(data, LogicSpaceBuildingData) && level >= 0) {
                auto *times = SectorUnlockTime.Read<game::List<int> *>(data);
                if (!times) throw std::invalid_argument("a scanner's building has no list of scan times");
                if (level < times->size) scan.ScanSeconds = times->items->m_Items[level];
            }
            scan.TicksLeft = TicksForScout.Read<int>(scanner);
            if (scan.TicksLeft >= 0) {
                scan.Target = std::pair{ScanSectorQ.Read<int>(scanner), ScanSectorR.Read<int>(scanner)};
                scan.SecondsLeft = scan.TicksLeft / TicksPerSecond();
            } else {
                scan.TicksLeft = -1;
            }
            view.Scanner = scan;
        }
    }
    if (game::IsA(item, LogicMoon)) {
        Object *orbit = game::Run<Object *>(GetOrbitComponent, item);
        Vector2 centre = game::Run<Vector2>(OrbitCenter, orbit);
        view.Moon = MoonView{game::Run<int>(GetMoonSize, item),
                             OrbitingPlanetId.Read<int>(item),
                             {centre.x, centre.y},
                             game::Run<int>(OrbitRadius, orbit),
                             game::Run<int>(RotationAngle, orbit),
                             game::Run<int>(PeriodInSeconds, orbit)};
    }
    if (game::IsA(item, LogicAsteroidField)) {
        view.HydrogenLeft = game::Run<int>(HydroRemainingInteger, item, playerId);
        view.HydrogenLeftFP3 = game::Run<int>(HydroRemainingFP3, item, playerId);
    }
    if (Object *storage = Component(item, StorageComponent)) view.StorageMax = MaxArtifacts.Read<int>(storage);
    if (Object *transfer = Component(item, TransferComponent)) {
        view.Transfer = TransferView{TransferDeposit.Read<int>(transfer), TransferAuto.Read<bool>(transfer)};
    }
    if (Object *boost = Component(item, BoostComponent)) {
        view.ArtifactBoost = std::pair{BoostMax.Read<int>(boost), BoostCurrent.Read<int>(boost)};
    }
    if (game::IsA(item, CerberusStation)) {
        view.CerberusBase = CerberusBaseView{StationHp.Read<int>(item), StationShield.Read<int>(item),
                                             Info(StationVulnerableTo.Read<Object *>(item))};
    }
}

void AddShip(Object *ship, ShipView &view) {
    if (game::IsA(ship, LogicCapitalShip)) view.HydrogenPer5000 = FuelUsePer5000Distance(ship);
    for (Object *module : SlotModules(ship)) {
        if (!module || RushYSSpeedIncr.Read<int>(ModuleData(module)) <= 0) continue;
        auto *discounts = RushYSHydroDc.Read<game::List<int> *>(ModuleData(module));
        int level = ModuleLevel(module);
        if (discounts && level >= 0 && level < discounts->size) view.RushDiscount = discounts->items->m_Items[level];
        break;
    }
    int used = 0, total = 0;
    game::Run<void>(GetTradeJobCapacity, ship, &used, &total);
    view.HoldUsed = used;
    view.HoldSize = total;
    Object *handler = AIHandler.Read<Object *>(ship);
    if (handler && game::IsA(handler, LogicShipmentDroneAIHandler)) {
        view.ShipmentDrone =
            std::pair{HydroOnBoard.Read<int>(handler), DroneLifetimeTicks.Read<int>(ship) / TicksPerSecond()};
    }
}

void AddSector(Object *system, Object *sector, int64_t playerId, SectorView &view) {
    view.Scannable = playerId != 0 && !view.Explored && game::Run<bool>(CanBeUnlocked, sector, system, playerId);
}

void AddPlayer(Object *player, PlayerView &view) {
    auto *name = PlayerName.Read<game::String *>(player);
    view.Name = name ? game::Text(name) : "";
    Object *xp = game::Run<Object *>(GetXPManager, player);
    view.Level = game::Run<int>(GetLevel, xp);
    view.XP = game::Run<int>(GetXP, xp);
    view.LevelXP = game::RunStatic<int>(XPForLevel, view.Level);
    view.NextLevelXP = game::RunStatic<int>(XPForLevel, view.Level + 1);
    Object *economy = Economy(player);
    int alliance = AllianceLevel.Read<int>(player);
    view.CreditCap = MaxBCStorage.Read<int>(economy);
    view.Hydrogen = game::Run<int>(StoredFuelInt, economy);
    view.HydrogenCap = game::Run<int>(MaxFuelStorageInt, economy);
    view.CreditsPerHour = game::RunStatic<int>(ModifyPassiveIncome, TotalBCPerHour.Read<int>(economy), alliance);
    view.HydrogenPerHour = game::RunStatic<int>(ModifyPassiveIncome, TotalFuelPerHour.Read<int>(economy), alliance);
    view.NextIncomeSeconds = game::Run<int>(SecondsToHourlyDrop, economy);
    view.Crystals = game::Run<int>(GetPremiumCurrency, player);
    view.Ships = ShipSlotsUsed.Read<int>(economy);
    view.ShipSlots = MaxFleetSlots.Read<int>(economy);
}

int LaneActivationSeconds() { return WarpLaneActivationHrs.Read<int>(Globals()) * 3600; }

std::vector<int64_t> PlayersWithAccess(Object *system) {
    std::vector<int64_t> players;
    auto *list = PlayersWithAccessField.Read<game::List<int64_t> *>(system);
    for (int i = 0; list && i < list->size; i++) players.push_back(list->items->m_Items[i]);
    return players;
}

int RedStarScannerLevel(Object *system) {
    Object *scanner =
        game::Run<Object *>(GetOwnerPlayerBuilding, system, game::Run<Object *>(GetRedStarScanner, Tables()), false);
    return scanner ? game::Run<int>(BuildingUpgradeLevel, scanner) + 1 : 0;
}

std::vector<PlayerInfoView> Players(Object *system) {
    std::vector<PlayerInfoView> players;
    for (const auto &[id, info] : game::DictionaryEntries<int64_t, Object *>(AllPlayers.Read<Object *>(system))) {
        if (auto player = Info(info)) players.push_back(*player);
    }
    return players;
}

std::optional<QuantumStarView> Quantum(Object *system) {
    Object *data = QuantumStarField.Read<Object *>(system);
    if (!data) return std::nullopt;
    QuantumStarView view;
    view.Level = StarLevel.Read<int>(data);
    view.Alliance = AllianceId.Read<int64_t>(data);
    view.TicksToReveal = TicksToReveal.Read<int>(data);
    view.TicksToConceal = TicksToConceal.Read<int>(data);
    view.DaysPerReveal = NumDaysPerReveal.Read<int>(data);
    view.HoursRushed = HoursRushed.Read<int>(data);
    view.Supernova = SupernovaTimestamp.Read<int>(data);
    view.LastTotalHydrogen = LastTotalHydro.Read<int64_t>(data);
    view.LastCollectedHydrogen = LastCollectedHydro.Read<int64_t>(data);
    view.ShipmentMultiplierFP = ShipmentMultiplier.Read<int>(data);
    view.ShipmentsCollected = ShipmentsCollected.Read<int>(data);
    view.BasesDestroyed = BasesDestroyed.Read<int>(data);
    view.ShowIcePlanet = ShowIcePlanet.Read<bool>(data);
    if (auto *gates = Gates.Read<game::List<Object *> *>(data)) {
        for (const auto &stored : ListItems(gates, "Quantum Star gates")) {
            Object *gate = stored.Get();
            if (!gate) continue;
            view.Gates.push_back(
                {GateObjectId.Read<int>(gate), Info(GateMember.Read<Object *>(gate)), GateBoosts.Read<bool>(gate)});
        }
    }
    return view;
}

std::vector<LogEntryView> Log(Object *system) {
    std::vector<LogEntryView> log;
    auto *list = SystemLog.Read<game::List<Object *> *>(system);
    if (!list) return log;
    for (const auto &stored : ListItems(list, "the star's log")) {
        Object *entry = stored.Get();
        if (!entry) continue;
        Vector2 at = EntryPosition.Read<Vector2>(entry);
        log.push_back({game::EnumName(LogEntryType, EntryType.Read<int>(entry)),
                       EntryTimestamp.Read<int>(entry),
                       Info(EntryPlayer.Read<Object *>(entry)),
                       EntryPlayerIdOld.Read<int64_t>(entry),
                       Info(EntryPlayer2.Read<Object *>(entry)),
                       EntryObjectId.Read<int>(entry),
                       EntryDataIdx.Read<int>(entry),
                       {at.x, at.y},
                       EntryChannel.Read<uint8_t>(entry)});
    }
    return log;
}

}  // namespace hslabs::views::details
