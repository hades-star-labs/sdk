/// @file
/// Local simulation: forecasts, copies of the star a client is in and of its player, that the library plays on and
/// changes on this machine alone.
///
/// Nothing here talks to the game's server, and nothing here touches the client a forecast was made from: a forecast
/// has its own star and its own player, and every call refuses a client that is not one (Refused). Use it to see what
/// orders would do before giving them, to plan from a counter or a finish, and to set up the state a test needs. The
/// changes (credits, hydrogen, shipments, artifacts, time away) are ones only the server makes of a real star; on a
/// forecast they stand in for it.
#pragma once

#include <hslabs/hslabs.hpp>

#include <functional>
#include <memory>

namespace hslabs::sim {

/// @name Forecasts
///@{
/// A forecast: a client on a copy of the star `client` is in now, and of its player, played on by the star's own
/// logic. Its actions and views work on the copies: an action's order goes into the copy as the server would take it
/// (the client's checks, the server's preparation, then the copy's next tick), never to the server, and is refused with
/// the game's reason (Refused) when the server would refuse it; the client's records of orders in flight are of the
/// client's star and play no part. It does not connect or visit. The player copy stays as it was made unless changed
/// here: what the server adds as the star plays on (credits for deliveries, hydrogen from mining) does not reach it.
/// None when the client is in no star. Made, ticked and read on the client's thread; it lasts while the client does.
/// Throws as Client::ReadStar does.
std::unique_ptr<Client> Forecast(const Client &client);
/// Whether `client` is a forecast.
bool IsForecast(const Client &client);
///@}

/// @name Playing on
///@{
/// The forecast's star played on by `ticks` of its own logic, the orders scheduled for them run. `step`, when given, is
/// called after each tick with the ticks played so far, and stops there by returning false.
Outcome Tick(Client &forecast, int ticks, const std::function<bool(int)> &step = {});
/// The forecast's star played on through `seconds` away, as the game catches a star up when the player logs in
/// (LogicSolarSystem.FastForwardSystem): what runs out while away (scans, research, travel) finishes, and the counter
/// rolls as it would have.
Outcome PlayTimeAway(Client &forecast, int seconds);
/// The forecast's counter rolled `rolls` times now, as the star rolls it: what is revealed or generated next is drawn
/// from its value then.
Outcome RollCounter(Client &forecast, int rolls);
/// The scan of sector (q, r) by the player's building `scanner` finished now on the forecast's star, as its count
/// running out does: the sector is revealed from the counter's value now. NotFound for no building that scans sectors.
Outcome RevealSector(Client &forecast, int scanner, int q, int r);
///@}

/// @name The star
///@{
/// A new building of type `type` (as the building tables name it, such as "WarpLaneHub"), the forecast's player's, at
/// `at`, finished: as a purchase makes it, built at once, with none of the purchase's checks or costs. `building`, when
/// given, is set to its object id. NotFound for no such building type.
Outcome PlaceBuilding(Client &forecast, const std::string &type, views::Point at, int *building = nullptr);
///@}

/// @name The player
///@{
/// The forecast's player has `credits` stored, past its storage if more.
Outcome SetCredits(Client &forecast, int credits);
/// `credits` added to the forecast's player as income is, up to its storage: for what the server pays, such as
/// collected research.
Outcome AddCredits(Client &forecast, int credits);
/// The forecast's player has `hydrogen` stored.
Outcome SetHydrogen(Client &forecast, int hydrogen);
/// The forecast's player's saved design at `design` (its index, as DesignView::Index gives it) deleted, as the server
/// deletes it when the design library's delete asks: the designs after it move up one. NotFound for no design there.
Outcome RemoveDesign(Client &forecast, int design);
///@}

/// @name Shipments and artifacts
/// A holder is a planet or station (its shipments waiting) or a ship (its cargo), by object id; a shipment is named by
/// its id, as ShipmentView::Id gives it. NotFound for no such holder or shipment.
///@{
/// A new shipment for AddShipment.
struct NewShipment {
    int Id = 0;           ///< its shipment id, not one the star uses already
    int Destination = 0;  ///< the object it is bound for
    int Reward = 0;       ///< credits on delivery
};
/// `shipment` put at the end of `holder`'s shipments. Refused for an id the holder holds already.
Outcome AddShipment(Client &forecast, int holder, const NewShipment &shipment);
/// Shipment `shipment` taken out of `holder`'s shipments.
Outcome RemoveShipment(Client &forecast, int holder, int shipment);
/// Shipment `shipment` moved from `from`'s shipments to the end of `to`'s, as it is.
Outcome MoveShipment(Client &forecast, int from, int to, int shipment);
/// Shipment `shipment` in `holder` bound for `destination`.
Outcome SetShipmentDestination(Client &forecast, int holder, int shipment, int destination);
/// Shipment `shipment` taken out of `holder`'s shipments and kept by the forecast, out of the star, until
/// LandShipment puts it back: as another player's transport takes one away for a while. Refused when the forecast
/// keeps one with that id already.
Outcome SetShipmentAside(Client &forecast, int holder, int shipment);
/// The shipment set aside with id `shipment` put, as it was, at the end of `holder`'s shipments: as another player's
/// transport drops one. NotFound for none set aside with that id; Refused for an id the holder holds already.
Outcome LandShipment(Client &forecast, int shipment, int holder);
/// The artifact shipment `shipment` in `holder` carries made of `level` (from 0; 0 makes it a strategic artifact's
/// level) and taking `slots` of a hold. Refused for a shipment that carries no artifact.
Outcome SetArtifact(Client &forecast, int holder, int shipment, int level, int slots);
/// The last artifact waiting at research station `station`, one not under research, taken out of its queue, which
/// frees a place in it. NotFound for no research station; Refused when none waits.
Outcome RemoveWaitingArtifact(Client &forecast, int station);
///@}

}  // namespace hslabs::sim
