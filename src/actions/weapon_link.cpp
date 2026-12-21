#include <hslabs/unstable/actions/weapon_link.hpp>

#include "order_checks.hpp"

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using order_checks::Refuse;

const game::ClassName LogicModule{"Logic", "Logic", "LogicModule"};
const game::FieldName WeaponLink{LogicModule, "m_linkInfo"};
const game::ClassName LinkInfo{"Logic", "Logic", "LogicWeaponLinkInfo"};
const game::FieldName LinkedTarget{LinkInfo, "OutgoingLinkedWeaponTargetID"};
const game::ClassName UnityUtils{"Assembly-CSharp", "", "UnityUtils"};
const game::MethodName CanControlShip{UnityUtils, "CanShipBeControlledByPlayer", 2};
const game::ClassName SetLink{"Logic", "Logic", "LogicCommandSetWeaponLinkTarget"};
const game::MethodName NewSetLink{SetLink, ".ctor", 3};
const game::MethodName ValidateTarget{SetLink, "ValidateTarget", 4};

// The module's button reaches its link only for a ship the player controls and a module that links.
std::optional<PlannedOrder> NotLinkable(Object *player, Object *system, Object *ship, Object *module) {
    if (!player || !system) return Refuse("no star");
    if (!ship || !module) return Refuse("no such ship or module");
    if (!game::RunStatic<bool>(CanControlShip, ship, player)) return Refuse("the player does not control this ship");
    if (!WeaponLink.Read<Object *>(module)) return Refuse("the module does not link to another ship's weapon");
    return std::nullopt;
}

bool Linked(Object *module) { return LinkedTarget.Read<int>(WeaponLink.Read<Object *>(module)) != -1; }

PlannedOrder LinkOrder(Object *player, Object *system, Object *ship, Object *module, Object *target) {
    PlannedOrder plan;
    plan.Command = game::Handle(SetLink.Get().CreateNewInstance());
    game::Run<void>(NewSetLink, plan.Command.Get(), ship, module, target);
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace

PlannedOrder PlanLinkWeapon(Object *player, Object *system, Object *ship, Object *module, Object *target) {
    if (auto refused = NotLinkable(player, system, ship, module)) return std::move(*refused);
    if (Linked(module)) return Refuse("the module is linked already: pressing it unlinks");
    if (!target || !game::IsA(target, objects::LogicCapitalShip)) return Refuse("no ship to link to");
    game::String *error = game::NewString("");
    if (!game::RunStatic<bool>(ValidateTarget, target, module, ship, &error)) {
        std::string tid = error ? game::Text(error) : "";
        return tid.empty() ? Refuse("the game does not take that ship") : Refuse("", tid);
    }
    return LinkOrder(player, system, ship, module, target);
}

PlannedOrder PlanUnlinkWeapon(Object *player, Object *system, Object *ship, Object *module) {
    if (auto refused = NotLinkable(player, system, ship, module)) return std::move(*refused);
    if (!Linked(module)) return Refuse("the module is not linked");
    return LinkOrder(player, system, ship, module, nullptr);
}

}  // namespace hslabs::unstable::actions
