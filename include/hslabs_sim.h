/* The C API's local simulation: forecasts, copies of the star a client is in and of its player, that the library
 * plays on and changes on this machine alone. hslabs/sim.hpp in C.
 *
 * Nothing here talks to the game's server, and nothing here touches the client a forecast was made from: a forecast
 * has its own star and its own player, and every call but hslabs_sim_open_forecast refuses a client that is not one
 * (HSLABS_REFUSED). Use it to see what orders would do before giving them, to plan from a counter or a finish, and to
 * set up the state a test needs. The changes (credits, hydrogen, shipments, artifacts, time away) are ones only the
 * server makes of a real star; on a forecast they stand in for it.
 *
 * Each call returns its result and, when `outcome` is not null, fills it in. A holder is a planet or station (its
 * shipments waiting) or a ship (its cargo), by object id; a shipment is named by its id, as hslabs_shipment's id gives
 * it. HSLABS_NOT_FOUND for no such holder or shipment. */
#ifndef HSLABS_SIM_H
#define HSLABS_SIM_H

#include "hslabs.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Forecasts ---- */

/** Opens a forecast: a client on copies of the star `client` is in now and of its player, played on by the star's own
 * logic. Every action and view works on it: an action's order goes into the copy as the server would take it (the
 * client's checks, the server's preparation, then the copy's next tick), never to the server: HSLABS_SENT says it was
 * scheduled, and HSLABS_REFUSED, with the game's reason, that the server would refuse it. The client's records of
 * orders in flight are of the client's star and play no part. A forecast does not connect or visit. Its player stays
 * as it was made unless changed here: what the server adds as the star plays on (credits for deliveries, hydrogen from
 * mining) does not reach it. Made, ticked and read on the client's thread; close it with hslabs_close_client before the
 * client. *forecast is null unless the result is HSLABS_OK; HSLABS_NO_STAR when the client is in no star. */
hslabs_result hslabs_sim_open_forecast(hslabs_client *client, hslabs_client **forecast);
/** Whether the client is a forecast. */
int hslabs_sim_is_forecast(hslabs_client *client);

/* ---- Playing on ---- */

/** Plays the forecast's star on by `ticks` of its own logic, the orders scheduled for them run. `step`, when not null,
 * is called after each tick with `context` and the ticks played so far, and stops there by returning 0. */
hslabs_result hslabs_sim_tick(hslabs_client *forecast, int ticks, int (*step)(void *context, int ticks),
                              void *context, hslabs_outcome *outcome);
/** Plays the forecast's star on through `seconds` away, as the game catches a star up when the player logs in
 * (LogicSolarSystem.FastForwardSystem): what runs out while away (scans, research, travel) finishes, and the counter
 * rolls as it would have. */
hslabs_result hslabs_sim_play_time_away(hslabs_client *forecast, int seconds, hslabs_outcome *outcome);
/** Rolls the forecast's counter `rolls` times now, as the star rolls it: what is revealed or generated next is drawn
 * from its value then. */
hslabs_result hslabs_sim_roll_counter(hslabs_client *forecast, int rolls, hslabs_outcome *outcome);
/** Finishes now, on the forecast's star, the scan of sector (q, r) by the player's building `scanner`, as its count
 * running out does: the sector is revealed from the counter's value now. HSLABS_NOT_FOUND for no building that scans
 * sectors. */
hslabs_result hslabs_sim_reveal_sector(hslabs_client *forecast, int scanner, int q, int r, hslabs_outcome *outcome);

/* ---- The star ---- */

/** Puts a new building of type `type` (as the building tables name it, such as "WarpLaneHub"), the forecast's
 * player's, at (`x`, `y`), finished: as a purchase makes it, built at once, with none of the purchase's checks or
 * costs. `building`, when not null, is set to its object id. HSLABS_NOT_FOUND for no such building type. */
hslabs_result hslabs_sim_place_building(hslabs_client *forecast, const char *type, int x, int y, int *building,
                                        hslabs_outcome *outcome);

/* ---- The player ---- */

/** The forecast's player has `credits` stored, past its storage if more. */
hslabs_result hslabs_sim_set_credits(hslabs_client *forecast, int credits, hslabs_outcome *outcome);
/** Adds `credits` to the forecast's player as income is, up to its storage: for what the server pays, such as
 * collected research. */
hslabs_result hslabs_sim_add_credits(hslabs_client *forecast, int credits, hslabs_outcome *outcome);
/** The forecast's player has `hydrogen` stored. */
hslabs_result hslabs_sim_set_hydrogen(hslabs_client *forecast, int hydrogen, hslabs_outcome *outcome);

/** Deletes the forecast's player's saved design at `design` (its index, as hslabs_design.index gives it), as the
 * server deletes it when the design library's delete asks: the designs after it move up one. HSLABS_NOT_FOUND for no
 * design there. */
hslabs_result hslabs_sim_remove_design(hslabs_client *forecast, int design, hslabs_outcome *outcome);

/* ---- Shipments and artifacts ---- */

/** Puts a new shipment, with id `shipment` (not one the star uses already), bound for `destination` and paying
 * `reward` credits, at the end of `holder`'s shipments. HSLABS_REFUSED for an id the holder holds already. */
hslabs_result hslabs_sim_add_shipment(hslabs_client *forecast, int holder, int shipment, int destination, int reward,
                                      hslabs_outcome *outcome);
/** Takes shipment `shipment` out of `holder`'s shipments. */
hslabs_result hslabs_sim_remove_shipment(hslabs_client *forecast, int holder, int shipment, hslabs_outcome *outcome);
/** Moves shipment `shipment` from `from`'s shipments to the end of `to`'s, as it is. */
hslabs_result hslabs_sim_move_shipment(hslabs_client *forecast, int from, int to, int shipment,
                                       hslabs_outcome *outcome);
/** Takes shipment `shipment` out of `holder`'s shipments and keeps it, out of the star, until
 * hslabs_sim_land_shipment puts it back: as another player's transport takes one away for a while. HSLABS_REFUSED
 * when the forecast keeps one with that id already. */
hslabs_result hslabs_sim_set_shipment_aside(hslabs_client *forecast, int holder, int shipment, hslabs_outcome *outcome);
/** Puts the shipment set aside with id `shipment`, as it was, at the end of `holder`'s shipments: as another player's
 * transport drops one. HSLABS_NOT_FOUND for none set aside with that id; HSLABS_REFUSED for an id the holder holds
 * already. */
hslabs_result hslabs_sim_land_shipment(hslabs_client *forecast, int shipment, int holder, hslabs_outcome *outcome);
/** Binds shipment `shipment` in `holder` for `destination`. */
hslabs_result hslabs_sim_set_shipment_destination(hslabs_client *forecast, int holder, int shipment, int destination,
                                                  hslabs_outcome *outcome);
/** Makes the artifact shipment `shipment` in `holder` carries of `level` (from 0; 0 is a strategic artifact's level)
 * and taking `slots` of a hold. HSLABS_REFUSED for a shipment that carries no artifact. */
hslabs_result hslabs_sim_set_artifact(hslabs_client *forecast, int holder, int shipment, int level, int slots,
                                      hslabs_outcome *outcome);
/** Takes the last artifact waiting at research station `station`, one not under research, out of its queue, which
 * frees a place in it. HSLABS_NOT_FOUND for no research station; HSLABS_REFUSED when none waits. */
hslabs_result hslabs_sim_remove_waiting_artifact(hslabs_client *forecast, int station, hslabs_outcome *outcome);

#ifdef __cplusplus
}
#endif

#endif /* HSLABS_SIM_H */
