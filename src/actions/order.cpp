#include <hslabs/unstable/actions/order.hpp>

#include <hslabs/unstable/client/client.hpp>

namespace hslabs::unstable::actions {

bool SendPlannedOrder(game::Object *app, const PlannedOrder &plan) {
    return plan && client::SendCommand(app, plan.Command.Get());
}

}  // namespace hslabs::unstable::actions
