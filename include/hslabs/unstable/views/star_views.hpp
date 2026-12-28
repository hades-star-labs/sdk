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
/// The star as ReadStar reads it for a player known only by id, such as a rebuilt star's owner: its static objects
/// and hexes for that player, and its ships for no player.
StarView ReadStarForPlayerId(unstable::game::Object *system, int64_t playerId);

/// One ship of the star, or none when it has no ship of that id.
std::optional<ShipView> ReadShip(unstable::game::Object *system, unstable::game::Object *player, int shipId);

PlayerView ReadPlayer(unstable::game::Object *player);
/// The player's saved designs, in the library's order.
std::vector<DesignView> ReadDesigns(unstable::game::Object *player);
/// One shipment, artifact or relic object, as the views give each.
ShipmentView ReadShipmentObject(unstable::game::Object *item);
/// One static object of a star (a planet, a building, a field...) as ReadStar reads each for `player`; with a null
/// `system`, its Sector is left out, and with a null `player`, an asteroid field's hydrogen is read for no player.
ObjectView ReadStaticObject(unstable::game::Object *system, unstable::game::Object *item,
                            unstable::game::Object *player = nullptr);
/// A warp lane hub's lane component, as ObjectView::Lane gives it.
WarpLaneView ReadWarpLane(unstable::game::Object *lane);
/// One ship object of a star, read for `player` as ReadStar reads each.
ShipView ReadShipObject(unstable::game::Object *ship, unstable::game::Object *player);
/// A sector's row of the sector table, as SectorView::Data gives it; none before it is revealed.
std::optional<SectorDataView> ReadSectorData(unstable::game::Object *sector);
/// The game's tables a plan reads.
TablesView ReadTables();
/// The rows of an object's info screen, as the client's info dialog lists them; none for no such object.
std::optional<std::vector<InfoRowView>> ReadInfo(unstable::game::Object *system, unstable::game::Object *player,
                                                 int object);
/// What buying a building of `type` costs `player` in the star now; none for no such building type.
std::optional<BuildingQuoteView> QuoteBuilding(unstable::game::Object *system, int64_t player, const std::string &type);

}  // namespace hslabs::views
