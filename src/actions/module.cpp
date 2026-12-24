#include <hslabs/unstable/actions/module.hpp>

#include <hslabs/unstable/client/client.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/client/outcomes.hpp>

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using namespace objects;

const game::ClassName LogicModule{"Logic", "Logic", "LogicModule"};
const game::ClassName LogicModuleData{"Logic", "Logic", "LogicModuleData"};
const game::FieldName ModuleShip{LogicModule, "m_fleetOwner"};
const game::FieldName WeaponLink{LogicModule, "m_linkInfo"};
const game::MethodName CanBeActivated{LogicModule, "CanBeActivated", 4};
const game::MethodName NeedsTarget{LogicModule, "NeedsTarget", 0};
const game::MethodName GetQuantumData{LogicModule, "GetQuantumData", 0};
const game::FieldName IsTeleport{LogicModuleData, "IsTeleport"};
const game::FieldName PullShips{LogicModuleData, "PullShips"};
const game::FieldName TeleportShipments{LogicModuleData, "TeleportShipments"};
const game::FieldName ArtifactBoostPct{LogicModuleData, "ArtifactBoostPct"};
const game::MethodName IsRemoteRepair{LogicModuleData, "IsRemoteRepair", 0};
const game::FieldName Projectile{LogicModuleData, "Projectile"};
const game::FieldName IsProjectileWeapon{LogicModuleData, "IsProjectileWeapon"};
const game::FieldName SpawnedShip{LogicModuleData, "m_SpawnedShip"};
const game::ClassName ProjectileData{"Logic", "Logic", "LogicProjectileData"};
const game::MethodName IsProximityBomb{ProjectileData, "IsProximityBomb", 0};
const game::ClassName QuantumUpgradeData{"Logic", "Logic", "LogicQuantumModuleUpgradeData"};
const game::FieldName ShipmentCloneVal{QuantumUpgradeData, "ShipmentCloneVal"};
const game::FieldName ShipmentCloneCooldown{names::LogicSolarSystem, "ShipmentCloneGlobalCooldownTicks"};
const game::MethodName IsCloneSource{names::LogicSolarSystem, "IsValidShipmentCloneSource", 1};
const game::MethodName IsCloneTarget{names::LogicSolarSystem, "IsValidShipmentCloneTarget", 1};
const game::FieldName PendingJump{LogicCapitalShip, "PendingJump"};
const game::MethodName IsTransportFleet{LogicCapitalShip, "IsTransportFleet", 0};
const game::MethodName IsCorporationFlagship{LogicCapitalShip, "IsCorporationFlagship", 0};
const game::ClassName UnityUtils{"Assembly-CSharp", "", "UnityUtils"};
const game::MethodName CanControlShip{UnityUtils, "CanShipBeControlledByPlayer", 2};
const game::ClassName ActivateCommand{"Logic", "Logic", "LogicCommandActivateModule"};
const game::MethodName NewActivate{ActivateCommand, ".ctor", 3};
const game::ClassName ActivateFlagshipCommand{"Logic", "Logic", "LogicCommandActivateFlagshipModule"};
const game::MethodName NewActivateFlagship{ActivateFlagshipCommand, ".ctor", 3};
const game::MethodName ActivationFuelCost{ActivateCommand, "GetActivationFuelCost", 3};
const game::MethodName PairModuleLevels{ActivateCommand, "GetShipmentDronePairModuleLevels", 3};
const game::FieldName ShipmentComputerLevel{ActivateCommand, "m_shipmentComputerLevel"};
const game::FieldName TradeBurstLevel{ActivateCommand, "m_tradeBurstLevel"};
const game::FieldName ErrorTID{names::LogicCommand, "ErrorTID"};
const game::FieldName ErrorParam{names::LogicCommand, "ErrorStringParam1"};
constexpr int ShipmentDrone = 22;  // the module's data index the UI asks the pair levels for

// What the UI lets the player pick as the module's target.
using Target = ModuleTarget;

// LogicModule.GetQuantumData's value, a struct returned in two registers.
struct QuantumStatus {
    Object *Data;
    int Level;
};

std::string TextOf(game::String *text) { return text ? game::Text(text) : ""; }

PlannedActivation Refuse(std::string why, std::optional<std::string> tid = std::nullopt, std::string param = "") {
    PlannedActivation refused;
    refused.Refusal = tid ? outcomes::Text(*tid) : std::move(why);
    if (tid && !param.empty()) refused.Refusal += " [" + param + "]";
    refused.ReasonId = std::move(tid);
    return refused;
}

// The target the UI's button asks for, in the order of its branches.
Target ChooseTarget(Object *ship, Object *module) {
    Object *data = ModuleData(module);
    if (IsTeleport.Read<bool>(data)) return Target::StaticObject;
    if (PullShips.Read<bool>(data)) return Target::Ship;
    auto *teleport = TeleportShipments.Read<game::List<int> *>(data);
    if (teleport && teleport->size > 0 && teleport->items->m_Items[0] > 0) return Target::StaticObject;
    if (ArtifactBoostPct.Read<Object *>(data)) return Target::StaticObjectOrShip;
    if (game::Run<bool>(IsRemoteRepair, data) && game::Run<bool>(IsTransportFleet, ship)) return Target::Ship;
    Object *projectile = Projectile.Read<Object *>(data);
    if (projectile && !game::Run<bool>(IsProximityBomb, projectile)) return Target::StaticObject;
    if (SpawnedShip.Read<int>(data) != -1) {
        return game::Run<bool>(NeedsTarget, module) ? Target::StaticObject : Target::None;
    }
    return Target::None;
}

std::optional<std::string> CheckTarget(Target wanted, Object *target) {
    bool ship = target && game::IsA(target, LogicCapitalShip);
    bool object = target && game::IsA(target, LogicStaticObject);
    switch (wanted) {
        case Target::None:
            if (target) return "the module takes no target";
            return std::nullopt;
        case Target::StaticObject:
            if (!object) return "the module's target is an object of the star, not a ship";
            return std::nullopt;
        case Target::Ship:
            if (!ship) return "the module's target is a ship";
            return std::nullopt;
        case Target::StaticObjectOrShip:
            if (!ship && !object) return "the module needs a target";
            return std::nullopt;
    }
    return std::nullopt;
}

}  // namespace

namespace {

// The checks of the module's button before a target is picked, as PlanActivateModule makes them. `burst` and
// `computer`: the trade burst and shipment computer levels a Shipment Drone's order carries.
std::optional<PlannedActivation> CheckBeforeTarget(Object *player, Object *ship, Object *module, int &burst,
                                                   int &computer) {
    if (!module || ModuleShip.Read<Object *>(module) != ship) return Refuse("the module is not on this ship");
    if (!game::RunStatic<bool>(CanControlShip, ship, player)) return Refuse("the player does not control this ship");
    if (WeaponLink.Read<Object *>(module)) {
        return Refuse("a weapon link is another order: PlanLinkWeapon or PlanUnlinkWeapon");
    }
    if (PendingJump.Read<bool>(ship)) return Refuse("the ship is about to jump");

    Object *data = ModuleData(module);
    burst = -1;
    computer = -1;
    if (DataIndex(data) == ShipmentDrone) game::RunStatic<void>(PairModuleLevels, player, &computer, &burst);
    // Empty, as the UI passes them: the game writes some reasons only into a string that is not null.
    game::String *error = game::NewString(""), *param = game::NewString("");
    if (!game::Run<bool>(CanBeActivated, module, &error, &param, burst, computer)) {
        if (!error || !error->length) return Refuse("the game does not let the module be activated now");
        return Refuse("", TextOf(error), TextOf(param));
    }

    return std::nullopt;
}

}  // namespace

ModuleReadiness CheckModule(Object *player, Object *ship, Object *module) {
    int burst = -1, computer = -1;
    std::optional<PlannedActivation> refused = CheckBeforeTarget(player, ship, module, burst, computer);
    ModuleReadiness readiness;
    readiness.Ready = !refused;
    if (refused) {
        readiness.Refusal = std::move(refused->Refusal);
        readiness.ReasonId = std::move(refused->ReasonId);
    } else {
        readiness.Target = ChooseTarget(ship, module);
    }
    return readiness;
}

PlannedActivation PlanActivateModule(Object *player, Object *ship, Object *module, Object *target) {
    int burst = -1, computer = -1;
    if (std::optional<PlannedActivation> refused = CheckBeforeTarget(player, ship, module, burst, computer)) {
        return std::move(*refused);
    }
    Object *data = ModuleData(module);

    Object *system = ShipSystem(ship);
    QuantumStatus quantum = game::Run<QuantumStatus>(GetQuantumData, module);
    // A light trade burst at home clones the shipments of the picked object onto the empty one the ship is docked at.
    if (quantum.Data && ShipmentCloneVal.Read<Object *>(quantum.Data) &&
        names::SolarSystemId.Read<int64_t>(system) == names::HomeSolarSystemId(player) &&
        ShipmentCloneCooldown.Read<int>(system) <= 0) {
        Object *dock = StaticObject(system, DockedObjectId(ship));
        if (!dock || !game::Run<bool>(IsCloneTarget, system, dock)) {
            return Refuse("", "TID_LIGHT_TRADE_BURST_NON_EMPTY_PLANET");
        }
        if (!target || !game::IsA(target, LogicStaticObject) || !game::Run<bool>(IsCloneSource, system, target)) {
            return Refuse("", "TID_LIGHT_TRADE_BURST_INVALID_SOURCE");
        }
    } else {
        Object *projectile = Projectile.Read<Object *>(data);
        if (projectile && !game::Run<bool>(IsProximityBomb, projectile) && IsProjectileWeapon.Read<bool>(data)) {
            return Refuse("", "TID_PASSIVE_MODULE_CANNOT_BE_ACTIVATED");
        }
        if (auto wrong = CheckTarget(ChooseTarget(ship, module), target)) return Refuse(*wrong);
    }

    PlannedActivation activation;
    Object *command = nullptr;
    if (game::Run<bool>(IsCorporationFlagship, ship)) {
        // ModuleButton2: the corporation's flagship activates by its own order, for no hydrogen.
        activation.Command = game::Handle(ActivateFlagshipCommand.Get().CreateNewInstance());
        command = activation.Command.Get();
        game::Run<void>(NewActivateFlagship, command, ship, module, target);
    } else {
        activation.Command = game::Handle(ActivateCommand.Get().CreateNewInstance());
        command = activation.Command.Get();
        game::Run<void>(NewActivate, command, ship, module, target);
        if (DataIndex(data) == ShipmentDrone) {
            ShipmentComputerLevel.Write<int>(command, computer);
            TradeBurstLevel.Write<int>(command, burst);
        }
        activation.HydrogenFP3 = game::RunStatic<int>(ActivationFuelCost, ship, module, system);
    }
    if (!IsValidForPlayer(command, player) || !IsValidForSolarSystem(command, system, names::PlayerId(player))) {
        std::string tid = TextOf(ErrorTID.Read<game::String *>(command));
        return Refuse("", tid.empty() ? "TID_CMD_FAILED_GENERIC" : tid,
                      TextOf(ErrorParam.Read<game::String *>(command)));
    }
    return activation;
}

ActivationResult ActivateModule(Object *app, Object *player, Object *ship, Object *module, Object *target) {
    ActivationResult result;
    result.Plan = PlanActivateModule(player, ship, module, target);
    if (result.Plan) result.Sent = client::SendCommand(app, result.Plan.Command.Get());
    if (result.Plan && !result.Sent) result.Plan.Refusal = "the game's client refused to send the activation";
    return result;
}

}  // namespace hslabs::unstable::actions
