// Views: read-only snapshots of what the client knows of a star, for a program to decide what to do. Each is plain
// data, copied out of the game's objects on the client's thread, holding nothing of the game's: it stays valid after
// the star ticks on, and says what it was at its tick (`Subtick`). Reading sends nothing and changes nothing.
//
// What a player may do now is the game's own answer, as the actions get it: a module's readiness is the check its
// button makes (actions::CheckModule), a ship's route includes the orders in flight as the move helper predicts it.
#pragma once

#include <hslabs/unstable/game.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace hslabs::views {

/// A position in the star, in the game's units.
struct Point {
    int X = 0;  ///< across
    int Y = 0;  ///< up
};

/// The game's star types (LogicSolarSystem.GetStarType).
enum class StarType { Other = -1, Yellow = 0, Red = 1, White = 2, Blue = 3, Corporation = 4 };

/// A shipment or artifact, as the trade dialog and the artifact dialog list it.
struct ShipmentView {
    int Id = 0;                        ///< its shipment id (ShipmentUid)
    int Destination = 0;               ///< the object it is bound for; -1 for none, as an artifact's
    int Reward = 0;                    ///< the credits it pays on delivery
    int Slots = 0;                     ///< the hold it takes (GetSlotsUsed)
    bool Relic = false;                ///< a relic
    std::optional<int> ArtifactLevel;  ///< an artifact's level, from 0; none for a plain shipment or a relic
    int64_t PickupRestrictedTo = 0;    ///< the player only who may pick it up, or 0 for anyone
};

/// An artifact in a building's storage, at its position there.
struct StoredArtifactView {
    int Position = 0;       ///< its place in the storage's list, as the storage actions take it
    ShipmentView Artifact;  ///< the artifact
    bool Locked = false;    ///< locked against pickup (DisablePickup)
};

/// A module fitted to a ship.
struct ModuleView {
    std::string Type;       ///< the module's data name, such as "Miner"
    int Slot = 0;           ///< its place among the ship's module slots
    int Level = 0;          ///< from 0 (ZeroBasedUpgradeLevel)
    int CooldownTicks = 0;  ///< ActivateCooldownTimer
    int ActiveTicks = 0;    ///< ActiveEffectTimer
    /// For the viewing player's own ships: the module's button now, before a target is picked.
    bool Ready = false;
    std::string NotReady;                   ///< why not, in the game's words when it has them
    std::optional<std::string> NotReadyId;  ///< the game's text id for why not (TID_...), when it gives one
};

/// A point of a ship's route.
struct WaypointView {
    int ObjectId = -1;  ///< the object it ends at, or -1 for a point in space
    Point Position;     ///< where it is
};

/// A ship of the star.
struct ShipView {
    int Id = 0;                       ///< its object id in the star, as the actions take it
    int64_t Owner = 0;                ///< the player it belongs to
    std::string Type;                 ///< its data name, such as "Transport"
    int Level = 0;                    ///< ShipUpgradeLevel
    bool Drone = false;               ///< a drone rather than a ship of the player's fleet
    Point Position;                   ///< where it is now
    int HP = 0;                       ///< its hull now
    int MaxHP = 0;                    ///< its hull when whole
    int DockedAt = -1;                ///< the object it is docked at, or -1
    bool Travelling = false;          ///< on its way along its route
    bool PreparingToDepart = false;   ///< waiting to depart (a Red Star's depart later, or loading)
    std::vector<WaypointView> Route;  ///< with the orders in flight, as the move helper predicts it
    std::vector<ShipmentView> Cargo;  ///< m_lstCarriedJobs
    std::vector<ModuleView> Modules;  ///< its modules, by slot
};

/// A planet, moon, station, building or other object of the star that is not a ship.
struct ObjectView {
    int Id = 0;                                              ///< its object id in the star, as the actions take it
    int64_t Owner = 0;                                       ///< the player it belongs to, or 0
    std::string Class;                                       ///< the game's class, such as "LogicPlanet"
    std::optional<std::string> Type;                         ///< its data name, when it has one
    Point Position;                                          ///< where it is
    std::vector<ShipmentView> Shipments;                     ///< offered there (m_lstTradeJobs)
    std::optional<std::vector<StoredArtifactView>> Storage;  ///< for a building that stores artifacts
};

/// A star as the client knows it at one tick.
struct StarView {
    int64_t Id = 0;                   ///< the star's id
    StarType Type = StarType::Other;  ///< its kind
    int64_t Owner = 0;                ///< the player who owns it, or 0
    int Subtick = 0;                  ///< the star's clock when read (m_currentSubtick)
    std::vector<ShipView> Ships;      ///< its ships, every player's
    std::vector<ObjectView> Objects;  ///< everything else in it
};

/// The player logged in.
struct PlayerView {
    int64_t Id = 0;        ///< the player's id, as owners give it
    int64_t HomeStar = 0;  ///< the player's own star, where the game starts them
    int Credits = 0;       ///< credits now
    int HydrogenFP3 = 0;   ///< hydrogen now, in thousandths
};

/// The star as the client knows it, read for `player`: the readiness of modules is given for the player's own ships.
StarView ReadStar(game::Object *system, game::Object *player);

/// One ship of the star, or none when it has no ship of that id.
std::optional<ShipView> ReadShip(game::Object *system, game::Object *player, int shipId);

PlayerView ReadPlayer(game::Object *player);

}  // namespace hslabs::views
