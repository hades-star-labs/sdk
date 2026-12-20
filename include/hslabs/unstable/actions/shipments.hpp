// Loading and unloading a shipment as a player does in the trade dialog of a planet or station where their transport
// is docked (TradeDialog.LoadJob, UnloadJob, pressed on a shipment's item), with the transport the dialog shows. The
// dialog lists and counts shipments through the client's record of orders in flight (trade_record), so a load never
// overfills the transport while an earlier one has yet to run. In a Red Star, an artifact loaded while another is
// still loading is queued (LogicCommandQueueArtifactForLoading); elsewhere the dialog waits for it. The dialog's Load
// All, Load Similar and Unload All buttons send several shipments in one order, taken in the order the dialog lists
// them. The game builds and checks each order.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>

#include <optional>
#include <string>
#include <vector>

namespace hslabs::unstable::actions {

/// The order the dialog would send, or why it would send none.
struct PlannedShipmentOrder {
    game::Handle Command;                 ///< empty when refused
    game::Ref Transport;                  ///< the ship that loads or unloads
    game::Ref Holder;                     ///< the object the shipment is taken from or left at
    game::Ref Shipment;                   ///< the shipment, or the first of them
    std::vector<game::Ref> Shipments;     ///< every shipment the order carries, in the order the dialog took them
    bool Queued = false;                  ///< an artifact queued for loading rather than loaded
    bool StartsLoadingTime = true;        ///< the dialog starts the shipment's loading time (one shipment's own button)
    std::string Refusal;                  ///< why there is no order, in the game's words when it has them
    std::optional<std::string> ReasonId;  ///< the game's text id for the refusal (TID_...), when it gives one

    /// Whether there is an order to send.

    explicit operator bool() const { return Command.Get() != nullptr; }
};

/// Plans loading the shipment (its id) onto the player's transport from the object the transport is docked at,
/// sending nothing.
PlannedShipmentOrder PlanLoadShipment(game::Object *player, game::Object *transport, int shipment);

/// Plans unloading the shipment (its id) from the player's transport onto the object it is docked at, sending nothing.
PlannedShipmentOrder PlanUnloadShipment(game::Object *player, game::Object *transport, int shipment);

/// How the player sorts the dialog's list of shipments offered (ClientSettingsManager.ShipmentSortMode); the game's
/// own comparer orders it (JobItemComparer). Artifacts come first, by level and module.
enum class ShipmentSort {
    DistanceAscending = 0,
    DistanceDescending = 1,
    RewardAscending = 2,
    RewardDescending = 3,
    NameAscending = 4,   ///< not yet: the names are the screen's
    NameDescending = 5,  ///< not yet
};

/// The shipments the dialog lists, in its order (TradeDialog.RefreshTradeItems): offered where the transport is docked,
/// sorted as the player sorts them, and aboard, the latest first (in a Red Star, the first first).
std::vector<game::Object *> OfferedInDialogOrder(game::Object *holder, ShipmentSort sort);
std::vector<game::Object *> AboardInDialogOrder(game::Object *transport);

/// Load All: every shipment offered, in the dialog's order, until the next does not fit (OnLoadAllClicked).
PlannedShipmentOrder PlanLoadAllShipments(game::Object *player, game::Object *transport, ShipmentSort sort);
/// Load Similar: the shipments offered bound where shipments aboard are bound, in the dialog's order, until the next
/// does not fit (OnLoadSimilarClicked).
PlannedShipmentOrder PlanLoadSimilarShipments(game::Object *player, game::Object *transport, ShipmentSort sort);
/// Unload All: the shipments aboard, in the dialog's order, as many as the holder has room for (OnUnloadAllClicked).
PlannedShipmentOrder PlanUnloadAllShipments(game::Object *player, game::Object *transport);

/// A shipment order planned and, when the game's checks took it, sent.
struct ShipmentOrderResult {
    PlannedShipmentOrder Plan;  ///< the order as planned, or why there is none
    bool Sent = false;  ///< the client took the order (ClientApplication.SendClientCommand) and sent it to the server
};

/// Sends a planned order through the client's own checks and, once sent, records it (RecordShipmentOrder).
ShipmentOrderResult SendShipmentOrder(game::Object *app, PlannedShipmentOrder plan);

/// What the dialog does once the client has sent the order: records it as in flight (trade_record) and, for one
/// shipment's own button, starts its loading time. For a program that sends the planned command itself.
void RecordShipmentOrder(const PlannedShipmentOrder &plan);

}  // namespace hslabs::unstable::actions
