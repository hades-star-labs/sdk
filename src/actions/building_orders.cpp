#include <hslabs/unstable/actions/building_orders.hpp>

#include "order_checks.hpp"

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using order_checks::Refuse;

const game::MethodName UpgradeCost{objects::LogicSpaceBuilding, "GetUpgradeCost", 0};
const game::MethodName UpgradeTime{objects::LogicSpaceBuilding, "GetUpgradeTime", 0};
const game::MethodName RemainingSeconds{objects::LogicSpaceBuilding, "GetRemainingConstructionOrUpgradeTimeInSeconds",
                                        0};
const game::ClassName UpgradeBuilding{"Logic", "Logic", "LogicUpgradeBuildingCommand"};
const game::MethodName NewUpgradeBuilding{UpgradeBuilding, ".ctor", 3};
const game::ClassName SpeedUpConstruction{"Logic", "Logic", "LogicSpeedUpConstructionCommand"};
const game::MethodName NewSpeedUpConstruction{SpeedUpConstruction, ".ctor", 2};
const game::ClassName CancelConstruction{"Logic", "Logic", "LogicCancelBuildingConstructionCommand"};
const game::MethodName NewCancelConstruction{CancelConstruction, ".ctor", 1};
const game::ClassName ActivateStarHarvester{"Logic", "Logic", "LogicCommandActivateStarHarvester"};
const game::MethodName NewActivateStarHarvester{ActivateStarHarvester, ".ctor", 0};

const game::ClassName GlobalsClass{"Logic", "Logic", "LogicGlobals"};
const game::MethodName CrystalsForTime{GlobalsClass, "GetNumPremiumCurrencyForTime", 1};
const game::MethodName RedStarManager{names::LogicHumanPlayer, "get_RedStarManager", 0};
const game::ClassName StarManager{"Logic", "Logic", "LogicStarManager"};
const game::FieldName MaxStarLevel{StarManager, "MaxStarLevel"};
const game::MethodName GetPremiumCurrency{names::LogicHumanPlayer, "get_PremiumCurrency", 0};

const game::ClassName BuyBuilding{"Logic", "Logic", "LogicBuySpaceBuildingCommand"};
const game::MethodName NewBuyBuilding{BuyBuilding, ".ctor", 4};
const game::FieldName BuySecondX{BuyBuilding, "m_secondX"};
const game::FieldName BuySecondY{BuyBuilding, "m_secondY"};
const game::MethodName BuildingCost{BuyBuilding, "GetBuildingCost", 3};
const game::MethodName MaxPlanetLevel{BuyBuilding, "GetMaxPlanetLevel", 2};
const game::MethodName ValidLocation{BuyBuilding, "IsValidBuildingLocation", 7};
const game::ClassName DataTablesClass{"Logic", "Logic", "LogicDataTables"};
const game::MethodName BuildingByName{DataTablesClass, "GetSpaceBuildingByName", 1};
const game::MethodName BlueStarScanner{DataTablesClass, "GetBlueStarScanner", 0};
const game::MethodName StarHarvesterData{DataTablesClass, "GetStarHarvester", 0};
const game::MethodName OwnerPlayerBuilding{names::LogicSolarSystem, "GetOwnerPlayerBuilding", 2};
const game::MethodName IsUnderUpgrade{objects::LogicSpaceBuilding, "IsUnderUpgrade", 0};
const game::FieldName CooldownTimer{objects::LogicSpaceBuilding, "m_cooldownTimer"};
const game::ClassName BuildingData{"Logic", "Logic", "LogicSpaceBuildingData"};
const game::FieldName BuyInPairs{BuildingData, "BuyInPairs"};
const game::FieldName AllowOnYellowStar{BuildingData, "AllowBuildOnYS"};
const game::FieldName AllowOnCorpStar{BuildingData, "AllowBuildOnCorpStar"};
const game::FieldName RequiredPlanetLevel{BuildingData, "RequiredPlanetLevel"};
const game::MethodName CanBuildForPlayer{names::LogicSolarSystem, "CanBuildBuildingForPlayer", 4};
const game::MethodName IsCorpStar{names::LogicSolarSystem, "IsCorpStar", 0};
const game::FieldName StarOwner{names::LogicSolarSystem, "OwnerPlayerId"};
const game::FieldName QuantumStar{names::LogicSolarSystem, "QuantumStar"};
const game::FieldName BlueStarAnomaly{names::LogicSolarSystem, "BSAnomaly"};
const game::ClassName QuantumStarData{"Logic", "Logic", "LogicQuantumStarInstanceData"};
const game::FieldName QuantumStarAlliance{QuantumStarData, "AllianceID"};
const game::FieldName PlayerAlliance{names::LogicHumanPlayer, "AllianceId"};
const game::ClassName EconomyClass{"Logic", "Logic", "LogicEconomyManager"};
const game::FieldName MaxCreditStorage{EconomyClass, "MaxBCStorage"};
const game::FieldName MinDistanceBetweenBuildings{GlobalsClass, "MinDistanceBetweenBuildings"};

const game::ClassName MoveBuilding{"Logic", "Logic", "LogicCommandMoveBuilding"};
const game::MethodName NewMoveBuilding{MoveBuilding, ".ctor", 2};
const game::MethodName ValidMoveLocation{MoveBuilding, "IsValidBuildingMoveLocation", 5};
const game::ClassName HydrogenCostCommand{"Logic", "Logic", "LogicHydrogenFPCostCommand"};
const game::FieldName HydrogenCostFP3{HydrogenCostCommand, "m_hydrogenCostFP3"};
const game::FieldName MoveCostPerSector{BuildingData, "MoveHydrogenCostPerSector"};
const game::FieldName LaneOpening{objects::LogicWarpLaneComponent, "m_activationTicksRemaining"};

bool IsBuilding(Object *item) { return item && game::IsA(item, objects::LogicSpaceBuilding); }

// ProductionCategoryContainer.AddSpaceBuildings: the build list offers a type in the player's own Yellow Star, or in
// their corporation's Quantum Star, where the type allows it.
bool Offered(Object *player, Object *system, Object *data) {
    if (objects::IsYellowStar(system)) {
        return StarOwner.Read<int64_t>(system) == names::PlayerId(player) && AllowOnYellowStar.Read<bool>(data);
    }
    Object *quantum = QuantumStar.Read<Object *>(system);
    return game::Run<bool>(IsCorpStar, system) && quantum &&
           QuantumStarAlliance.Read<int64_t>(quantum) == PlayerAlliance.Read<int64_t>(player) &&
           AllowOnCorpStar.Read<bool>(data);
}

// The game's check of one place for the building (LogicBuySpaceBuildingCommand.IsValidBuildingLocation).
std::optional<std::string> PlaceRefused(Object *player, Object *system, Object *data, objects::Vector2 at) {
    game::String *error = game::NewString("");
    if (game::RunStatic<bool>(ValidLocation, data, system, at.x, at.y, system, names::PlayerId(player), &error)) {
        return std::nullopt;
    }
    std::string tid = error ? game::Text(error) : "";
    return tid.empty() ? std::string("TID_CMD_FAILED_GENERIC") : tid;
}

}  // namespace

std::optional<std::string> BuildingPlaceRefused(Object *player, Object *system, const std::string &type,
                                                objects::Vector2 at) {
    if (!player || !system) return std::string("TID_CMD_FAILED_GENERIC");
    Object *data = game::Run<Object *>(BuildingByName, objects::Tables(), game::NewString(type));
    if (!data) return std::string("TID_CMD_FAILED_GENERIC");
    return PlaceRefused(player, system, data, at);
}

PlannedOrder PlanMoveBuilding(Object *player, Object *system, Object *building, objects::Vector2 to) {
    if (!player || !system) return Refuse("no star");
    int64_t playerId = names::PlayerId(player);
    if (!IsBuilding(building) || objects::Owner(building) != playerId) return Refuse("not a building of the player's");
    // SelectionBarActionButtons offers the move button for a building not being built or upgraded, of a type that
    // moves; HUDButtonManager.OnMoveBuilding refuses a warp lane hub whose lane is opening.
    Object *data = objects::Data(building);
    if (objects::IsUnderConstruction(building)) return Refuse("the building is being built or upgraded");
    if (MoveCostPerSector.Read<int>(data) <= 0) return Refuse("a building of this type does not move");
    if (Object *lane = objects::Component(building, objects::LogicWarpLaneComponent);
        lane && LaneOpening.Read<int>(lane) > 0) {
        return Refuse("", "TID_CANNOT_MOVE_ACTIVE_WARP_HUB");
    }
    // HUD.ApplyBuildingPlacement: the place tapped, then the order and HUD.ConfirmFuelSpend, which offers hydrogen
    // for sale instead of sending.
    game::String *error = game::NewString("");
    if (!game::RunStatic<bool>(ValidMoveLocation, building, to.x, to.y, playerId, &error)) {
        std::string tid = error ? game::Text(error) : "";
        return Refuse("", tid.empty() ? "TID_CMD_FAILED_GENERIC" : tid);
    }
    PlannedOrder plan;
    plan.Command = game::Handle(MoveBuilding.Get().CreateNewInstance());
    game::Run<void>(NewMoveBuilding, plan.Command.Get(), building, to);
    plan.HydrogenFP3 = HydrogenCostFP3.Read<int>(plan.Command.Get());
    if (objects::StoredHydrogenFP3(player) < plan.HydrogenFP3) {
        PlannedOrder refused = Refuse("not enough hydrogen");
        refused.HydrogenFP3 = plan.HydrogenFP3;
        return refused;
    }
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanBuyBuilding(Object *player, Object *system, const std::string &type, objects::Vector2 at,
                             std::optional<objects::Vector2> second) {
    if (!player || !system) return Refuse("no star");
    Object *data = game::Run<Object *>(BuildingByName, objects::Tables(), game::NewString(type));
    if (!data) return Refuse("no building type " + type);
    if (!Offered(player, system, data)) return Refuse("the build list does not offer " + type + " in this star");
    int64_t playerId = names::PlayerId(player);
    // The build list's lock: the planet level, then the game's own limits.
    int required = RequiredPlanetLevel.Read<int>(data);
    if (game::RunStatic<int>(MaxPlanetLevel, playerId, system) + 1 < required) {
        PlannedOrder locked = Refuse("", "TID_PRODUCTION_BUILDING_LOCKED");
        locked.Refusal += " [" + std::to_string(required) + "]";
        return locked;
    }
    game::String *error = game::NewString(""), *param = game::NewString("");
    if (!game::Run<bool>(CanBuildForPlayer, system, data, playerId, &error, &param)) {
        std::string tid = error ? game::Text(error) : "";
        PlannedOrder locked = Refuse("", tid.empty() ? "TID_CMD_FAILED_GENERIC" : tid);
        std::string text = param ? game::Text(param) : "";
        if (!text.empty()) locked.Refusal += " [" + text + "]";
        return locked;
    }
    // ProductionListItem.OnBuildingClicked: the cost against the credits the player can hold, a Blue Star scanner's
    // anomaly, then HUD.ConfirmBCSpend, which offers credits for sale instead of going on to the placement.
    int cost = game::RunStatic<int>(BuildingCost, data, system, playerId);
    if (cost > MaxCreditStorage.Read<int>(objects::Economy(player))) return Refuse("", "TID_CMD_FAILED_RESOURCE_LIMIT");
    if (data == game::Run<Object *>(BlueStarScanner, objects::Tables()) && !BlueStarAnomaly.Read<Object *>(system)) {
        return Refuse("", "TID_BUILD_FAILED_MUST_EXPAND");
    }
    if (objects::StoredCredits(player) < cost) {
        PlannedOrder refused = Refuse("not enough credits");
        refused.Credits = cost;
        return refused;
    }
    // HUD.ApplyBuildingPlacement: the place, and for a pair the second place, as each pick of a place is checked.
    if (auto refused = PlaceRefused(player, system, data, at)) return Refuse("", *refused);
    bool pair = BuyInPairs.Read<bool>(data);
    if (pair) {
        if (!second) return Refuse("a building bought in pairs needs its second place");
        int least = MinDistanceBetweenBuildings.Read<int>(objects::Globals());
        int64_t dx = second->x - at.x, dy = second->y - at.y;
        if (dx * dx + dy * dy < int64_t(least) * least) {
            return Refuse("", "TID_HUD_PLACE_LOCATION_INVALID_SECOND_OBJECT_MUST_BE_FURTHER_FROM_FIRST");
        }
        if (auto refused = PlaceRefused(player, system, data, *second)) return Refuse("", *refused);
    }
    PlannedOrder plan;
    plan.Credits = cost;
    plan.Command = game::Handle(BuyBuilding.Get().CreateNewInstance());
    game::Run<void>(NewBuyBuilding, plan.Command.Get(), at.x, at.y, data, system);
    if (pair) {
        BuySecondX.Write<int>(plan.Command.Get(), second->x);
        BuySecondY.Write<int>(plan.Command.Get(), second->y);
    }
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanUpgradeBuilding(Object *player, Object *system, Object *building) {
    if (!player || !system) return Refuse("no star");
    if (!IsBuilding(building)) return Refuse("not a building");
    PlannedOrder plan;
    plan.Credits = game::Run<int>(UpgradeCost, building);
    // The time the info screen's upgrade button shows (ClientObjectInfoDialog.ShowSpaceBuildingInfo).
    plan.Seconds = game::Run<int>(UpgradeTime, building);
    int redStarLevel = MaxStarLevel.Read<int>(game::Run<Object *>(RedStarManager, player));
    plan.Command = game::Handle(UpgradeBuilding.Get().CreateNewInstance());
    game::Run<void>(NewUpgradeBuilding, plan.Command.Get(), building, plan.Credits, redStarLevel);
    // SpendCRButton.OnButtonClicked: the game's check (HUD.CheckCommandValidity), then HUD.ConfirmBCSpend, which
    // offers credits for sale instead of sending.
    int credits = plan.Credits;
    int seconds = plan.Seconds;
    PlannedOrder checked = order_checks::Checked(std::move(plan), player, system);
    if (checked && objects::StoredCredits(player) < credits) {
        PlannedOrder refused = Refuse("not enough credits");
        refused.Credits = credits;
        refused.Seconds = seconds;
        return refused;
    }
    return checked;
}

PlannedOrder PlanFinishConstructionNow(Object *player, Object *system, Object *building) {
    if (!player || !system) return Refuse("no star");
    if (!IsBuilding(building)) return Refuse("not a building");
    int seconds = game::Run<int>(RemainingSeconds, building);
    if (seconds <= 0) return Refuse("nothing being built or upgraded there");
    PlannedOrder plan;
    plan.Crystals = game::Run<int>(CrystalsForTime, objects::Globals(), seconds);
    // HUD.CheckForPremiumCurrencySpend: the UI offers crystals for sale instead of sending.
    if (game::Run<int>(GetPremiumCurrency, player) < plan.Crystals) {
        PlannedOrder refused = Refuse("not enough crystals");
        refused.Crystals = plan.Crystals;
        return refused;
    }
    plan.Command = game::Handle(SpeedUpConstruction.Get().CreateNewInstance());
    game::Run<void>(NewSpeedUpConstruction, plan.Command.Get(), building, plan.Crystals);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanCancelConstruction(Object *player, Object *system, Object *building) {
    if (!player || !system) return Refuse("no star");
    if (!IsBuilding(building)) return Refuse("not a building");
    PlannedOrder plan;
    plan.Command = game::Handle(CancelConstruction.Get().CreateNewInstance());
    game::Run<void>(NewCancelConstruction, plan.Command.Get(), building);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanActivateStarHarvester(Object *player, Object *system) {
    if (!player || !system) return Refuse("no star");
    Object *harvester = game::Run<Object *>(OwnerPlayerBuilding, system,
                                            game::Run<Object *>(StarHarvesterData, objects::Tables()), false);
    if (!harvester) return Refuse("no Star Harvester of the player's in this star");
    // SelectionBarActionButtons: the button shows once the harvester is built, or while it is upgraded, and stays
    // disabled while it cools down.
    if (objects::IsUnderConstruction(harvester) && !game::Run<bool>(IsUnderUpgrade, harvester)) {
        return Refuse("the Star Harvester is being built");
    }
    if (CooldownTimer.Read<Object *>(harvester)) return Refuse("the Star Harvester is cooling down");
    PlannedOrder plan;
    plan.Command = game::Handle(ActivateStarHarvester.Get().CreateNewInstance());
    game::Run<void>(NewActivateStarHarvester, plan.Command.Get());
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace hslabs::unstable::actions
