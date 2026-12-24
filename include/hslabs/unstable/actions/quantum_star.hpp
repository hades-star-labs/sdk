// The Quantum Star's own orders, as a member of its corporation gives them: rush its dark reveal by hours (the status
// page's rush buttons and the star's radial button, HUDButtonManager.OnRushQSDarkTimerClicked) and refresh a ship
// docked at the player's gate in a flare-up (the ship's radial button, HUDButtonManager.OnRefreshQSShipClicked).
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

namespace hslabs::unstable::actions {

/// Plans rushing the Quantum Star's dark reveal by `hours` (1, 8 or 24, the status page's buttons), for the crystals
/// the game asks. Refused as the page refuses: not the player's corporation's Quantum Star, in a flare-up, hours the
/// star cannot be rushed by (CanRushForHours); as the click refuses: no gate of the player's in the star; by the
/// game's check; and when crystals are short (the UI offers to buy them). Sends nothing.
PlannedOrder PlanRushQuantumStarReveal(game::Object *player, game::Object *system, int hours);

/// Plans refreshing a ship of the player's in the Quantum Star (its hull and its modules used there), as its radial
/// button does in a flare-up, for the hydrogen a jump there costs. Refused where the button is missing (no flare-up,
/// a drone, a ship travelling, preparing to depart or about to jump, one the player cannot control), as the click
/// refuses (nothing to refresh; not docked at the player's gate), and by the game's check. Sends nothing.
PlannedOrder PlanRefreshQuantumStarShip(game::Object *player, game::Object *system, game::Object *ship);

}  // namespace hslabs::unstable::actions
