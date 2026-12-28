// The rows of an object's info screen, as the client's info dialog lists them (ClientObjectInfoDialog, filled by each
// object's FillInfoItems): the game's own functions give each value, now and at the next level.
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/views/star_views.hpp>

namespace hslabs::views {

using namespace hslabs::unstable;
using namespace hslabs::unstable::objects;
using game::Object;

namespace {

const game::ClassName LogicPlanet{"Logic", "Logic", "LogicPlanet"};
const game::MethodName PlanetUpgradeLevel{LogicPlanet, "get_UpgradeLevel", 0};
const game::MethodName PlanetData{LogicPlanet, "getPlanetData", 0};
const game::MethodName NumMoons{LogicPlanet, "GetNumMoons", 0};
const game::MethodName MaxShipments{LogicPlanet, "GetMaxShipments", 0};
const game::MethodName MaxShipmentsForLevel{LogicPlanet, "GetMaxShipmentsForPlanetLevel", 1};
const game::MethodName GenerationPeriod{LogicPlanet, "GetShipmentGenerationPeriod", 1};
const game::MethodName ShipmentValue{LogicStaticObject, "GetShipmentBaseCreditValue", 0};
const game::ClassName LogicPlanetData{"Logic", "Logic", "LogicPlanetData"};
const game::FieldName MaxUpgradeLevel{LogicPlanetData, "MaxUpgradeLevel"};

const game::ClassName LogicGlobals{"Logic", "Logic", "LogicGlobals"};
const game::MethodName ShipmentCreditsPerDay{LogicGlobals, "GetShipmentCRValuePerDay", 2};
const game::MethodName CreditsPerHour{LogicGlobals, "GetBCIncomePerHrForPlanet", 2};
const game::MethodName CreditStorage{LogicGlobals, "GetBCStorageForPlanet", 2};
const game::MethodName HydrogenPerHour{LogicGlobals, "GetFuelIncomePerHrForPlanet", 2};
const game::MethodName HydrogenStorage{LogicGlobals, "GetFuelStorageForPlanet", 2};
const game::FieldName StarterPack2Boost{LogicGlobals, "SP2ShipmentsBoostPct"};

const game::ClassName LogicHumanPlayer{"Logic", "Logic", "LogicHumanPlayer"};
const game::MethodName HasStarterPack2{LogicHumanPlayer, "get_HasStarterPack2", 0};

InfoRowView Row(const char *label, const char *description, InfoRowView::Kind kind, int64_t now,
                std::optional<int64_t> next = std::nullopt) {
    InfoRowView row;
    row.Label = label;
    row.Description = description;
    row.Value = kind;
    row.Now = now;
    row.Next = next;
    return row;
}

// ClientPlanet.FillInfoItems, outside a White Star: a colonised planet's level, shipments, credits and hydrogen.
void PlanetRows(Object *planet, Object *player, std::vector<InfoRowView> &rows) {
    int level = game::Run<int>(PlanetUpgradeLevel, planet);
    if (level < 0 || Owner(planet) == 0) return;
    Object *data = game::Run<Object *>(PlanetData, planet);
    Object *globals = Globals();
    using Kind = InfoRowView::Kind;
    InfoRowView levelRow = Row("TID_PLANET_LEVEL_DESCR", "TID_PLANET_LEVEL_INFO", Kind::Count, level + 1, level + 2);
    levelRow.Of = MaxUpgradeLevel.Read<int>(data);
    rows.push_back(levelRow);
    // A starter pack raises the shipments' yield (SP2ShipmentsBoostPct), as the client works it out in floats.
    bool boosted = player && game::Run<bool>(HasStarterPack2, player);
    float boost = boosted ? 1.0f + float(StarterPack2Boost.Read<int>(globals)) / 100.0f : 1.0f;
    int moons = 1 + game::Run<int>(NumMoons, planet);
    auto yield = [&](int at) {
        return int(float(game::Run<int>(ShipmentCreditsPerDay, globals, at, data) * moons) * boost);
    };
    InfoRowView yieldRow = Row("TID_PLANET_UPG_SHIPMENT_YIELD", "TID_PLANET_UPG_SHIPMENT_YIELD_DESCR", Kind::Count,
                               yield(level), yield(level + 1));
    yieldRow.Unit = "TID_INFO_VALUE_PER_DAY";
    yieldRow.Resource = InfoRowView::Credits;
    yieldRow.Boosted = boosted;
    rows.push_back(yieldRow);
    InfoRowView value = Row("TID_PLANET_UPG_CURRENT_SHIPMENT_VALUE", "TID_PLANET_UPG_CURRENT_SHIPMENT_VALUE_DESCR",
                            Kind::Count, game::Run<int>(ShipmentValue, planet));
    value.Resource = InfoRowView::Credits;
    rows.push_back(value);
    rows.push_back(Row("TID_SHIPMENT_GEN_PERIOD", "TID_SHIPMENT_GEN_PERIOD_DESCR", Kind::Seconds,
                       game::Run<int>(GenerationPeriod, planet, -1),
                       game::Run<int>(GenerationPeriod, planet, level + 1)));
    rows.push_back(Row("TID_NUM_SHIPMENTS_MAX", "TID_NUM_SHIPMENTS_MAX_DESCR", Kind::Count,
                       game::Run<int>(MaxShipments, planet), game::RunStatic<int>(MaxShipmentsForLevel, level + 1)));
    struct Resource {
        const char *label;
        const game::MethodName &method;
        const char *unit;
        int icon;
    };
    for (const Resource &resource :
         {Resource{"TID_PLANET_UPG_CREDIT_YIELD", CreditsPerHour, "TID_INFO_VALUE_PER_HR", InfoRowView::Credits},
          Resource{"TID_PLANET_UPG_CREDIT_STORE", CreditStorage, "", InfoRowView::None},
          Resource{"TID_PLANET_UPG_HYDROGEN_YIELD", HydrogenPerHour, "TID_INFO_VALUE_PER_HR", InfoRowView::Hydrogen},
          Resource{"TID_PLANET_UPG_HYDROGEN_STORE", HydrogenStorage, "", InfoRowView::None}}) {
        InfoRowView row = Row(resource.label, "", Kind::Count, game::Run<int>(resource.method, globals, level, data),
                              game::Run<int>(resource.method, globals, level + 1, data));
        row.Description = std::string(resource.label) + "_DESCR";
        row.Unit = resource.unit;
        row.Resource = resource.icon;
        rows.push_back(row);
    }
}

const game::MethodName BuildingUpgradeLevel{LogicSpaceBuilding, "get_UpgradeLevel", 0};
const game::MethodName BuildingMaxShipments{LogicSpaceBuilding, "GetMaxShipments", 0};
const game::MethodName MaxShipmentsForStationLevel{LogicSpaceBuilding, "GetMaxShipmentsForTradeStationLevel", 2};
const game::ClassName LogicData{"Logic", "Logic", "LogicData"};
const game::MethodName NumLevels{LogicData, "get_NumLevels", 0};
const game::ClassName LogicSpaceBuildingData{"Logic", "Logic", "LogicSpaceBuildingData"};
const game::FieldName SeparateBuildingPerLevel{LogicSpaceBuildingData, "SeparateBuildingPerLevel"};
const game::FieldName HarvesterHydrogenPerDay{LogicSpaceBuildingData, "SHHydroPerDay"};
const game::FieldName RelayHydrogenPerShipment{LogicSpaceBuildingData, "HydroCostPerShipment"};
const game::FieldName RelayBonusPct{LogicSpaceBuildingData, "RelayBonusPct"};
const game::FieldName ShipyardCapacity{LogicSpaceBuildingData, "ShipyardCapacity"};
const game::FieldName StationCreditsPerDay{LogicSpaceBuildingData, "TotalShipmentCRPerDay"};
const game::ClassName LogicShipmentTeleportComponent{"Logic", "Logic", "LogicShipmentTeleportComponent"};

const game::ClassName LogicDataTables{"Logic", "Logic", "LogicDataTables"};
const game::MethodName GetRedStarScanner{LogicDataTables, "GetRedStarScanner", 0};
const game::MethodName GetBlueStarScanner{LogicDataTables, "GetBlueStarScanner", 0};
const game::MethodName GetRegularRedStarGenData{LogicDataTables, "GetRegularRedStarGenData", 0};
const game::MethodName GetDarkRedStarGenData{LogicDataTables, "GetDarkRedStarGenData", 0};
const game::ClassName LogicSolarSystemGenData{"Logic", "Logic", "LogicSolarSystemGenData"};
const game::FieldName SearchHydrogen{LogicSolarSystemGenData, "HydrogenSearchCostPerRsLevel"};
const game::FieldName MaxBattleships{LogicSolarSystemGenData, "MaxBattleshipsPerPlayer"};
const game::FieldName OptimalInfluence{LogicSolarSystemGenData, "RegularInfuenceRange_Max"};
const game::FieldName MaxInfluence{LogicSolarSystemGenData, "MaxInfluence"};
const game::FieldName CreditAsteroids{LogicSolarSystemGenData, "CroidAmt"};

const game::MethodName RedStarManager{LogicHumanPlayer, "get_RedStarManager", 0};
const game::MethodName BlueStarManager{LogicHumanPlayer, "get_BlueStarManager", 0};
const game::FieldName NextCreditAsteroids{LogicHumanPlayer, "NextRSCreditAsteroidTs"};
const game::FieldName NextRichDarkRedStar{LogicHumanPlayer, "NextDRSRickArtifactsTs"};
const game::ClassName LogicStarManager{"Logic", "Logic", "LogicStarManager"};
const game::MethodName MaxRedStarMissionLevel{LogicStarManager, "GetMaxRedStarMissionLevel", 0};
const game::MethodName SecondsToDailyRewards{LogicStarManager, "GetSecondsUntilNextDailyRewards", 0};
const game::ClassName LogicTime{"Logic", "Logic", "LogicTime"};
const game::MethodName SecondsUntil{LogicTime, "GetSecondsUntilFutureTimestamp", 1};

// A table's value at a level, as the client indexes it; 0 past its end.
int At(game::List<int> *list, int index) {
    return list && index >= 0 && index < list->size ? list->items->m_Items[index] : 0;
}

// A row whose value is a table's at the level now and at the next.
InfoRowView LevelRow(const char *label, const char *description, game::List<int> *table, int level, int next) {
    return Row(label, description, InfoRowView::Kind::Count, At(table, level), At(table, next));
}

// ClientSpaceBuilding.FillInfoItems: a built building's level and what it does at it, now and at the next level.
void BuildingRows(Object *system, Object *building, Object *player, std::vector<InfoRowView> &rows) {
    int level = game::Run<int>(BuildingUpgradeLevel, building);
    if (level == -1) return;
    Object *data = Data(building);
    int levels = game::Run<int>(NumLevels, data);
    int next = level < levels - 1 ? level + 1 : level;
    using Kind = InfoRowView::Kind;
    if (!SeparateBuildingPerLevel.Read<bool>(data)) {
        InfoRowView row = Row("TID_BUILDING_LEVEL_DESCR", "", Kind::Count, level + 1, next + 1);
        row.Of = levels;
        rows.push_back(row);
    }
    if (auto *harvest = HarvesterHydrogenPerDay.Read<game::List<int> *>(data)) {
        rows.push_back(LevelRow("TID_HARVESTER_HYDRO_PER_DAY_INFO", "TID_HARVESTER_HYDRO_PER_DAY_INFO_DESCR", harvest,
                                level, next));
    }
    auto *relayCost = RelayHydrogenPerShipment.Read<game::List<int> *>(data);
    if (relayCost && Component(building, LogicShipmentTeleportComponent)) {
        InfoRowView bonus = LevelRow("TID_RELAY_BONUS_PCT", "TID_RELAY_BONUS_PCT_DESCR",
                                     RelayBonusPct.Read<game::List<int> *>(data), level, next);
        bonus.Value = Kind::Percent;
        rows.push_back(bonus);
        InfoRowView cost =
            LevelRow("TID_RELAY_COST_PER_SHIPMENT", "TID_RELAY_COST_PER_SHIPMENT_DESCR", relayCost, level, next);
        cost.Resource = InfoRowView::Hydrogen;
        rows.push_back(cost);
    }
    auto *shipyard = ShipyardCapacity.Read<game::List<int> *>(data);
    if (At(shipyard, 0) > 0) {
        rows.push_back(LevelRow("TID_SHIPYARD_CAPACITY", "TID_SHIPYARD_CAPACITY_DESCR", shipyard, level, next));
    }
    auto *station = StationCreditsPerDay.Read<game::List<int> *>(data);
    if (At(station, 0) > 0) {
        bool boosted = player && game::Run<bool>(HasStarterPack2, player);
        float boost = boosted ? 1.0f + float(StarterPack2Boost.Read<int>(Globals())) / 100.0f : 1.0f;
        InfoRowView yield = Row("TID_STATION_UPG_SHIPMENT_YIELD", "TID_STATION_UPG_SHIPMENT_YIELD_DESCR", Kind::Count,
                                int(float(At(station, level)) * boost), int(float(At(station, next)) * boost));
        yield.Unit = "TID_INFO_VALUE_PER_DAY";
        yield.Resource = InfoRowView::Credits;
        yield.Boosted = boosted;
        rows.push_back(yield);
        InfoRowView value = Row("TID_PLANET_UPG_CURRENT_SHIPMENT_VALUE", "TID_PLANET_UPG_CURRENT_SHIPMENT_VALUE_DESCR",
                                Kind::Count, game::Run<int>(ShipmentValue, building));
        value.Resource = InfoRowView::Credits;
        rows.push_back(value);
        rows.push_back(Row("TID_NUM_SHIPMENTS_MAX", "TID_NUM_SHIPMENTS_MAX_DESCR", Kind::Count,
                           game::Run<int>(BuildingMaxShipments, building),
                           game::RunStatic<int>(MaxShipmentsForStationLevel, level + 1, data)));
    }
    if (!player) return;
    bool home = names::SolarSystemId.Read<int64_t>(system) == names::HomeSolarSystemId(player);
    if (data == game::Run<Object *>(GetRedStarScanner, Tables()) && home) {
        Object *regular = game::Run<Object *>(GetRegularRedStarGenData, Tables());
        Object *dark = game::Run<Object *>(GetDarkRedStarGenData, Tables());
        int most = game::Run<int>(MaxRedStarMissionLevel, game::Run<Object *>(RedStarManager, player));
        int levelsOfStars = game::Run<int>(NumLevels, regular);
        int then = most < levelsOfStars - 1 ? most + 1 : most;
        InfoRowView search = LevelRow("TID_REDSCANNER_HYDRO_SEARCH_COST", "TID_REDSCANNER_HYDRO_SEARCH_COST_DESCR",
                                      SearchHydrogen.Read<game::List<int> *>(regular), most, then);
        search.Resource = InfoRowView::Hydrogen;
        rows.push_back(search);
        rows.push_back(
            Row("TID_REDSCANNER_MAX_STAR_LEVEL", "TID_REDSCANNER_MAX_STAR_LEVEL_HINT", Kind::Count, most, then));
        rows.push_back(LevelRow("TID_REDSCANNER_MAX_BATTLESHIPS", "TID_REDSCANNER_MAX_BATTLESHIPS_HINT",
                                MaxBattleships.Read<game::List<int> *>(regular), most, then));
        rows.push_back(LevelRow("TID_REDSCANNER_OPTIMAL_INFLUENCE", "TID_REDSCANNER_OPTIMAL_INFLUENCE_DESCR",
                                OptimalInfluence.Read<game::List<int> *>(regular), most, then));
        rows.push_back(LevelRow("TID_REDSCANNER_MAX_INFLUENCE", "TID_REDSCANNER_MAX_INFLUENCE_DESCR",
                                MaxInfluence.Read<game::List<int> *>(regular), most, then));
        // Credits from Red Stars, shown once they come at the level now, or on the upgrade screen once they come at
        // the next: the viewer shows a row with no Now only there.
        auto *credits = CreditAsteroids.Read<game::List<int> *>(regular);
        if (At(credits, most) > 0 || At(credits, then) > 0) {
            InfoRowView row =
                LevelRow("TID_REDSCANNER_CREDITS_PER_DAY", "TID_REDSCANNER_CREDITS_PER_DAY_DESCR", credits, most, then);
            row.Unit = "TID_INFO_VALUE_PER_DAY";
            row.Resource = InfoRowView::Credits;
            row.UpgradeOnly = At(credits, most) == 0;
            rows.push_back(row);
            auto *darkCredits = CreditAsteroids.Read<game::List<int> *>(dark);
            if (At(darkCredits, most) > 0 || At(darkCredits, then) > 0) {
                InfoRowView darkRow = LevelRow("TID_REDSCANNER_CREDITS_PER_DAY_DARK",
                                               "TID_REDSCANNER_CREDITS_PER_DAY_DESCR", darkCredits, most, then);
                darkRow.Unit = "TID_INFO_VALUE_PER_DAY";
                darkRow.Resource = InfoRowView::Credits;
                darkRow.UpgradeOnly = At(darkCredits, most) == 0;
                rows.push_back(darkRow);
            }
            InfoRowView countdown =
                Row("TID_REDSCANNER_CREDITS_COUNTDOWN", "TID_REDSCANNER_CREDITS_COUNTDOWN_DESC", Kind::Countdown,
                    game::RunStatic<int>(SecondsUntil, NextCreditAsteroids.Read<int>(player)));
            countdown.UpgradeOnly = row.UpgradeOnly;
            rows.push_back(countdown);
            if (At(darkCredits, most) > 0) {
                rows.push_back(Row("TID_REDSCANNER_RICH_DRS_COUNTDOWN", "TID_REDSCANNER_RICH_DRS_COUNTDOWN_DESC",
                                   Kind::Countdown,
                                   game::RunStatic<int>(SecondsUntil, NextRichDarkRedStar.Read<int>(player))));
            }
        }
    }
    if (data == game::Run<Object *>(GetBlueStarScanner, Tables()) && home) {
        rows.push_back(Row("TID_BLUESCANNER_DAILY_PERIOD_COUNTDOWN", "TID_BLUESCANNER_DAILY_PERIOD_COUNTDOWN_DESCR",
                           Kind::Countdown,
                           game::Run<int>(SecondsToDailyRewards, game::Run<Object *>(BlueStarManager, player))));
    }
}

}  // namespace

std::optional<std::vector<InfoRowView>> ReadInfo(Object *system, Object *player, int object) {
    Object *item = system ? StaticObject(system, object) : nullptr;
    if (!item) return std::nullopt;
    std::vector<InfoRowView> rows;
    if (game::IsA(item, LogicPlanet) && !IsWhiteStar(system)) PlanetRows(item, player, rows);
    if (game::IsA(item, LogicSpaceBuilding)) BuildingRows(system, item, player, rows);
    return rows;
}

}  // namespace hslabs::views
