// The client's record of a ship's movement orders sent and not yet run, kept as the UI's move helper keeps it
// (ShipMoveHelper2's pending actions): a waypoint added, the last one removed, a departure now or cancelled, recorded
// when the client sends it and dropped when the star runs it (ClientSolarSystem.PostProcessCommand) or the client goes
// to another star. The ship's predicted route is its own with those applied, and the move actions plan on it, so a
// second order builds on the first as the UI's would.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>
#include <hslabs/unstable/game_objects.hpp>

#include <optional>
#include <vector>

namespace hslabs::unstable::move_record {

/// ShipMoveHelper2.PendingAction.PendingActionType.
enum class Pending { AddWaypoint, ClearLastWaypoint, DepartNow, CancelDepart };

/// What the move actions read of a waypoint: its object and where the ship docks there.
struct PredictedWaypoint {
    int ObjectId;               ///< the object, or -1 for a point in space
    objects::Vector2 Position;  ///< where the ship docks there
};

/// An order the client sent for the ship; a waypoint added carries its end.
void Sent(int shipId, Pending kind, std::optional<PredictedWaypoint> waypoint = std::nullopt);

/// The ship's route with the orders in flight applied (EvaluatedPredictedWaypoints).
std::vector<PredictedWaypoint> Predicted(game::Object *ship);
/// Waiting to depart with the orders in flight applied (ShipMoveHelper2.IsPreparingToDepart).
bool IsPreparingToDepart(game::Object *ship);

/// From the star's command execution, for the player's own commands: drops a movement order that has run.
void Processed(game::Object *command);
/// The client is in another star now: the record is dropped.
void AreaTransition();

}  // namespace hslabs::unstable::move_record
