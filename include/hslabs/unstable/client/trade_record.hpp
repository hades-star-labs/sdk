// The client's record of shipment orders sent and not yet run, kept in the game's own TradeCommandManager as the trade
// dialog keeps it: a load, an unload or an artifact queued is recorded when the client sends it, and dropped when the
// star runs it (ClientSolarSystem.PostProcessCommand) or the client goes to another star (Game's area transition).
// The dialog lists and counts shipments through it, so a second order never builds on one not yet run.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>

#include <vector>

namespace hslabs::unstable::trade_record {

/// The shipments aboard the ship with the record applied (TradeCommandManager.GetAllJobsForShip).
std::vector<game::Object *> JobsForShip(game::Object *ship);
/// The shipments the holder offers with the record applied (TradeCommandManager.GetAllJobsForStaticObject).
std::vector<game::Object *> JobsForHolder(game::Object *holder);

/// An order the client sent: shipments loaded onto the ship from the holder, unloaded from it, or an artifact queued.
void Loaded(int shipId, int holderId, const std::vector<game::Object *> &shipments);
void Unloaded(int shipId, int holderId, const std::vector<game::Object *> &shipments);
void Queued(int shipId, int holderId, game::Object *artifact);

/// From the star's command execution, for the player's own commands: drops a shipment order that has run.
void Processed(game::Object *command);
/// The client is in another star now: the record is dropped.
void AreaTransition();

}  // namespace hslabs::unstable::trade_record
