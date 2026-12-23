#include <hslabs/unstable/actions/ship_design.hpp>

#include "order_checks.hpp"

#include <algorithm>

namespace hslabs::unstable::actions {

namespace {

using game::Object;

const game::MethodName GetShipDesignLibrary{names::LogicHumanPlayer, "get_ShipDesignLibrary", 0};
const game::ClassName ShipDesignLibrary{"Logic", "Logic", "LogicPlayerShipDesignLibrary"};
const game::FieldName CustomShipDesigns{ShipDesignLibrary, "CustomShipDesigns"};
const game::ClassName ShipDesign{"Logic", "Logic", "LogicShipDesign"};
const game::FieldName DesignShipDataIdx{ShipDesign, "ShipDataIdx"};
const game::ClassName ReplaceModules{"Logic", "Logic", "LogicCommandReplaceShipModulesFromDesign"};
const game::MethodName NewReplaceModules{ReplaceModules, ".ctor", 2};
const game::MethodName IsValidCommandForShip{ReplaceModules, "IsValidCommandForShip", 1};

}  // namespace

std::vector<Object *> Designs(Object *player) {
    Object *library = player ? game::Run<Object *>(GetShipDesignLibrary, player) : nullptr;
    auto *designs = library ? CustomShipDesigns.Read<game::List<Object *> *>(library) : nullptr;
    if (!designs) return {};
    return std::vector<Object *>(designs->items->m_Items, designs->items->m_Items + designs->size);
}

std::vector<int> DesignsForShip(Object *player, Object *ship) {
    std::vector<int> offered;
    if (!player || !ship) return offered;
    int shipType = objects::DataIndex(objects::ShipData(ship));
    std::vector<Object *> designs = Designs(player);
    for (int i = 0; i < (int)designs.size(); i++) {
        if (DesignShipDataIdx.Read<int>(designs[i]) == shipType) offered.push_back(i);
    }
    return offered;
}

PlannedOrder PlanRefitFromDesign(Object *player, Object *system, Object *ship, int design) {
    using order_checks::Refuse;
    if (!player || !system || !ship) return Refuse("no such ship");
    if (objects::Owner(ship) != names::PlayerId(player)) return Refuse("not a ship of the player's");
    // ShipUpgradeDialog shows the replace loadout button only where the game allows a refit.
    if (!game::RunStatic<bool>(IsValidCommandForShip, ship))
        return Refuse("the game offers no refit for this ship here");
    std::vector<int> offered = DesignsForShip(player, ship);
    if (std::find(offered.begin(), offered.end(), design) == offered.end()) {
        return Refuse("design " + std::to_string(design) + " is not one of the player's designs for this ship type");
    }
    PlannedOrder plan;
    plan.Command = game::Handle(ReplaceModules.Get().CreateNewInstance());
    game::Run<void>(NewReplaceModules, plan.Command.Get(), ship, Designs(player)[design]);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanRefitFromDesign(Object *player, Object *system, Object *ship, Object *design) {
    std::vector<Object *> designs = player ? Designs(player) : std::vector<Object *>{};
    auto found = std::find(designs.begin(), designs.end(), design);
    if (found == designs.end()) return order_checks::Refuse("not one of the player's designs");
    return PlanRefitFromDesign(player, system, ship, (int)(found - designs.begin()));
}

}  // namespace hslabs::unstable::actions
