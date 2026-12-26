// A forecast: a copy of a star, played on by its own logic, with orders given to it as the server would take them.
// Nothing that runs on a copy reaches the client's star or the server: the copy is a star of its own, its orders go
// into its own queue, and it has no listener of the client's.
//
// What a copy holds: the star as saved with its server-only fields (LogicSolarSystem.SaveToFB with them), loaded into
// a new star at the same subtick, and a copy of the player (CopyPlayer). What it does not: the player's state changing
// as the star plays on (credits from deliveries, hydrogen from mining), which the server makes and the copy's plain
// listener drops, so the player copy stays as it was made unless changed here; and the orders the client has sent and
// the server has not yet run, which the copy does not know of.
//
// The changes below are for copies only: they make a copy's star and player what a test or a simulation needs, which
// the server alone could make of a real star.
#pragma once

#include <hslabs/unstable/game.hpp>

#include <optional>
#include <string>

namespace hslabs::unstable::forecast {

/// A copy of the star, with a plain listener (LogicSolarSystemListener) as the server gives a star.
game::Object *Copy(game::Object *system);

/// A copy of the player, made as the client makes its player from the server's (LogicMessageFullPlayerUpdate: a new
/// LogicHumanPlayer with the player's id, loaded by LoadFromFB from the player saved by SaveToFB without the server's
/// fields). Changing it changes nothing of the player's.
game::Object *CopyPlayer(game::Object *player);

/// Plays the copy on through `seconds` away, as the game catches a star up at login
/// (LogicSolarSystem.FastForwardSystem).
void PlayTimeAway(game::Object *copy, int seconds);

/// The player copy's stored credits set to `credits` (LogicEconomyManager.AddCredits of the difference, past the cap).
void SetCredits(game::Object *player, int credits);
/// `credits` added to the player copy's stored credits as income is, up to its storage (AddCredits, respecting the
/// cap).
void AddCredits(game::Object *player, int credits);
/// The player copy's stored hydrogen set to `hydrogen` (LogicEconomyManager.m_storedFuelFP3).
void SetHydrogen(game::Object *player, int hydrogen);

/// The shipments an object of the copy holds: a planet's or a station's trade jobs (m_lstTradeJobs), or a ship's cargo
/// (m_lstCarriedJobs). Null for no such object, or one that holds none.
game::List<game::Object *> *Shipments(game::Object *copy, int holder);
/// The shipment with id `shipment` (ShipmentUID) in `list`, or null.
game::Object *FindShipment(game::List<game::Object *> *list, int shipment);
/// A new shipment (LogicTransportItem) with an id, the object it is bound for and the credits it pays.
game::Object *NewShipment(int id, int destination, int reward);
/// Puts `shipment` at the end of `list`, or takes it out.
void AddShipment(game::List<game::Object *> *list, game::Object *shipment);
void RemoveShipment(game::List<game::Object *> *list, game::Object *shipment);
/// The object `shipment` is bound for (ShipmentDestinationObjectId).
void SetDestination(game::Object *shipment, int destination);
/// The level (ModuleRSLevel_ZeroBased, from 0) and the hold (TransportSlotsUsed) of the artifact `shipment` carries.
/// False for a shipment that carries none.
bool SetArtifact(game::Object *shipment, int level, int slots);
/// Takes the last artifact waiting at the research station `station` out of its queue (RemoveResearchItem): one not
/// under research. False for no research station, or none waiting.
bool RemoveWaitingArtifact(game::Object *copy, int station);

/// Takes the player copy's saved design at `design` (its index in CustomShipDesigns) out of its library, as the server
/// does for LogicMessageDeleteCustomShipDesign. False for no design there.
bool RemoveDesign(game::Object *player, int design);

/// A new building of type `type` (as LogicSpaceBuildingData names it, such as "WarpLaneHub") owned by `owner`, at
/// (`x`, `y`) in the copy, finished: made as the game's purchase makes it (LogicSpaceBuilding of the type's data,
/// AddStaticObject), with its construction started and finished at once (FinishConstructionNow). Null for no such
/// type.
game::Object *PlaceBuilding(game::Object *copy, int64_t owner, const std::string &type, int x, int y);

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
