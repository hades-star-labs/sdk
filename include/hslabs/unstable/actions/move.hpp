// Moving a ship to an object of its star, as a player does in the game's UI by picking the ship and then the
// destination (ShipMoveHelper2.AddWaypoint): the same route through active warp lanes, the same hydrogen, the same
// checks, and the same order. The UI's confirmations (dropping a loading shipment, spending the hydrogen) send nothing
// and are the UI's alone: calling the action is the player's go-ahead.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>

#include <optional>
#include <string>

namespace hslabs::unstable::actions {

/// The move's choices, as the UI asks them.
struct MoveOptions {
    /// In a Red Star the UI asks "depart now or later" for a ship with no route yet that is a Miner at work, or (in a
    /// generated Red Star) a transport loading a shipment, and writes the answer into the order. Later: the Miner waits
    /// until told to depart (DelayIndefinitely); the transport waits until its artifacts are loaded
    /// (DelayUntilAllArtifactsLoaded). Elsewhere it has no effect.
    bool DepartLater = false;
};

/// The order the UI would send, or why it would send none.
struct PlannedMove {
    game::Handle Command;                 ///< LogicSetStaticObjectWaypointCommand; empty when refused
    int HydrogenFP3 = 0;                  ///< what the move costs, as the server charges it
    std::optional<game::Refs> Path;       ///< the hubs flown through, when it takes warp lanes
    std::string Refusal;                  ///< why there is no order, in the game's words when it has them
    std::optional<std::string> ReasonId;  ///< the game's text id for the refusal (TID_...), when it gives one
    game::Ref Ship;                       ///< the ship moved
    game::Ref Destination;                ///< the object it moves to

    /// Whether there is an order to send.

    explicit operator bool() const { return Command.Get() != nullptr; }
};

/// Plans the move on the client's thread, sending nothing. It builds on the ship's route as the UI predicts it: its own
/// with the movement orders sent and not yet run (move_record). A corporation flagship's move is refused: the UI sends
/// a different order for it, which this action does not make yet.
PlannedMove PlanMove(game::Object *ship, game::Object *destination, const MoveOptions &options = {});

/// The client's own warp lane search between two objects (WarpLanePathfinding.FindAcceleratedPath): the hubs, in
/// order; none when it finds no way through the lanes.
std::optional<game::Refs> LanePath(game::Object *system, game::Object *start, game::Object *end);

/// Whether flying from one object to the next is a jump on an active lane, free of distance and hydrogen
/// (LogicWaypointTravelComponent.IsActiveWarpLaneSegment).
bool JumpsLane(game::Object *from, game::Object *to);

/// A move planned and, when the game's checks took it, sent.
struct MoveResult {
    PlannedMove Plan;   ///< the order as planned, or why there is none
    bool Sent = false;  ///< the client took the order (ClientApplication.SendClientCommand) and sent it to the server
};

/// Plans the move and sends it through the client's own checks, and records it in flight. As the UI does, the order
/// skips the client's star check (SkipSolarSystemValidationOnClient), which reads the ship's route without the orders
/// in flight, once the UI's own checks have passed. Whether the server runs the order comes at its tick (outcomes).
MoveResult Move(game::Object *app, game::Object *ship, game::Object *destination, const MoveOptions &options = {});

/// What the UI does once the client has sent a move: records the waypoint as in flight (move_record). Move does this;
/// for a program that sends the planned command itself.
void RecordMove(const PlannedMove &move);

/// The move helper's other orders for a ship (ShipMoveHelper2: the HUD's clear waypoint, depart now and cancel
/// departure buttons), or why the UI would send none.
struct PlannedRouteOrder {
    game::Handle Command;  ///< LogicCancelWaypointsCommand, LogicCommandFleetDepartNow or LogicCommandFleetCancelDepart
    game::Ref Ship;        ///< the ship the order is for
    int Kind = 0;          ///< what it records in flight (move_record::Pending)
    std::string Refusal;   ///< why there is no order, in the game's words when it has them
    std::optional<std::string> ReasonId;  ///< the game's text id for the refusal (TID_...), when it gives one

    /// Whether there is an order to send.

    explicit operator bool() const { return Command.Get() != nullptr; }
};

/// Removes the last waypoint of the ship's route, while it has one after the one it is bound for (RemoveLastWaypoint).
PlannedRouteOrder PlanRemoveLastWaypoint(game::Object *player, game::Object *ship);
/// Departs at once, a ship waiting to depart (DepartNow).
PlannedRouteOrder PlanDepartNow(game::Object *player, game::Object *ship);
/// Cancels the departure of a ship waiting to depart, and its route (CancelPendingDepart).
PlannedRouteOrder PlanCancelDeparture(game::Object *player, game::Object *ship);

/// A route order planned and, when the game's checks took it, sent.
struct RouteOrderResult {
    PlannedRouteOrder Plan;  ///< the order as planned, or why there is none
    bool Sent = false;  ///< the client took the order (ClientApplication.SendClientCommand) and sent it to the server
};

/// Sends the order through the client's own checks and, once sent, records it in flight (RecordRouteOrder).
RouteOrderResult SendRouteOrder(game::Object *app, PlannedRouteOrder plan);
void RecordRouteOrder(const PlannedRouteOrder &order);

}  // namespace hslabs::unstable::actions
