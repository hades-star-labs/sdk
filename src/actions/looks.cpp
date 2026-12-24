#include <hslabs/unstable/actions/looks.hpp>

#include "order_checks.hpp"

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using order_checks::Refuse;

const game::ClassName PlanetClass{"Logic", "Logic", "LogicPlanet"};
const game::MethodName PlanetData{PlanetClass, "getPlanetData", 0};
const game::FieldName PlanetLook{PlanetClass, "AppearanceVariation"};
const game::ClassName PlanetDataClass{"Logic", "Logic", "LogicPlanetData"};
const game::FieldName PlanetLooks{PlanetDataClass, "AppearanceModels"};
const game::ClassName StarDataClass{"Logic", "Logic", "LogicStarData"};
const game::FieldName StarLooks{StarDataClass, "AppearanceModels"};
const game::ClassName DataTablesClass{"Logic", "Logic", "LogicDataTables"};
const game::MethodName YellowStarData{DataTablesClass, "GetYellowStar", 0};
const game::FieldName SystemStar{names::LogicSolarSystem, "m_star"};
const game::FieldName PlatinumStarIndex{names::LogicSolarSystem, "PlatinumStarIndex"};
const game::ClassName StarClass{"Logic", "Logic", "LogicStar"};
const game::FieldName StarLook{StarClass, "Appearance"};
const game::MethodName GetPremiumCurrency{names::LogicHumanPlayer, "get_PremiumCurrency", 0};
const game::ClassName CustomizePlanet{"Logic", "Logic", "LogicCommandCustomizePlanet"};
const game::MethodName NewCustomizePlanet{CustomizePlanet, ".ctor", 3};
const game::MethodName PlanetLookCost{CustomizePlanet, "GetPlanetChangeCustomizationCost", 3};
const game::ClassName CustomizeStar{"Logic", "Logic", "LogicCommandCustomizeStar"};
const game::MethodName NewCustomizeStar{CustomizeStar, ".ctor", 3};
const game::MethodName StarLookCost{CustomizeStar, "GetStarChangeCustomizationCost", 2};

int LooksOf(Object *data, const game::FieldName &looks) {
    auto *list = data ? looks.Read<game::Array<game::String *> *>(data) : nullptr;
    return list ? int(list->capacity) : 0;
}

// HUD.CheckForPremiumCurrencySpend: the UI offers crystals for sale instead of sending.
PlannedOrder Afford(PlannedOrder checked, Object *player, int crystals) {
    if (checked && game::Run<int>(GetPremiumCurrency, player) < crystals) {
        PlannedOrder refused = Refuse("not enough crystals");
        refused.Crystals = crystals;
        return refused;
    }
    return checked;
}

}  // namespace

PlannedOrder PlanCustomizePlanet(Object *player, Object *system, Object *planet, int appearance) {
    if (!player || !system) return Refuse("no star");
    if (!planet || !game::IsA(planet, PlanetClass)) return Refuse("not a planet");
    Object *data = game::Run<Object *>(PlanetData, planet);
    // CustomizeUI.ApplyAppearanceIndex shows the apply button for a look of the type's other than the planet's own.
    if (appearance < 0 || appearance >= LooksOf(data, PlanetLooks)) return Refuse("no such look for the planet");
    if (appearance == PlanetLook.Read<uint8_t>(planet)) return Refuse("the planet has that look");
    PlannedOrder plan;
    plan.Crystals = game::RunStatic<int>(PlanetLookCost, data, appearance, player);
    plan.Command = game::Handle(CustomizePlanet.Get().CreateNewInstance());
    game::Run<void>(NewCustomizePlanet, plan.Command.Get(), planet, appearance, player);
    int crystals = plan.Crystals;
    return Afford(order_checks::Checked(std::move(plan), player, system), player, crystals);
}

PlannedOrder PlanCustomizeStar(Object *player, Object *system, int appearance) {
    if (!player || !system) return Refuse("no star");
    Object *star = SystemStar.Read<Object *>(system);
    if (!star) return Refuse("no star");
    // A negative index is a Platinum look, set by a subscription's message, not an order.
    if (appearance < 0) return Refuse("a Platinum look is no order");
    if (appearance >= LooksOf(game::Run<Object *>(YellowStarData, objects::Tables()), StarLooks)) {
        return Refuse("no such look for the star");
    }
    // ApplyAppearanceIndex: the apply button shows for another look, or for its own while a Platinum look shows; its
    // own look again (revertToPreviousStar) costs nothing.
    bool own = appearance == StarLook.Read<int>(star);
    if (own && PlatinumStarIndex.Read<int>(system) == -1) return Refuse("the star has that look");
    PlannedOrder plan;
    plan.Crystals = own ? 0 : game::RunStatic<int>(StarLookCost, appearance, player);
    plan.Command = game::Handle(CustomizeStar.Get().CreateNewInstance());
    game::Run<void>(NewCustomizeStar, plan.Command.Get(), appearance, player, own);
    int crystals = plan.Crystals;
    return Afford(order_checks::Checked(std::move(plan), player, system), player, crystals);
}

}  // namespace hslabs::unstable::actions
