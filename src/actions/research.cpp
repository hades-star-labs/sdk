#include <hslabs/unstable/actions/research.hpp>

#include "order_checks.hpp"

namespace hslabs::unstable::actions {

namespace {

using game::Object;

const game::ClassName ResearchComponent{"Logic", "Logic", "LogicResearchComponent"};
const game::MethodName GetItemAtSlot{ResearchComponent, "GetItemAtSlot", 1};
const game::ClassName ResearchItem{ResearchComponent, "ResearchItem"};
const game::FieldName ReadyToCollect{ResearchItem, "readyToCollect"};
const game::ClassName ClaimResearch{"Logic", "Logic", "LogicCommandClaimResearchedArtifactRewards"};
const game::MethodName NewClaimResearch{ClaimResearch, ".ctor", 2};
const game::FieldName ItemArtifact{ResearchItem, "Artifact"};
const game::ClassName TransportItem{"Logic", "Logic", "LogicTransportItem"};
const game::FieldName TransportArtifact{TransportItem, "Artifact"};
const game::ClassName ArtifactDescription{"Logic", "Logic", "LogicArtifactDescription"};
const game::FieldName IsTutorialArtifact{ArtifactDescription, "IsTutorialArtifact"};
const game::MethodName IsSwapTarget{ResearchComponent, "IsSlotIndexValidAsSwapTarget", 1};
const game::ClassName FinishNow{"Logic", "Logic", "LogicCommandFinishArtifactResearchNow"};
const game::MethodName NewFinishNow{FinishNow, ".ctor", 2};
const game::MethodName FinishNowCost{FinishNow, "GetPremiumCurrencyCost", 2};
const game::ClassName FinishAll{"Logic", "Logic", "LogicCommandFinishAndClaimAllArtifacts"};
const game::MethodName NewFinishAll{FinishAll, ".ctor", 1};
const game::MethodName FinishAllCost{FinishAll, "GetCost", 1};
const game::ClassName Salvage{"Logic", "Logic", "LogicCommandSalvageArtifact"};
const game::MethodName NewSalvage{Salvage, ".ctor", 2};
const game::MethodName SalvageAllCredits{Salvage, "GetSalvageAllDockedShipCRRewards", 2};
const game::ClassName Swap{"Logic", "Logic", "LogicCommandSwapResearchItems"};
const game::MethodName NewSwap{Swap, ".ctor", 0};
const game::FieldName SwapA{Swap, "ItemAIndex"};
const game::FieldName SwapB{Swap, "ItemBIndex"};
const game::MethodName GetPremiumCurrency{names::LogicHumanPlayer, "get_PremiumCurrency", 0};

using order_checks::Refuse;

// HUD.CheckForPremiumCurrencySpend: the UI offers crystals for sale instead of sending.
bool CrystalsShort(Object *player, int crystals) { return game::Run<int>(GetPremiumCurrency, player) < crystals; }

PlannedOrder ShortOfCrystals(int crystals) {
    PlannedOrder refused = Refuse("not enough crystals");
    refused.Crystals = crystals;
    return refused;
}

}  // namespace

PlannedOrder PlanClaimResearch(Object *player, Object *system, Object *station, int slot) {
    using order_checks::Refuse;
    if (!player || !system || !station) return Refuse("no such station");
    Object *research = objects::Component(station, ResearchComponent);
    if (!research) return Refuse("not a research station");
    if (slot != -1) {
        Object *item = game::Run<Object *>(GetItemAtSlot, research, slot);
        if (!item || !ReadyToCollect.Read<bool>(item)) return Refuse("nothing in that slot is ready to collect");
    }
    PlannedOrder plan;
    plan.Command = game::Handle(ClaimResearch.Get().CreateNewInstance());
    game::Run<void>(NewClaimResearch, plan.Command.Get(), station, slot);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanFinishResearchNow(Object *player, Object *system, Object *station, int slot) {
    if (!player || !system || !station) return Refuse("no such station");
    Object *research = objects::Component(station, ResearchComponent);
    if (!research) return Refuse("not a research station");
    PlannedOrder plan;
    plan.Crystals = game::RunStatic<int>(FinishNowCost, research, slot);
    if (CrystalsShort(player, plan.Crystals)) return ShortOfCrystals(plan.Crystals);
    plan.Command = game::Handle(FinishNow.Get().CreateNewInstance());
    game::Run<void>(NewFinishNow, plan.Command.Get(), station, slot);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanFinishAllResearchNow(Object *player, Object *system, Object *station) {
    if (!player || !system || !station) return Refuse("no such station");
    Object *research = objects::Component(station, ResearchComponent);
    if (!research) return Refuse("not a research station");
    PlannedOrder plan;
    plan.Crystals = game::RunStatic<int>(FinishAllCost, research);
    if (plan.Crystals <= 0) return Refuse("no research to finish");
    if (CrystalsShort(player, plan.Crystals)) return ShortOfCrystals(plan.Crystals);
    plan.Command = game::Handle(FinishAll.Get().CreateNewInstance());
    game::Run<void>(NewFinishAll, plan.Command.Get(), station);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanSalvageResearch(Object *player, Object *system, Object *station, int slot) {
    if (!player || !system || !station) return Refuse("no such station");
    Object *research = objects::Component(station, ResearchComponent);
    if (!research) return Refuse("not a research station");
    Object *item = game::Run<Object *>(GetItemAtSlot, research, slot);
    Object *carried = item ? ItemArtifact.Read<Object *>(item) : nullptr;
    Object *artifact = carried ? TransportArtifact.Read<Object *>(carried) : nullptr;
    if (!artifact) return Refuse("no artifact in that slot");
    if (IsTutorialArtifact.Read<bool>(artifact)) return Refuse("the tutorial's artifact cannot be salvaged");
    PlannedOrder plan;
    plan.Command = game::Handle(Salvage.Get().CreateNewInstance());
    game::Run<void>(NewSalvage, plan.Command.Get(), station, slot);
    return order_checks::Checked(std::move(plan), player, system);
}

int ShipArtifactsSalvageCredits(Object *station) {
    return station ? game::RunStatic<int>(SalvageAllCredits, station, static_cast<Object *>(nullptr)) : 0;
}

PlannedOrder PlanSalvageShipArtifacts(Object *player, Object *system, Object *station) {
    if (!player || !system || !station) return Refuse("no such station");
    if (!objects::Component(station, ResearchComponent)) return Refuse("not a research station");
    if (ShipArtifactsSalvageCredits(station) <= 0) return Refuse("no artifact aboard the ships docked there");
    PlannedOrder plan;
    plan.Command = game::Handle(Salvage.Get().CreateNewInstance());
    game::Run<void>(NewSalvage, plan.Command.Get(), station, -1);
    return order_checks::Checked(std::move(plan), player, system);
}

PlannedOrder PlanSwapResearch(Object *player, Object *system, Object *station, int a, int b) {
    if (!player || !system || !station) return Refuse("no such station");
    Object *research = objects::Component(station, ResearchComponent);
    if (!research) return Refuse("not a research station");
    // ResearchDialog.CheckForSwapCommand: another item, and one the dragged item may go onto.
    if (a == b) return Refuse("the same slot");
    if (!game::Run<bool>(IsSwapTarget, research, b)) return Refuse("that slot cannot take another item");
    PlannedOrder plan;
    plan.Command = game::Handle(Swap.Get().CreateNewInstance());
    game::Run<void>(NewSwap, plan.Command.Get());
    SwapA.Write<int>(plan.Command.Get(), a);
    SwapB.Write<int>(plan.Command.Get(), b);
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace hslabs::unstable::actions
