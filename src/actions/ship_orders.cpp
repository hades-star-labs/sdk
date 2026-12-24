#include <hslabs/unstable/actions/ship_orders.hpp>

#include "order_checks.hpp"

#include <hslabs/unstable/actions/ship_design.hpp>

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using order_checks::Refuse;

const game::FieldName FleetName{objects::LogicCapitalShip, "FleetName"};
const game::FieldName ShipUpgradeLevel{objects::LogicCapitalShip, "ShipUpgradeLevel"};
const game::FieldName PendingJump{objects::LogicCapitalShip, "PendingJump"};
const game::FieldName WhiteStarOnly{objects::LogicCapitalShip, "IsWSOnlyShip"};
const game::MethodName IsFlagship{objects::LogicCapitalShip, "IsCorporationFlagship", 0};
const game::MethodName IsBlueStar{names::LogicSolarSystem, "IsBlueStar", 0};
const game::ClassName GlobalsClass{"Logic", "Logic", "LogicGlobals"};
const game::FieldName MinRenameLevel{GlobalsClass, "MinShipLevelThatSupportsRename"};
const game::FieldName DisbandUnlockLevel{GlobalsClass, "DisbandFleetUnlockLevel"};
const game::FieldName XPManager{names::LogicHumanPlayer, "m_xpManager"};
const game::ClassName XPManagerClass{"Logic", "Logic", "LogicXPManager"};
const game::MethodName XPLevel{XPManagerClass, "GetLevel", 0};
const game::ClassName StaticObjectClass{"Logic", "Logic", "LogicStaticObject"};
const game::FieldName CustomName{StaticObjectClass, "m_customName"};
const game::FieldName OriginalNameIndex{StaticObjectClass, "m_originalNameDataIdx"};
const game::MethodName CanChangeName{StaticObjectClass, "CanChangeName", 0};
const game::ClassName PlanetClass{"Logic", "Logic", "LogicPlanet"};
const game::ClassName DataTablesClass{"Logic", "Logic", "LogicDataTables"};
const game::FieldName StaticObjectNames{DataTablesClass, "m_lstStaticObjectNamesData"};
const game::ClassName LogicDataClass{"Logic", "Logic", "LogicData"};
const game::FieldName DataTID{LogicDataClass, "TID"};
const game::ClassName ModuleClass{"Logic", "Logic", "LogicModule"};
const game::FieldName AutoActivationOff{ModuleClass, "DisableAutoActivation"};
const game::MethodName SupportsAutoActivation{ModuleClass, "SupportsAutoActivation", 0};
const game::ClassName RenameShip{"Logic", "Logic", "LogicChangeFleetNameCommand"};
const game::MethodName NewRenameShip{RenameShip, ".ctor", 2};
const game::ClassName RenameObject{"Logic", "Logic", "LogicChangeStaticObjectNameCommand"};
const game::MethodName NewRenameObject{RenameObject, ".ctor", 2};
const game::ClassName DisbandShip{"Logic", "Logic", "LogicDisbandFleetCommand"};
const game::MethodName NewDisbandShip{DisbandShip, ".ctor", 1};
const game::ClassName SetAutoActivate{"Logic", "Logic", "LogicCommandSetModulaAutoActivate"};
const game::MethodName NewSetAutoActivate{SetAutoActivate, ".ctor", 3};
const game::FieldName ModuleDataList{DataTablesClass, "m_lstModuleData"};
const game::FieldName DarkModules{DataTablesClass, "m_lstDarkModules"};
const game::FieldName LightModules{DataTablesClass, "m_lstLightModules"};
const game::ClassName QuantumUpgradeData{"Logic", "Logic", "LogicQuantumModuleUpgradeData"};
const game::FieldName EnableQuantum{QuantumUpgradeData, "EnableQuantum"};
const game::ClassName ModuleDataClass{"Logic", "Logic", "LogicModuleData"};
const game::FieldName ModuleSlotTypeOfData{ModuleDataClass, "SlotType"};
const game::FieldName DoNotAward{ModuleDataClass, "DoNotAward"};
const game::ClassName ModuleSlotClass{"Logic", "Logic", "LogicModuleSlot"};
const game::FieldName SlotModule{ModuleSlotClass, "Module"};
const game::FieldName SlotTypeOfSlot{ModuleSlotClass, "SlotType"};
const game::FieldName ModuleSlots{objects::LogicCapitalShip, "ModuleSlots"};
const game::FieldName ModuleLevel{ModuleClass, "ZeroBasedUpgradeLevel"};
const game::MethodName FindModule{objects::LogicCapitalShip, "FindModule", 1};
const game::MethodName GetTechManager{names::LogicHumanPlayer, "get_TechManager", 0};
const game::ClassName TechManagerClass{"Logic", "Logic", "LogicTechManager"};
const game::MethodName BaseUnlockLevel{TechManagerClass, "GetModuleBaseUnlockLevel", 1};
const game::MethodName DarkLevel{TechManagerClass, "GetModuleDarkLevel", 1};
const game::MethodName LightLevel{TechManagerClass, "GetModuleLightLevel", 1};
const game::ClassName InstallModule{"Logic", "Logic", "LogicInstallModuleCommand"};
const game::MethodName CanUninstall{InstallModule, "CanUninstallModuleSlot", 1};
const game::MethodName NewInstallModule{InstallModule, ".ctor", 6};
const game::ClassName SwapModule{"Logic", "Logic", "LogicCommandSwapModule"};
const game::MethodName NewSwapModule{SwapModule, ".ctor", 3};
const game::FieldName ShipDataList{DataTablesClass, "m_lstShipData"};
const game::ClassName ShipDataClass{"Logic", "Logic", "LogicCapitalShipData"};
const game::FieldName CanBeBuilt{ShipDataClass, "CanBeBuilt"};
const game::MethodName OwnerShipyard{names::LogicSolarSystem, "GetOwnerPlayerShipyard", 0};
const game::ClassName ComponentClass{"Logic", "Logic", "LogicComponent"};
const game::MethodName ComponentOwner{ComponentClass, "get_Owner", 0};
const game::MethodName ShipUnlockedLevel{TechManagerClass, "GetShipUnlockedLevel", 1};
const game::FieldName AllowCustomDesigns{GlobalsClass, "AllowCustomDesigns"};
const game::ClassName ShipDesignClass{"Logic", "Logic", "LogicShipDesign"};
const game::FieldName DesignShipType{ShipDesignClass, "ShipDataIdx"};
const game::ClassName ProduceShip{"Logic", "Logic", "LogicCommandProduceShip"};
const game::MethodName NewProduceShip{ProduceShip, ".ctor", 4};
const game::MethodName ShipCost{ProduceShip, "GetShipCost", 2};
const game::FieldName OptionalDesign{ProduceShip, "m_optionalDesign"};
// ClientObjectInfoDialog.AutoActivateModuleIDs: the module types whose auto-activation the dialog offers.
constexpr int StealthIndex = 15, VengeanceIndex = 36;

bool IsPlayersShip(Object *player, Object *ship) {
    return ship && game::IsA(ship, objects::LogicCapitalShip) && objects::Owner(ship) == names::PlayerId(player);
}

std::string TextOf(game::String *text) { return text ? game::Text(text) : ""; }

// The name the screen shows for a planet or building (ClientStaticObject.GetObjectName and its overrides): the
// custom name, else a building's type's text, else the planet's original name from the tables.
std::string ShownName(Object *object) {
    std::string custom = TextOf(CustomName.Read<game::String *>(object));
    if (!custom.empty()) return custom;
    if (game::IsA(object, objects::LogicSpaceBuilding)) {
        return outcomes::Text(TextOf(DataTID.Read<game::String *>(objects::Data(object))));
    }
    int index = OriginalNameIndex.Read<int>(object);
    auto *names = StaticObjectNames.Read<game::List<Object *> *>(objects::Tables());
    if (index < 0 || !names || index >= names->size) return "";
    return objects::NameOfData(names->items->m_Items[index]).value_or("");
}

// The slots of the ship (LogicCapitalShip.ModuleSlots).
game::List<Object *> *Slots(Object *ship) { return ModuleSlots.Read<game::List<Object *> *>(ship); }

Object *ModuleDataByName(const std::string &type) {
    auto *list = ModuleDataList.Read<game::List<Object *> *>(objects::Tables());
    for (int i = 0; list && i < list->size; i++) {
        if (objects::NameOfData(list->items->m_Items[i]).value_or("") == type) return list->items->m_Items[i];
    }
    return nullptr;
}

Object *ShipDataByName(const std::string &type) {
    auto *list = ShipDataList.Read<game::List<Object *> *>(objects::Tables());
    for (int i = 0; list && i < list->size; i++) {
        if (objects::NameOfData(list->items->m_Items[i]).value_or("") == type) return list->items->m_Items[i];
    }
    return nullptr;
}

// Whether the quantum form of the module type is enabled (LogicDataTables.m_lstDarkModules or m_lstLightModules).
bool FormEnabled(const game::FieldName &forms, int index) {
    auto *list = forms.Read<game::List<Object *> *>(objects::Tables());
    return list && index < list->size && list->items->m_Items[index] &&
           EnableQuantum.Read<bool>(list->items->m_Items[index]);
}

}  // namespace

PlannedOrder PlanRenameShip(Object *player, Object *system, Object *ship, const std::string &name) {
    if (!player || !system) return Refuse("no star");
    if (!IsPlayersShip(player, ship)) return Refuse("not a ship of the player's");
    if (objects::IsDrone(ship) || game::Run<bool>(IsFlagship, ship)) return Refuse("the ship has no rename button");
    int least = MinRenameLevel.Read<int>(objects::Globals());
    if (ShipUpgradeLevel.Read<int>(ship) < least - 1) {
        PlannedOrder refused = Refuse("", "TID_ERROR_SHIP_TOO_LOW_LEVEL_TO_RENAME");
        refused.Refusal += " [" + std::to_string(least) + "]";
        return refused;
    }
    if (name == TextOf(FleetName.Read<game::String *>(ship))) return Refuse("the ship has that name already");
    PlannedOrder plan;
    plan.Command = game::Handle(RenameShip.Get().CreateNewInstance());
    game::Run<void>(NewRenameShip, plan.Command.Get(), ship, game::NewString(name));
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanRenameObject(Object *player, Object *system, Object *object, const std::string &name) {
    if (!player || !system) return Refuse("no star");
    bool renamable = object && (game::IsA(object, PlanetClass) || game::IsA(object, objects::LogicSpaceBuilding));
    if (!renamable || objects::Owner(object) != names::PlayerId(player)) {
        return Refuse("not a planet or building of the player's");
    }
    if (!game::CallVirtual<bool>(object, CanChangeName)) return Refuse("the object has no rename button");
    if (name == ShownName(object)) return Refuse("the object has that name already");
    PlannedOrder plan;
    plan.Command = game::Handle(RenameObject.Get().CreateNewInstance());
    game::Run<void>(NewRenameObject, plan.Command.Get(), object, game::NewString(name));
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanDisbandShip(Object *player, Object *system, Object *ship) {
    if (!player || !system) return Refuse("no star");
    if (!IsPlayersShip(player, ship)) return Refuse("not a ship of the player's");
    Object *xp = XPManager.Read<Object *>(player);
    bool offered = !game::Run<bool>(IsFlagship, ship) && !PendingJump.Read<bool>(ship) &&
                   !game::Run<bool>(IsBlueStar, system) && !WhiteStarOnly.Read<bool>(ship) && xp &&
                   game::Run<int>(XPLevel, xp) >= DisbandUnlockLevel.Read<int>(objects::Globals()) - 1;
    if (!offered) return Refuse("the ship has no abandon button");
    PlannedOrder plan;
    plan.Command = game::Handle(DisbandShip.Get().CreateNewInstance());
    game::Run<void>(NewDisbandShip, plan.Command.Get(), ship);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanSetModuleAutoActivate(Object *player, Object *system, Object *ship, int slot, bool on) {
    if (!player || !system) return Refuse("no star");
    if (!IsPlayersShip(player, ship)) return Refuse("not a ship of the player's");
    game::Refs modules = objects::SlotModules(ship);
    if (slot < 0 || size_t(slot) >= modules.size() || !modules[slot].Get()) return Refuse("no module in that slot");
    Object *module = modules[slot].Get();
    int index = objects::DataIndex(objects::ModuleData(module));
    if (index != StealthIndex && index != VengeanceIndex) return Refuse("the dialog offers no auto-activation for it");
    if (game::Run<bool>(IsFlagship, ship) || PendingJump.Read<bool>(ship) ||
        !game::Run<bool>(SupportsAutoActivation, module)) {
        return Refuse("the dialog offers no auto-activation for this ship");
    }
    if (AutoActivationOff.Read<bool>(module) != on) return Refuse(on ? "it is on already" : "it is off already");
    PlannedOrder plan;
    plan.Command = game::Handle(SetAutoActivate.Get().CreateNewInstance());
    game::Run<void>(NewSetAutoActivate, plan.Command.Get(), ship, index, on);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanInstallModule(Object *player, Object *system, Object *ship, int slot, const std::string &type,
                               ModuleForm form) {
    if (!player || !system) return Refuse("no star");
    if (!IsPlayersShip(player, ship)) return Refuse("not a ship of the player's");
    // ClientObjectInfoDialog shows the install modules button for a ship that is no drone, not about to jump, and not
    // the corporation's flagship.
    if (objects::IsDrone(ship) || PendingJump.Read<bool>(ship) || game::Run<bool>(IsFlagship, ship)) {
        return Refuse("the ship has no install modules button");
    }
    auto *slots = Slots(ship);
    if (!slots || slot < 0 || slot >= slots->size) return Refuse("no such slot");
    Object *picked = slots->items->m_Items[slot];
    int slotType = SlotTypeOfSlot.Read<int>(picked);
    PlannedOrder plan;
    plan.Command = game::Handle(InstallModule.Get().CreateNewInstance());
    if (type.empty()) {
        // AddModuleDialog lists the uninstall item for a filled slot that may be emptied.
        if (!SlotModule.Read<Object *>(picked) || !game::RunStatic<bool>(CanUninstall, slotType)) {
            return Refuse("the slot has no module to take out");
        }
        game::Run<void>(NewInstallModule, plan.Command.Get(), ship, static_cast<Object *>(nullptr), slot, 0, -1, -1);
        return order_checks::Checked(std::move(plan), player, system);
    }
    Object *data = ModuleDataByName(type);
    if (!data) return Refuse("no module type " + type);
    int index = objects::DataIndex(data);
    Object *tech = game::Run<Object *>(GetTechManager, player);
    int level = game::Run<int>(BaseUnlockLevel, tech, index);
    // AddModuleDialog lists a module of the slot's kind, awarded, unlocked, and not on the ship at that level.
    if (ModuleSlotTypeOfData.Read<int>(data) != slotType || DoNotAward.Read<bool>(data)) {
        return Refuse("the list does not offer " + type + " for that slot");
    }
    if (level == -1) return Refuse(type + " is not unlocked");
    Object *fitted = game::Run<Object *>(FindModule, ship, index);
    if (fitted && ModuleLevel.Read<int>(fitted) >= level) return Refuse("the ship has " + type + " at that level");
    // InstallModuleItem: the dark or light form, at the level the player has it, where the item shows its button.
    int dark = -1, light = -1;
    if (form == ModuleForm::Dark) {
        dark = game::Run<int>(DarkLevel, tech, index);
        if (dark == -1 || !FormEnabled(DarkModules, index)) return Refuse("no dark form of " + type + " to install");
    } else if (form == ModuleForm::Light) {
        light = game::Run<int>(LightLevel, tech, index);
        if (light == -1 || !FormEnabled(LightModules, index)) return Refuse("no light form of " + type + " to install");
    }
    game::Run<void>(NewInstallModule, plan.Command.Get(), ship, data, slot, level, dark, light);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanSwapModules(Object *player, Object *system, Object *ship, int slot, int other) {
    if (!player || !system) return Refuse("no star");
    if (!IsPlayersShip(player, ship)) return Refuse("not a ship of the player's");
    PlannedOrder plan;
    plan.Command = game::Handle(SwapModule.Get().CreateNewInstance());
    game::Run<void>(NewSwapModule, plan.Command.Get(), ship, slot, other);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanBuildShip(Object *player, Object *system, const std::string &type, int design) {
    if (!player || !system) return Refuse("no star");
    // OnProduceShipClicked does nothing without the star owner's shipyard; the list shows types that CanBeBuilt.
    Object *shipyard = game::Run<Object *>(OwnerShipyard, system);
    if (!shipyard || objects::Owner(game::Run<Object *>(ComponentOwner, shipyard)) != names::PlayerId(player)) {
        return Refuse("no shipyard of the player's in this star");
    }
    Object *data = ShipDataByName(type);
    if (!data || !CanBeBuilt.Read<bool>(data)) return Refuse("the build list does not show " + type);
    Object *picked = nullptr;
    if (design != -1) {
        // ProductionListItem.AddCustomLoadouts offers the player's designs for the type, where designs are allowed.
        std::vector<Object *> designs = Designs(player);
        if (!AllowCustomDesigns.Read<bool>(objects::Globals()) || design < 0 || design >= int(designs.size()) ||
            DesignShipType.Read<int>(designs[design]) != objects::DataIndex(data)) {
            return Refuse("design " + std::to_string(design) + " is not one of the player's designs for " + type);
        }
        picked = designs[design];
    }
    int cost = game::RunStatic<int>(ShipCost, data, player);
    int level = game::Run<int>(ShipUnlockedLevel, game::Run<Object *>(GetTechManager, player), data);
    PlannedOrder plan;
    plan.Command = game::Handle(ProduceShip.Get().CreateNewInstance());
    game::Run<void>(NewProduceShip, plan.Command.Get(), game::Run<Object *>(ComponentOwner, shipyard), data, cost,
                    level);
    OptionalDesign.Write(plan.Command.Get(), picked);
    plan.Credits = cost;
    PlannedOrder checked = order_checks::Checked(std::move(plan), player, system);
    // HUD.ConfirmBCSpend offers to buy the credits short instead of sending.
    if (checked && objects::StoredCredits(player) < cost) {
        PlannedOrder refused = Refuse("not enough credits");
        refused.Credits = cost;
        return refused;
    }
    return checked;
}

}  // namespace hslabs::unstable::actions
