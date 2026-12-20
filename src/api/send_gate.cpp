// The stable send gate (hslabs::SetSendGate), over the unstable one's Api slot: each message described by its type, its
// class and, for an order, the order's type and target.
#include <hslabs/hslabs.hpp>

#include <hslabs/common/log.hpp>
#include <hslabs/unstable/callbacks_glue.hpp>
#include <hslabs/unstable/client/held_orders.hpp>
#include <hslabs/unstable/client/messages.hpp>
#include <hslabs/unstable/game.hpp>
#include <hslabs/unstable/game_names.hpp>

#include <exception>
#include <memory>
#include <utility>

namespace hslabs {

namespace {

using unstable::game::Object;

OutgoingMessage Describe(Object *message) {
    namespace game = unstable::game;
    static const game::FieldName RequestedCommand{unstable::messages::AddCommand.Class(), "RequestedCommand"};
    static const game::MethodName TargetObject{unstable::names::LogicCommand, "client_GetFutureCommandTargetObjectId",
                                               0};
    OutgoingMessage described;
    described.Type = unstable::messages::TypeOf(message);
    described.Name = game::ShortClassOf(message);
    if (described.Type == unstable::messages::AddCommand.Type()) {
        if (Object *command = RequestedCommand.Read<Object *>(message)) {
            described.Command = unstable::held_orders::CommandName(command);
            described.Target = game::CallVirtual<int>(command, TargetObject);
        }
    }
    return described;
}

}  // namespace

void SetSendGate(std::function<bool(const OutgoingMessage &)> gate) {
    if (!gate) {
        unstable::callbacks_glue::GateSending(nullptr, unstable::callbacks_glue::GateSlot::Api);
        return;
    }
    auto held = std::make_shared<std::function<bool(const OutgoingMessage &)>>(std::move(gate));
    unstable::callbacks_glue::GateSending(
        [held](Object *message) {
            try {
                if ((*held)(Describe(message))) return true;
                log::Line("blocked outgoing " + std::to_string(unstable::messages::TypeOf(message)) + " " +
                          unstable::game::ShortClassOf(message) + ": refused by the program's send gate");
                return false;
            } catch (const std::exception &error) {
                log::Line(std::string("LOCAL: an outgoing message was dropped: the send gate failed: ") + error.what());
                return false;
            } catch (...) {
                log::Line("LOCAL: an outgoing message was dropped: the send gate failed");
                return false;
            }
        },
        unstable::callbacks_glue::GateSlot::Api);
}

}  // namespace hslabs
