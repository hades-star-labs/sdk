#include "shipment_drone.hpp"

#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>

#include <algorithm>

namespace hslabs::views::details {

using namespace hslabs::unstable;
using namespace hslabs::unstable::objects;
using game::Object;

namespace {

const game::ClassName LogicModuleData{"Logic", "Logic", "LogicModuleData"};
const game::FieldName DroneDeliveryBonus{LogicModuleData, "DroneDeliveryBonus"};
const game::FieldName WaypointShipmentRewardBonus{LogicModuleData, "WaypointShipmentRewardBonus"};
const game::FieldName TradeBurstShipmentBonus{LogicModuleData, "TradeBurstShipmentBonus"};
const game::FieldName ExtraTradeSlots{LogicModuleData, "ExtraTradeSlots"};
const game::MethodName GetSpawnedShip{LogicModuleData, "GetSpawnedShip", 1};
const game::MethodName GetStarType{names::LogicSolarSystem, "GetStarType", 0};
const game::ClassName ActivateModule{"Logic", "Logic", "LogicCommandActivateModule"};
const game::MethodName PairModuleLevels{ActivateModule, "GetShipmentDronePairModuleLevels", 3};
const game::MethodName ActivationFuelCost{ActivateModule, "GetActivationFuelCost", 3};
const game::ClassName LogicDataTables{"Logic", "Logic", "LogicDataTables"};
const game::FieldName ShipDataList{LogicDataTables, "m_lstShipData"};
const game::FieldName ModuleDataList{LogicDataTables, "m_lstModuleData"};
const game::ClassName LogicCapitalShipData{"Logic", "Logic", "LogicCapitalShipData"};
const game::FieldName JobCapacity{LogicCapitalShipData, "_JobCapacity"};
const game::FieldName ShipUpgradeLevel{LogicCapitalShip, "ShipUpgradeLevel"};
const game::MethodName GetDockedRootPosition{LogicCapitalShip, "GetDockedRootPosition", 0};
const game::ClassName ShipDesign{"Logic", "Logic", "LogicShipDesign"};
const game::FieldName DesignModules{ShipDesign, "Modules"};
const game::MethodName GetTechManager{names::LogicHumanPlayer, "get_TechManager", 0};
const game::ClassName LogicTechManager{"Logic", "Logic", "LogicTechManager"};
const game::MethodName GetModuleBaseUnlockLevel{LogicTechManager, "GetModuleBaseUnlockLevel", 1};
const game::FieldName HexGrid{names::LogicSolarSystem, "HexGrid"};
const game::ClassName LogicHexGridMap{"Logic", "Logic", "LogicHexGridMap"};
const game::FieldName GridSectors{LogicHexGridMap, "Sectors"};
const game::MethodName GetSectorAtPosition{LogicHexGridMap, "GetSectorAtPosition", 1};
const game::ClassName LogicSector{"Logic", "Logic", "LogicSector"};
const game::FieldName SectorQ{LogicSector, "q"};
const game::FieldName SectorR{LogicSector, "r"};
const game::MethodName HasCerberus{LogicSector, "HasCerberus", 0};
const game::ClassName Pathfinding{"Logic", "Logic", "LogicWarpLanePathfinding"};
const game::MethodName NewPathfinding{Pathfinding, ".ctor", 0};
const game::MethodName FindAllAccessibleSectorsFrom{Pathfinding, "FindAllAccessibleSectorsFrom", 2};
const game::MethodName FindDirectWarpLanePath{Pathfinding, "FindDirectWarpLanePath", 3};

// list[index], or none out of range.
template <typename T>
std::optional<T> At(game::List<T> *list, int index) {
    if (!list || index < 0 || index >= list->size) return std::nullopt;
    return list->items->m_Items[index];
}

template <typename T>
std::vector<T> Items(game::List<T> *list) {
    if (!list) return {};
    return std::vector<T>(list->items->m_Items, list->items->m_Items + list->size);
}

std::pair<int, int> Hex(Object *sector) { return {SectorQ.Read<int>(sector), SectorR.Read<int>(sector)}; }

Object *NewFinder() {
    Object *finder = Pathfinding.Get().CreateNewInstance();
    game::Run<void>(NewPathfinding, finder);
    return finder;
}

std::optional<int> PayoutPercent(Object *player, Object *module) {
    int computer = -1, burst = -1;
    game::RunStatic<void>(PairModuleLevels, player, &computer, &burst);
    if (computer < 0 || burst < 0) return std::nullopt;
    auto *modules = ModuleDataList.Read<game::List<Object *> *>(Tables());
    std::optional<Object *> computerData = At(modules, 1), burstData = At(modules, 102);
    std::optional<int> own = At(DroneDeliveryBonus.Read<game::List<int> *>(ModuleData(module)), ModuleLevel(module));
    std::optional<int> fromComputer, fromBurst;
    if (computerData && *computerData) {
        fromComputer = At(WaypointShipmentRewardBonus.Read<game::List<int> *>(*computerData), computer);
    }
    if (burstData && *burstData) fromBurst = At(TradeBurstShipmentBonus.Read<game::List<int> *>(*burstData), burst);
    if (!own || !fromComputer || !fromBurst) return std::nullopt;
    return *own + *fromComputer + *fromBurst;
}

}  // namespace

void AddDroneBay(Object *system, Object *player, Object *ship, ShipView &view) {
    if (!game::IsA(ship, LogicCapitalShip)) return;
    if (IsDrone(ship)) {
        Vector2 root = game::Run<Vector2>(GetDockedRootPosition, ship);
        view.DroneRoot = Point{root.x, root.y};
    }
    int slot = 0;
    for (const game::Ref &ref : SlotModules(ship)) {
        Object *module = ref.Get();
        if (module && DroneDeliveryBonus.Read<game::List<int> *>(ModuleData(module))) {
            for (ModuleView &seen : view.Modules) seen.LaunchesDrone = seen.LaunchesDrone || seen.Slot == slot;
            if (view.DroneBay) {
                slot++;
                continue;
            }
            DroneBayView bay;
            bay.Slot = slot;
            if (system) {
                int spawned =
                    game::Run<int>(GetSpawnedShip, ModuleData(module), game::Run<int>(GetStarType, system));
                std::optional<Object *> data = At(ShipDataList.Read<game::List<Object *> *>(Tables()), spawned);
                auto *capacity = data && *data ? JobCapacity.Read<game::List<int> *>(*data) : nullptr;
                if (capacity && capacity->size > 0) {
                    bay.Hold = capacity->items->m_Items[std::min(ModuleLevel(module), capacity->size - 1)];
                }
                bay.LaunchHydrogen = game::RunStatic<int>(ActivationFuelCost, ship, module, system);
            }
            if (player && view.Owner == names::PlayerId(player)) bay.PayoutPercent = PayoutPercent(player, module);
            view.DroneBay = bay;
        }
        slot++;
    }
}

std::optional<std::pair<int, int>> SectorAt(Object *system, Point position) {
    Object *grid = system ? HexGrid.Read<Object *>(system) : nullptr;
    Object *sector = grid ? game::Run<Object *>(GetSectorAtPosition, grid, Vector2{position.X, position.Y}) : nullptr;
    if (!sector) return std::nullopt;
    return Hex(sector);
}

std::optional<std::vector<std::pair<int, int>>> DroneSectors(Object *system, int q, int r) {
    Object *grid = system ? HexGrid.Read<Object *>(system) : nullptr;
    Object *from = nullptr;
    for (Object *sector : Items(grid ? GridSectors.Read<game::List<Object *> *>(grid) : nullptr)) {
        if (sector && Hex(sector) == std::pair{q, r}) from = sector;
    }
    if (!from) return std::nullopt;
    std::vector<std::pair<int, int>> sectors;
    auto *all = game::Run<game::List<Object *> *>(FindAllAccessibleSectorsFrom, NewFinder(), system, from);
    for (Object *sector : Items(all)) {
        if (sector == from) {
            sectors.push_back(Hex(sector));
            continue;
        }
        if (game::Run<bool>(HasCerberus, sector)) continue;
        if (game::Run<Object *>(FindDirectWarpLanePath, NewFinder(), system, from, sector)) {
            sectors.push_back(Hex(sector));
        }
    }
    return sectors;
}

int DesignHold(Object *player, Object *ship, Object *design) {
    auto *capacity = JobCapacity.Read<game::List<int> *>(ShipData(ship));
    int hold = At(capacity, ShipUpgradeLevel.Read<int>(ship)).value_or(0);
    auto *modules = ModuleDataList.Read<game::List<Object *> *>(Tables());
    Object *tech = game::Run<Object *>(GetTechManager, player);
    for (int index : Items(DesignModules.Read<game::List<int> *>(design))) {
        std::optional<Object *> data = At(modules, index);
        if (!data || !*data) continue;
        auto *extra = ExtraTradeSlots.Read<game::List<int> *>(*data);
        int level = game::Run<int>(GetModuleBaseUnlockLevel, tech, index);
        hold += At(extra, level).value_or(0);
    }
    return hold;
}

}  // namespace hslabs::views::details
