#include <hslabs/unstable/actions/ship_repair.hpp>

#include "order_checks.hpp"

namespace hslabs::unstable::actions {

namespace {

using game::Object;

const game::ClassName RepairNow{"Logic", "Logic", "LogicCommandRepairShipNow"};
const game::MethodName NewRepairNow{RepairNow, ".ctor", 1};
const game::MethodName RepairCost{RepairNow, "GetCost", 1};
const game::MethodName GetPremiumCurrency{names::LogicHumanPlayer, "get_PremiumCurrency", 0};

}  // namespace

PlannedOrder PlanRepairShipNow(Object *player, Object *system, Object *ship) {
    using order_checks::Refuse;
    if (!player || !system) return Refuse("no star");
    if (!ship) return Refuse("no such ship");
    PlannedOrder plan;
    plan.Crystals = game::RunStatic<int>(RepairCost, ship);
    // HUD.CheckForPremiumCurrencySpend: the UI offers crystals for sale instead of sending.
    if (game::Run<int>(GetPremiumCurrency, player) < plan.Crystals) {
        PlannedOrder refused = Refuse("not enough crystals");
        refused.Crystals = plan.Crystals;
        return refused;
    }
    plan.Command = game::Handle(RepairNow.Get().CreateNewInstance());
    game::Run<void>(NewRepairNow, plan.Command.Get(), ship);
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace hslabs::unstable::actions
