// An order an action plans, as the UI would send it, or why it would send none: what the actions with no more to say
// than that share (the research station's collect, a Miner's program, a warp lane's link, a ship's refit).
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>

#include <optional>
#include <string>

namespace hslabs::unstable::actions {

/// The order the UI would send, or why it would send none.
struct PlannedOrder {
    game::Handle Command;                 ///< the game's command; empty when refused (the costs stay, once priced)
    int HydrogenFP3 = 0;                  ///< what it costs, in thousandths of hydrogen, when it costs any
    int Credits = 0;                      ///< what it costs in credits, when it costs any
    int Crystals = 0;                     ///< what it costs in crystals, when it costs any
    int Seconds = 0;                      ///< a planet or building upgrade: how long it takes
    std::string Refusal;                  ///< why there is no order, in the game's words when it has them
    std::optional<std::string> ReasonId;  ///< the game's text id for the refusal (TID_...), when it gives one

    /// Whether there is an order to send.
    explicit operator bool() const { return Command.Get() != nullptr; }
};

/// Sends a planned order through the client's own checks (ClientApplication.SendClientCommand): whether it was sent.
/// A refused plan sends nothing.
bool SendPlannedOrder(game::Object *app, const PlannedOrder &plan);

}  // namespace hslabs::unstable::actions
