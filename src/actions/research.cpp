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

}  // namespace hslabs::unstable::actions
