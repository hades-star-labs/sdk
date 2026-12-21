#include <hslabs/unstable/actions/building_orders.hpp>

#include "order_checks.hpp"

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using order_checks::Refuse;

const game::MethodName UpgradeCost{objects::LogicSpaceBuilding, "GetUpgradeCost", 0};
const game::MethodName RemainingSeconds{objects::LogicSpaceBuilding, "GetRemainingConstructionOrUpgradeTimeInSeconds",
                                        0};
const game::ClassName UpgradeBuilding{"Logic", "Logic", "LogicUpgradeBuildingCommand"};
const game::MethodName NewUpgradeBuilding{UpgradeBuilding, ".ctor", 3};
const game::ClassName SpeedUpConstruction{"Logic", "Logic", "LogicSpeedUpConstructionCommand"};
const game::MethodName NewSpeedUpConstruction{SpeedUpConstruction, ".ctor", 2};
const game::ClassName CancelConstruction{"Logic", "Logic", "LogicCancelBuildingConstructionCommand"};
const game::MethodName NewCancelConstruction{CancelConstruction, ".ctor", 1};
const game::ClassName GlobalsClass{"Logic", "Logic", "LogicGlobals"};
const game::MethodName CrystalsForTime{GlobalsClass, "GetNumPremiumCurrencyForTime", 1};
const game::MethodName RedStarManager{names::LogicHumanPlayer, "get_RedStarManager", 0};
const game::ClassName StarManager{"Logic", "Logic", "LogicStarManager"};
const game::FieldName MaxStarLevel{StarManager, "MaxStarLevel"};
const game::MethodName GetPremiumCurrency{names::LogicHumanPlayer, "get_PremiumCurrency", 0};

bool IsBuilding(Object *item) { return item && game::IsA(item, objects::LogicSpaceBuilding); }

}  // namespace

PlannedOrder PlanUpgradeBuilding(Object *player, Object *system, Object *building) {
    if (!player || !system) return Refuse("no star");
    if (!IsBuilding(building)) return Refuse("not a building");
    PlannedOrder plan;
    plan.Credits = game::Run<int>(UpgradeCost, building);
    int redStarLevel = MaxStarLevel.Read<int>(game::Run<Object *>(RedStarManager, player));
    plan.Command = game::Handle(UpgradeBuilding.Get().CreateNewInstance());
    game::Run<void>(NewUpgradeBuilding, plan.Command.Get(), building, plan.Credits, redStarLevel);
    // SpendCRButton.OnButtonClicked: the game's check (HUD.CheckCommandValidity), then HUD.ConfirmBCSpend, which
    // offers credits for sale instead of sending.
    int credits = plan.Credits;
    PlannedOrder checked = order_checks::Checked(std::move(plan), player, system);
    if (checked && objects::StoredCredits(player) < credits) {
        PlannedOrder refused = Refuse("not enough credits");
        refused.Credits = credits;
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

}  // namespace hslabs::unstable::actions
