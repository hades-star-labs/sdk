// What the views and the client read of Shipment Drones and the hex grid: a ship's drone bay, the sector at a point,
// the sectors a drone reaches, and a ship's hold in a saved design.
#pragma once

#include <hslabs/unstable/game.hpp>
#include <hslabs/views.hpp>

#include <optional>
#include <utility>
#include <vector>

namespace hslabs::views::details {

// The drone bay of a ship and, for a drone, where it was launched from. player: the viewing player, for the payout
// of the player's own ships; null for none.
void AddDroneBay(unstable::game::Object *system, unstable::game::Object *player, unstable::game::Object *ship,
                 ShipView &view);
std::optional<std::pair<int, int>> SectorAt(unstable::game::Object *system, Point position);
std::optional<std::vector<std::pair<int, int>>> DroneSectors(unstable::game::Object *system, int q, int r);
int DesignHold(unstable::game::Object *player, unstable::game::Object *ship, unstable::game::Object *design);

}  // namespace hslabs::views::details
