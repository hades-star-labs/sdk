// The views' details of shipments, objects, ships, sectors and the player beyond their identity: what the star view's
// readers (star_views.cpp) add to each.
#pragma once

#include <hslabs/unstable/game.hpp>
#include <hslabs/views.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace hslabs::views::details {

void AddShipment(unstable::game::Object *item, ShipmentView &view);
// playerId: the viewing player, for an asteroid field's hydrogen; 0 for none.
void AddObject(unstable::game::Object *item, int64_t playerId, ObjectView &view);
void AddShip(unstable::game::Object *ship, ShipView &view);
void AddSector(unstable::game::Object *system, unstable::game::Object *sector, int64_t playerId, SectorView &view);
void AddPlayer(unstable::game::Object *player, PlayerView &view);
int LaneActivationSeconds();
std::vector<int64_t> PlayersWithAccess(unstable::game::Object *system);
std::vector<PlayerInfoView> Players(unstable::game::Object *system);
int RedStarScannerLevel(unstable::game::Object *system);
std::optional<QuantumStarView> Quantum(unstable::game::Object *system);
std::vector<LogEntryView> Log(unstable::game::Object *system);

}  // namespace hslabs::views::details
