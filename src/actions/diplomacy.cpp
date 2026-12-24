#include <hslabs/unstable/actions/diplomacy.hpp>

#include "order_checks.hpp"

namespace hslabs::unstable::actions {

namespace {

using game::Object;
using order_checks::Refuse;

const game::MethodName DiplomacyManager{names::LogicHumanPlayer, "get_DiplomacyManager", 0};
const game::ClassName DiplomacyManagerClass{"Logic", "Logic", "LogicDiplomacyManager"};
const game::MethodName HasRelationsWith{DiplomacyManagerClass, "HasEstablishedDiplomaticRelationsWith", 1};
const game::FieldName AllowPickUp{names::LogicSolarSystem, "YSPermission_AllowPickUpArtifacts"};
const game::FieldName AllowDropOff{names::LogicSolarSystem, "YSPermission_AllowDropOffArtifacts"};
const game::ClassName SetPermissions{"Logic", "Logic", "LogicCommandSetDiploPermissions"};
const game::MethodName NewSetPermissions{SetPermissions, ".ctor", 0};
const game::FieldName CommandMining{SetPermissions, "AllowMining"};
const game::FieldName CommandLoad{SetPermissions, "AllowLoadArtifacts"};
const game::FieldName CommandUnload{SetPermissions, "AllowUnloadArtifacts"};

}  // namespace

PlannedOrder PlanSetArtifactPermission(Object *player, Object *system, int64_t contact, ArtifactPermission permission,
                                       bool allow) {
    if (!player || !system) return Refuse("no star");
    // The panel shows its switches only for a contact the player has relations with (Refresh).
    Object *manager = game::Run<Object *>(DiplomacyManager, player);
    if (!manager || !game::Run<bool>(HasRelationsWith, manager, contact)) {
        return Refuse("no diplomatic relations with that player");
    }
    // The switches show the star's permissions; a press flips one.
    bool pickUp = AllowPickUp.Read<bool>(system), dropOff = AllowDropOff.Read<bool>(system);
    bool &changed = permission == ArtifactPermission::PickUp ? pickUp : dropOff;
    if (changed == allow) return Refuse("the permission is already as asked");
    changed = allow;
    PlannedOrder plan;
    plan.Command = game::Handle(SetPermissions.Get().CreateNewInstance());
    Object *command = plan.Command.Get();
    game::Run<void>(NewSetPermissions, command);
    CommandMining.Write<bool>(command, false);
    CommandLoad.Write<bool>(command, pickUp);
    CommandUnload.Write<bool>(command, dropOff);
    return order_checks::Checked(std::move(plan), player, system);
}

}  // namespace hslabs::unstable::actions
