// What the actions share for refusing and for the game's own checks of an order.
#pragma once

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/client/outcomes.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>

#include <optional>
#include <string>

namespace hslabs::unstable::actions::order_checks {

inline PlannedOrder Refuse(std::string why, std::optional<std::string> tid = std::nullopt) {
    PlannedOrder refused;
    refused.Refusal = tid ? outcomes::Text(*tid) : std::move(why);
    refused.ReasonId = std::move(tid);
    return refused;
}

// The game's own checks of the order, as the client makes them before it sends one (on the client they spend
// nothing), with the reason they give. A refusal keeps the order's costs, as the client still prices it.
inline PlannedOrder Checked(PlannedOrder plan, game::Object *player, game::Object *system) {
    static const game::FieldName errorTID{names::LogicCommand, "ErrorTID"};
    static const game::FieldName errorParam{names::LogicCommand, "ErrorStringParam1"};
    game::Object *command = plan.Command.Get();
    if (objects::IsValidForPlayer(command, player) &&
        objects::IsValidForSolarSystem(command, system, names::PlayerId(player))) {
        return plan;
    }
    // ErrorTID starts empty, and some checks fail without setting it: the client then shows nothing of its own.
    game::String *tid = errorTID.Read<game::String *>(command);
    std::string id = tid ? game::Text(tid) : "";
    PlannedOrder refused = Refuse("", id.empty() ? "TID_CMD_FAILED_GENERIC" : id);
    refused.HydrogenFP3 = plan.HydrogenFP3;
    refused.Credits = plan.Credits;
    refused.Crystals = plan.Crystals;
    refused.Seconds = plan.Seconds;
    if (game::String *param = errorParam.Read<game::String *>(command)) {
        std::string text = game::Text(param);
        if (!text.empty()) refused.Refusal += " [" + text + "]";
    }
    return refused;
}

}  // namespace hslabs::unstable::actions::order_checks
