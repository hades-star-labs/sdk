// The Shipment Relay's teleport, as a player gives it in the game's UI: the relay's activate button
// (HUDButtonManager.OnActivateRelayButtonClicked), a sector picked, then the relay dialog with its bonus level
// (ConfirmActivateRelayDialog.DoActivateRelay) and its hydrogen confirmation.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

namespace hslabs::unstable::actions {

/// Plans teleporting the shipments in the sector (q, r) of the player's star with the player's Shipment Relay, at the
/// bonus level `level` (0 to the relay's own level; -1 for the relay's own level, the dialog's first choice), for the
/// hydrogen the game asks per shipment. Refused as the pick refuses: no relay of the player's in the star, a sector
/// still teleporting, one with no shipments to teleport (TID_ERR_SECTOR_NO_SHIPMENTS); a level the dialog does not
/// offer; by the game's check; and when hydrogen is short (the UI offers to buy it). Sends nothing.
PlannedOrder PlanActivateShipmentRelay(game::Object *player, game::Object *system, int q, int r, int level);

}  // namespace hslabs::unstable::actions
