// Changing the look of a planet or of the star, as the customise screen's apply button does
// (CustomizeUI.OnApplyPressed): a look already unlocked is free, another costs crystals.
#pragma once

#include <hslabs/unstable/tier.hpp>
#include <hslabs/unstable/actions/order.hpp>
#include <hslabs/unstable/game.hpp>

namespace hslabs::unstable::actions {

/// Plans giving a planet of the player's the look `appearance` (an index into its type's looks), as the customise
/// screen's apply button does, for the crystals the game asks (none for a look unlocked). Refused where the screen
/// shows no apply button (the look it has, or one out of range), by the game's check (a planet of the player's in
/// their own Yellow Star), and when crystals are short (the UI offers to buy them). Sends nothing.
PlannedOrder PlanCustomizePlanet(game::Object *player, game::Object *system, game::Object *planet, int appearance);

/// Plans giving the player's star the look `appearance` (an index into the Yellow Star's looks), as the customise
/// screen's apply button does; its own look again is free and puts it back from a Platinum look. Refused as the
/// screen refuses (the look it has, unless a Platinum look shows; one out of range; a Platinum look, which is a
/// subscription's and no order), by the game's check, and when crystals are short. Sends nothing.
PlannedOrder PlanCustomizeStar(game::Object *player, game::Object *system, int appearance);

}  // namespace hslabs::unstable::actions
