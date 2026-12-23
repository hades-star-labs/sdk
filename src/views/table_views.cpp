// The game's tables a plan reads, and a building's purchase quote.
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/views/star_views.hpp>

#include <algorithm>
#include <cctype>

namespace hslabs::views {

using namespace hslabs::unstable;
using namespace hslabs::unstable::objects;
using game::Object;

namespace {

const game::ClassName LogicDataTables{"Logic", "Logic", "LogicDataTables"};
const game::FieldName YellowStarSectors{LogicDataTables, "m_lstYellowStarSectors"};
const game::FieldName PlanetData{LogicDataTables, "m_lstPlanetData"};
const game::FieldName SpaceBuildingData{LogicDataTables, "m_lstSpaceBuildingData"};
const game::FieldName PlanetLevelsTable{LogicDataTables, "m_planetLevelsTable"};
const game::MethodName GetRedStarScanner{LogicDataTables, "GetRedStarScanner", 0};
const game::MethodName GetSpaceBuildingByName{LogicDataTables, "GetSpaceBuildingByName", 1};

const game::ClassName LogicYellowStarSectorData{"Logic", "Logic", "LogicYellowStarSectorData"};
const game::MethodName GetPlanetTypes{LogicYellowStarSectorData, "get_PlanetTypes", 0};
const game::FieldName NumMoons{LogicYellowStarSectorData, "NumMoons"};
const game::FieldName AsteroidsMax{LogicYellowStarSectorData, "AsteroidsMax"};
const game::FieldName HydrogenPerDay{LogicYellowStarSectorData, "HydrogenPerDay"};
const game::FieldName NumBases{LogicYellowStarSectorData, "NumBases"};
const game::FieldName BaseType{LogicYellowStarSectorData, "BaseType"};
const game::FieldName BSAnomaly{LogicYellowStarSectorData, "BSAnomaly"};
const game::FieldName Weight{LogicYellowStarSectorData, "Weight"};
const game::FieldName MinScannerLevel{LogicYellowStarSectorData, "MinScannerLevel"};
const game::ClassName LogicCerberusStationData{"Logic", "Logic", "LogicCerberusStationData"};
const game::FieldName StationModel{LogicCerberusStationData, "Model"};

const game::ClassName LogicPlanetData{"Logic", "Logic", "LogicPlanetData"};
const game::FieldName ColonizeCost{LogicPlanetData, "ColonizeCost"};
const game::FieldName AppearanceModels{LogicPlanetData, "AppearanceModels"};

const game::ClassName LogicData{"Logic", "Logic", "LogicData"};
const game::MethodName GetNumLevels{LogicData, "get_NumLevels", 0};
const game::ClassName LogicSpaceBuildingData{"Logic", "Logic", "LogicSpaceBuildingData"};
const game::FieldName SeparateBuildingPerLevel{LogicSpaceBuildingData, "SeparateBuildingPerLevel"};
const game::FieldName Costs{LogicSpaceBuildingData, "m_costs"};
const game::FieldName ConstructionTimeSeconds{LogicSpaceBuildingData, "m_ConstructionTimeSeconds"};
const game::FieldName RSLevelReq{LogicSpaceBuildingData, "RSLevelReq"};
const game::FieldName SectorUnlockCost{LogicSpaceBuildingData, "SectorUnlockCost"};
const game::FieldName SectorUnlockTime{LogicSpaceBuildingData, "SectorUnlockTime"};

const game::ClassName LogicGlobals{"Logic", "Logic", "LogicGlobals"};
const game::MethodName RsLevelForPlanetUpgrade{LogicGlobals, "GetRsLevelRequiredForPlanetUpgrade", 1};
const game::MethodName BCStorageForPlanet{LogicGlobals, "GetBCStorageForPlanet", 2};
const game::MethodName CostForPlanetUpgrade{LogicGlobals, "GetCostForPlanetUpgrade", 1};
const game::MethodName PlanetUpgradeTime{LogicGlobals, "GetPlanetUpgradeTime", 1};

const game::ClassName LogicBuySpaceBuildingCommand{"Logic", "Logic", "LogicBuySpaceBuildingCommand"};
const game::MethodName NumSimilarBuildings{LogicBuySpaceBuildingCommand, "GetNumSimilarBuildingsInSolarSystem", 3};
const game::MethodName BuildingCost{LogicBuySpaceBuildingCommand, "GetBuildingCost", 3};
const game::MethodName BuildingConstructionTime{LogicBuySpaceBuildingCommand, "GetBuildingConstructionTime", 4};

std::vector<int> Ints(game::List<int> *list) {
    std::vector<int> values;
    for (int i = 0; list && i < list->size; i++) values.push_back(list->items->m_Items[i]);
    return values;
}

std::vector<Object *> Rows(game::List<Object *> *list) {
    std::vector<Object *> rows;
    for (int i = 0; list && i < list->size; i++) {
        if (Object *row = list->items->m_Items[i]) rows.push_back(row);
    }
    return rows;
}

int PlanetLevels() {
    auto *levels = PlanetLevelsTable.Read<game::List<Object *> *>(Tables());
    return levels ? levels->size : 0;
}

YellowStarSectorRowView ReadRow(Object *row) {
    YellowStarSectorRowView view;
    view.Index = DataIndex(row);
    view.Name = NameOfData(row).value_or("");
    view.Weight = Weight.Read<int>(row);
    view.MinScannerLevel = MinScannerLevel.Read<int>(row);
    view.BlueStarAnomaly = BSAnomaly.Read<bool>(row);
    view.PlanetTypes = Strings(game::CallVirtual<game::Array<game::String *> *>(row, GetPlanetTypes));
    if (auto *counts = NumMoons.Read<game::Array<int> *>(row)) {
        for (size_t i = 0; i < counts->capacity; i++) view.Moons += counts->m_Items[i];
    }
    view.AsteroidsMax = AsteroidsMax.Read<int>(row);
    view.HydrogenPerDay = HydrogenPerDay.Read<int>(row);
    view.Bases = NumBases.Read<int>(row);
    if (Object *base = BaseType.Read<Object *>(row)) {
        if (auto *model = StationModel.Read<game::String *>(base)) view.BaseModel = game::Text(model);
    }
    return view;
}

PlanetTypeView ReadPlanetType(Object *data, int levels) {
    PlanetTypeView view;
    view.Name = NameOfData(data).value_or("");
    view.ColonizeCost = ColonizeCost.Read<int>(data);
    view.Models = Strings(AppearanceModels.Read<game::Array<game::String *> *>(data));
    for (int level = 0; level < levels; level++) {
        view.CreditStorage.push_back(game::Run<int>(BCStorageForPlanet, Globals(), level, data));
    }
    return view;
}

BuildingTypeView ReadBuildingType(Object *data) {
    BuildingTypeView view;
    view.Name = NameOfData(data).value_or("");
    view.Levels = game::Run<int>(GetNumLevels, data);
    view.SeparatePerLevel = SeparateBuildingPerLevel.Read<bool>(data);
    view.Costs = Ints(Costs.Read<game::List<int> *>(data));
    view.BuildSeconds = Ints(ConstructionTimeSeconds.Read<game::List<int> *>(data));
    view.RedStarLevels = Ints(RSLevelReq.Read<game::List<int> *>(data));
    view.ScanCosts = Ints(SectorUnlockCost.Read<game::List<int> *>(data));
    view.ScanSeconds = Ints(SectorUnlockTime.Read<game::List<int> *>(data));
    return view;
}

}  // namespace

TablesView ReadTables() {
    TablesView tables;
    Object *all = Tables();
    for (Object *row : Rows(YellowStarSectors.Read<game::List<Object *> *>(all))) {
        tables.YellowStarSectors.push_back(ReadRow(row));
    }
    int levels = PlanetLevels();
    for (Object *data : Rows(PlanetData.Read<game::List<Object *> *>(all))) {
        tables.PlanetTypes.push_back(ReadPlanetType(data, levels));
    }
    for (Object *data : Rows(SpaceBuildingData.Read<game::List<Object *> *>(all))) {
        tables.BuildingTypes.push_back(ReadBuildingType(data));
    }
    for (int level = 0; level < levels; level++) {
        tables.PlanetUpgrades.push_back({game::Run<int>(CostForPlanetUpgrade, Globals(), level),
                                         game::Run<int>(PlanetUpgradeTime, Globals(), level),
                                         game::Run<int>(RsLevelForPlanetUpgrade, Globals(), level)});
    }
    if (Object *scanner = game::Run<Object *>(GetRedStarScanner, all)) {
        tables.RedStarScanner = NameOfData(scanner).value_or("");
    }
    tables.HydrogenUnit = FuelFPUnit();
    return tables;
}

std::optional<BuildingQuoteView> QuoteBuilding(Object *system, int64_t player, const std::string &type) {
    Object *data = game::Run<Object *>(GetSpaceBuildingByName, Tables(), game::NewString(type));
    if (!system || !data) return std::nullopt;
    return BuildingQuoteView{game::RunStatic<int>(NumSimilarBuildings, data, system, player),
                             game::RunStatic<int>(BuildingCost, data, system, player),
                             game::RunStatic<int>(BuildingConstructionTime, data, system, player, false)};
}

}  // namespace hslabs::views
