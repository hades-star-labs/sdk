#include <hslabs/unstable/actions/planet_orders.hpp>

#include "order_checks.hpp"

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using order_checks::Refuse;

const game::ClassName PlanetClass{"Logic", "Logic", "LogicPlanet"};
const game::FieldName TicksLeft{PlanetClass, "m_ticksLeftToColonizeOrUpgrade"};
const game::MethodName NextUpgradeCost{PlanetClass, "GetNextUpgradeCost", 0};
const game::MethodName CanUpgrade{PlanetClass, "CanUpgrade", 0};
const game::MethodName PlanetUpgradeLevel{PlanetClass, "get_UpgradeLevel", 0};
const game::ClassName LogicGlobals{"Logic", "Logic", "LogicGlobals"};
const game::MethodName PlanetUpgradeTime{LogicGlobals, "GetPlanetUpgradeTime", 1};
const game::FieldName StarOwner{names::LogicSolarSystem, "OwnerPlayerId"};
const game::ClassName CreditsCost{"Logic", "Logic", "LogicCreditsCostCommand"};
const game::FieldName CreditCost{CreditsCost, "m_creditCost"};
const game::ClassName ColonizePlanet{"Logic", "Logic", "LogicColonizePlanetCommand"};
const game::MethodName NewColonizePlanet{ColonizePlanet, ".ctor", 1};
const game::ClassName UpgradePlanet{"Logic", "Logic", "LogicUpgradePlanetCommand"};
const game::MethodName NewUpgradePlanet{UpgradePlanet, ".ctor", 2};
const game::ClassName SpeedUpPlanet{"Logic", "Logic", "LogicSpeedUpPlanetUpgradeCommand"};
const game::MethodName NewSpeedUpPlanet{SpeedUpPlanet, ".ctor", 1};
const game::MethodName SpeedUpCost{SpeedUpPlanet, "GetSpeedUpPlanetCost", 1};
const game::MethodName GetPremiumCurrency{names::LogicHumanPlayer, "get_PremiumCurrency", 0};

bool IsPlanet(Object *item) { return item && game::IsA(item, PlanetClass); }

// The game's check (HUD.CheckCommandValidity), then HUD.ConfirmBCSpend, which offers credits for sale instead of
// sending.
PlannedOrder CheckedWithCredits(PlannedOrder plan, Object *player, Object *system) {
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

}  // namespace

PlannedOrder PlanColonizePlanet(Object *player, Object *system, Object *planet) {
    if (!player || !system) return Refuse("no star");
    if (!IsPlanet(planet)) return Refuse("not a planet");
    // SelectionBarActionButtons offers colonise for a planet with no owner in the player's own Yellow Star, not
    // being colonised.
    if (!objects::IsYellowStar(system) || StarOwner.Read<int64_t>(system) != names::PlayerId(player) ||
        objects::Owner(planet) != 0 || TicksLeft.Read<int>(planet) != -1) {
        return Refuse("the planet cannot be colonised now");
    }
    PlannedOrder plan;
    plan.Command = game::Handle(ColonizePlanet.Get().CreateNewInstance());
    game::Run<void>(NewColonizePlanet, plan.Command.Get(), planet);
    plan.Credits = CreditCost.Read<int>(plan.Command.Get());
    return CheckedWithCredits(std::move(plan), player, system);
}

PlannedOrder PlanUpgradePlanet(Object *player, Object *system, Object *planet) {
    if (!player || !system) return Refuse("no star");
    if (!IsPlanet(planet)) return Refuse("not a planet");
    // SelectionBarActionButtons offers upgrade on the player's own planet with nothing under way, while it can go up.
    if (objects::Owner(planet) != names::PlayerId(player)) return Refuse("not a planet of the player's");
    if (TicksLeft.Read<int>(planet) > 0) return Refuse("the planet is being colonised or upgraded");
    if (!game::Run<bool>(CanUpgrade, planet)) return Refuse("", "TID_CMD_CANT_UPGRADE_PLANET");
    PlannedOrder plan;
    plan.Credits = game::Run<int>(NextUpgradeCost, planet);
    // The time the info screen's upgrade button shows (ClientObjectInfoDialog.ShowPlanetInfo).
    plan.Seconds =
        game::Run<int>(PlanetUpgradeTime, objects::Globals(), game::Run<int>(PlanetUpgradeLevel, planet) + 1);
    plan.Command = game::Handle(UpgradePlanet.Get().CreateNewInstance());
    game::Run<void>(NewUpgradePlanet, plan.Command.Get(), planet, plan.Credits);
    return CheckedWithCredits(std::move(plan), player, system);
}

PlannedOrder PlanFinishPlanetUpgradeNow(Object *player, Object *system, Object *planet) {
    if (!player || !system) return Refuse("no star");
    if (!IsPlanet(planet)) return Refuse("not a planet");
    // SelectionBarActionButtons offers finish now on the player's own planet with time left.
    if (objects::Owner(planet) != names::PlayerId(player)) return Refuse("not a planet of the player's");
    if (TicksLeft.Read<int>(planet) <= 0) return Refuse("nothing under way on the planet");
    PlannedOrder plan;
    plan.Crystals = game::RunStatic<int>(SpeedUpCost, planet);
    // HUD.CheckForPremiumCurrencySpend: the UI offers crystals for sale instead of sending.
    if (game::Run<int>(GetPremiumCurrency, player) < plan.Crystals) {
        PlannedOrder refused = Refuse("not enough crystals");
        refused.Crystals = plan.Crystals;
        return refused;
    }
    plan.Command = game::Handle(SpeedUpPlanet.Get().CreateNewInstance());
    game::Run<void>(NewSpeedUpPlanet, plan.Command.Get(), planet);
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace hslabs::unstable::actions
