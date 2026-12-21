// The readers of the views (hslabs/views.hpp): each copies out what the client knows at one tick, from the
// runtime's objects.
#pragma once

#include <hslabs/unstable/tier.hpp>
#include <hslabs/unstable/game.hpp>
#include <hslabs/views.hpp>

#include <optional>

namespace hslabs::views {

/// The star as the client knows it, read for `player`: the readiness of modules is given for the player's own ships.
StarView ReadStar(unstable::game::Object *system, unstable::game::Object *player);

/// One ship of the star, or none when it has no ship of that id.
std::optional<ShipView> ReadShip(unstable::game::Object *system, unstable::game::Object *player, int shipId);

PlayerView ReadPlayer(unstable::game::Object *player);
/// The player's saved designs, in the library's order.
std::vector<DesignView> ReadDesigns(unstable::game::Object *player);

}  // namespace hslabs::views
