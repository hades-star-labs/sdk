// A forecast: a copy of a star, played on by its own logic, with orders given to it as the server would take them.
// Nothing that runs on a copy reaches the client's star or the server: the copy is a star of its own, its orders go
// into its own queue, and it has no listener of the client's.
//
// What a copy holds: the star as saved with its server-only fields (LogicSolarSystem.SaveToFB with them), loaded into
// a new star at the same subtick. What it does not: the player's own state (credits, hydrogen, crystals, research),
// which lives on the player and which on the client only the server changes, so it stays as it is now; and the orders
// the client has sent and the server has not yet run, which the copy does not know of.
#pragma once

#include <hslabs/unstable/game.hpp>

#include <optional>
#include <string>

namespace hslabs::unstable::forecast {

/// A copy of the star, with a plain listener (LogicSolarSystemListener) as the server gives a star.
game::Object *Copy(game::Object *system);

/// Gives an order to a copy as the client and then the server would take it: the client's checks
/// (IsValidCommandForPlayer, then IsValidCommandForSolarSystem unless the order skips it on the client, as route
/// orders do), the server's preparation (ServerInit, which fills in what only the server knows, such as a loadout's
/// module levels from the player's record), then the order scheduled for the copy's next tick. The order is the
/// player's (its m_playerId is set). None when taken; the game's text id for why not (TID_...) when refused.
std::optional<std::string> Schedule(game::Object *copy, game::Object *player, game::Object *command);

/// Plays the copy on by `ticks` of its own logic (LogicSolarSystem.Tick), running the orders scheduled for them.
void Tick(game::Object *copy, int ticks = 1);

}  // namespace hslabs::unstable::forecast
