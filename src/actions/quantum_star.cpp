#include <hslabs/unstable/actions/quantum_star.hpp>

#include "order_checks.hpp"

#include <cstdint>
#include <string>

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using order_checks::Refuse;

const game::FieldName QuantumStar{names::LogicSolarSystem, "QuantumStar"};
const game::MethodName IsCorpStar{names::LogicSolarSystem, "IsCorpStar", 0};
const game::ClassName QuantumStarData{"Logic", "Logic", "LogicQuantumStarInstanceData"};
const game::FieldName QuantumStarAlliance{QuantumStarData, "AllianceID"};
const game::FieldName HoursRushed{QuantumStarData, "NumHoursAlreadyRushed"};
const game::FieldName GatesByOwner{QuantumStarData, "CachedGatesByOwnerPlayerID"};
const game::MethodName IsInFlareup{QuantumStarData, "IsInFlareup", 0};
const game::MethodName CanRushForHours{QuantumStarData, "CanRushForHours", 1};
const game::FieldName PlayerAlliance{names::LogicHumanPlayer, "AllianceId"};
const game::MethodName GetPremiumCurrency{names::LogicHumanPlayer, "get_PremiumCurrency", 0};
const game::ClassName GlobalsClass{"Logic", "Logic", "LogicGlobals"};
const game::MethodName RushCost{GlobalsClass, "GetCrystalQuantumStarDNRushCost", 2};
const game::ClassName RushReveal{"Logic", "Logic", "LogicCommandRushQuantumStarDarkReveal"};
const game::MethodName NewRushReveal{RushReveal, ".ctor", 3};
const game::ClassName RefreshShip{"Logic", "Logic", "LogicCommandRefreshQSShip"};
const game::MethodName NewRefreshShip{RefreshShip, ".ctor", 2};
const game::MethodName RefreshValid{RefreshShip, "IsQSRefreshCommandValid", 3};
const game::ClassName ActivateStargate{"Logic", "Logic", "LogicCommandActivateStargate"};
const game::MethodName CorpStarJumpCost{ActivateStargate, "GetCorpStarJumpCostForShip", 2};
const game::ClassName UnityUtils{"Assembly-CSharp", "", "UnityUtils"};
const game::MethodName CanControl{UnityUtils, "CanShipBeControlledByPlayer", 2};
const game::FieldName PendingJump{objects::LogicCapitalShip, "PendingJump"};
const game::MethodName WaypointTravel{objects::LogicCapitalShip, "GetWaypointTravelComponent", 0};
const game::ClassName WaypointTravelClass{"Logic", "Logic", "LogicWaypointTravelComponent"};
const game::MethodName IsTravelling{WaypointTravelClass, "IsTravelling", 0};
const game::MethodName IsPreparingToDepart{WaypointTravelClass, "IsPreparingToDepart", 0};
constexpr int FuelFPUnit = 1000;  // LogicEconomyManager.FuelFPUnit

// The Quantum Star of the player's corporation this star is, or null.
Object *CorporationsQuantumStar(Object *player, Object *system) {
    if (!game::Run<bool>(IsCorpStar, system)) return nullptr;
    Object *star = QuantumStar.Read<Object *>(system);
    if (!star || QuantumStarAlliance.Read<int64_t>(star) != PlayerAlliance.Read<int64_t>(player)) return nullptr;
    return star;
}

bool HasGate(Object *star, int64_t player) {
    bool found = false;
    game::ForEachEntry<int64_t, Object *>(GatesByOwner.Read<Object *>(star), [&](int64_t key, Object *gate) {
        if (key == player && gate) found = true;
    });
    return found;
}

}  // namespace

PlannedOrder PlanRushQuantumStarReveal(Object *player, Object *system, int hours) {
    if (!player || !system) return Refuse("no star");
    Object *star = CorporationsQuantumStar(player, system);
    if (!star) return Refuse("not the player's corporation's Quantum Star");
    // QuantumStarStatusPage shows the 1, 8 and 24 hour buttons outside a flare-up, each where the star can be rushed.
    if (hours != 1 && hours != 8 && hours != 24) return Refuse("the status page rushes by 1, 8 or 24 hours");
    if (game::Run<bool>(IsInFlareup, star)) return Refuse("the Quantum Star is in a flare-up");
    if (!game::Run<bool>(CanRushForHours, star, hours)) return Refuse("the reveal cannot be rushed by that much");
    // OnRushQSDarkTimerClicked: a player without a gate in the star is told so.
    if (!HasGate(star, names::PlayerId(player))) return Refuse("", "TID_QS_SPEED_FLAREUP_INVALID_PLAYER");
    PlannedOrder plan;
    plan.Crystals = game::Run<int>(RushCost, objects::Globals(), hours, HoursRushed.Read<int>(star));
    // HUD.CheckForPremiumCurrencySpend, after the confirmation: the UI offers crystals for sale instead of sending.
    if (game::Run<int>(GetPremiumCurrency, player) < plan.Crystals) {
        PlannedOrder refused = Refuse("not enough crystals");
        refused.Crystals = plan.Crystals;
        return refused;
    }
    plan.Command = game::Handle(RushReveal.Get().CreateNewInstance());
    game::Run<void>(NewRushReveal, plan.Command.Get(), plan.Crystals, hours, PlayerAlliance.Read<int64_t>(player));
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanRefreshQuantumStarShip(Object *player, Object *system, Object *ship) {
    if (!player || !system) return Refuse("no star");
    if (!ship || !game::IsA(ship, objects::LogicCapitalShip) || objects::Owner(ship) != names::PlayerId(player)) {
        return Refuse("not a ship of the player's");
    }
    // SelectionBarActionButtons shows the refresh button for a ship the player controls, no drone, not preparing to
    // depart, travelling or about to jump, in a corporation's star in a flare-up.
    Object *travel = game::Run<Object *>(WaypointTravel, ship);
    Object *star = game::Run<bool>(IsCorpStar, system) ? QuantumStar.Read<Object *>(system) : nullptr;
    if (!game::RunStatic<bool>(CanControl, ship, player) || objects::IsDrone(ship) || PendingJump.Read<bool>(ship) ||
        (travel && (game::Run<bool>(IsTravelling, travel) || game::Run<bool>(IsPreparingToDepart, travel))) || !star ||
        !game::Run<bool>(IsInFlareup, star)) {
        return Refuse("the ship has no refresh button");
    }
    // OnRefreshQSShipClicked checks IsQSRefreshCommandValid first, and shows its reason.
    game::String *reason = nullptr;
    if (!game::RunStatic<bool>(RefreshValid, ship, names::PlayerId(player), &reason)) {
        std::string tid = reason ? game::Text(reason) : "";
        return tid.empty() ? Refuse("the ship cannot be refreshed") : Refuse("", tid);
    }
    PlannedOrder plan;
    plan.HydrogenFP3 =
        game::RunStatic<int>(CorpStarJumpCost, objects::DataIndex(objects::ShipData(ship)), player) * FuelFPUnit;
    plan.Command = game::Handle(RefreshShip.Get().CreateNewInstance());
    game::Run<void>(NewRefreshShip, plan.Command.Get(), ship, player);
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace hslabs::unstable::actions
