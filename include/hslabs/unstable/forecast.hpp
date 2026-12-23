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

/// Draws the copy's next `rolls` counter values now (LogicSolarSystem.CreateNewRandom), as the star draws one when its
/// counter rolls: what is revealed or generated next is drawn from the counter's value then.
void RollCounter(game::Object *copy, int rolls);

/// Finishes now, on the copy, the scan of sector (q, r) by the building `scanner` (its object id), as its count running
/// out does (LogicSectorScannerComponent.FinishSectorReveal): the sector is revealed from the counter's value now.
/// False for no such building, or one that does not scan sectors.
bool RevealSector(game::Object *copy, int scanner, int q, int r);

/// While one lives on a thread, the client's sends on that thread (client::SendCommand) go to `copy` by Schedule, as
/// `player`'s, and never to the server; and the client's records of orders in flight (a ship's route and the trade
/// dialog's shipments, waiting for the server's answer) are neither read nor written, since they belong to the star
/// the client is in. So the actions, planned on the copy's ships and objects, work on the copy as they work on the
/// star.
class Scheduling {
public:
    Scheduling(game::Object *copy, game::Object *player);
    ~Scheduling();
    Scheduling(const Scheduling &) = delete;
    Scheduling &operator=(const Scheduling &) = delete;

    /// The one living on the calling thread, or null.
    static const Scheduling *Active();
    game::Object *Copy() const { return copy_; }
    game::Object *Player() const { return player_; }
    /// The game's text id for why the last order scheduled was refused, or none.
    const std::optional<std::string> &Refusal() const { return refusal_; }
    void Refused(std::optional<std::string> reason) const { refusal_ = std::move(reason); }

private:
    game::Object *copy_;
    game::Object *player_;
    const Scheduling *previous_;
    mutable std::optional<std::string> refusal_;
};

}  // namespace hslabs::unstable::forecast
