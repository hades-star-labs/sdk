// The orders a corporation holds for later ticks in a White Star: moves, jumps and module uses its players set ahead in
// the time machine. The server keeps them and runs each at its subtick; it gives a corporation member its own
// corporation's (LogicMessageFutureCommandsForAllianceResponse, the answer to a FutureCommandsForAllianceRequest naming
// the star), never another's.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace hslabs::unstable::held_orders {

/// One held order: when it runs, whose it is, what it does and the object it acts on (the game's own
/// client_GetFutureCommandTargetObjectId: the ship's fleet for a move or a jump; -1 for none).
struct HeldOrder {
    int Subtick = 0;      ///< the tick it runs at
    int64_t Player = 0;   ///< whose it is
    std::string Command;  ///< the order's class, such as "LogicCommandActivateModule"
    int Target = -1;      ///< the object it acts on, or -1
    /// Every field the same.
    bool operator==(const HeldOrder &other) const = default;
};

/// The answer's orders, by subtick then in the answer's order.
std::vector<HeldOrder> Read(game::Object *response);
/// The answer's dictionary itself (Dictionary<int, List<LogicCommand>>, keyed by subtick), as LogicSolarSystem's
/// CatchUpToSubtick takes it.
game::Object *Orders(game::Object *response);
/// "SetStaticObjectWaypoint" for a LogicSetStaticObjectWaypointCommand: the class without "Logic" and "Command".
std::string CommandName(game::Object *command);

}  // namespace hslabs::unstable::held_orders
