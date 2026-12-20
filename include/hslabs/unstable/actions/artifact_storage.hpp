// The artifact dialog of a building that stores artifacts (ArtifactStorageDialog), as a player uses it:
// - at a Quantum Star gate, loading and unloading one artifact a time with the first of the player's transports
//   docked at the gate (GetOwnDockedTransport);
// - at an Artifact Storage Station in a Yellow Star, the same with the docked transport the player picks among their
//   own (the dialog's previous and next buttons), and in the player's own star, depositing hydrogen for Quantum
//   Transfer and turning it on or off;
// - in the storage the player manages (their Quantum Star gate, or their own station), dragging one stored artifact
//   onto another to swap their places, and the artifact's popup buttons that lock it against pickup or allow it again.
// A load or unload is not offered while the dialog's last one has yet to run (m_opInProgress). The game builds and
// checks each order. The deposit's confirmations (the amount, the hydrogen spent) send nothing and are the UI's alone:
// calling the action is the player's go-ahead.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>

#include <optional>
#include <string>

namespace hslabs::unstable::actions {

/// The order the dialog would send, or why it would send none.
struct PlannedStorageOrder {
    game::Handle Command;                 ///< empty when refused
    game::Ref Transport;                  ///< for a load or unload: the transport loaded or unloaded
    int HydrogenFP3 = 0;                  ///< for a deposit: the hydrogen deposited
    std::string Refusal;                  ///< why there is no order, in the game's words when it has them
    std::optional<std::string> ReasonId;  ///< the game's text id for the refusal (TID_...), when it gives one

    /// Whether there is an order to send.

    explicit operator bool() const { return Command.Get() != nullptr; }
};

/// The player's transports docked at the building, as the dialog lists them (FindOwnDockedTransports).
game::Refs DockedTransports(game::Object *player, game::Object *storage);

/// Whether the building is an Artifact Storage Station, whose dialog lets the player pick the transport and deposit.
bool IsArtifactStation(game::Object *storage);

/// Plans loading the artifact (its shipment id) from the building's storage onto a transport docked there, sending
/// nothing. `transport`: at a station, one of the player's docked transports (null for the first); at a gate, null or
/// the first, the only one the gate's dialog uses (LogicCommandLoadOrUnloadQSArtifact).
PlannedStorageOrder PlanLoadArtifact(game::Object *player, game::Object *storage, int artifact,
                                     game::Object *transport = nullptr);

/// Plans unloading the artifact (its shipment id) from a transport docked at the building into its storage, sending
/// nothing; `transport` as for a load.
PlannedStorageOrder PlanUnloadArtifact(game::Object *player, game::Object *storage, int artifact,
                                       game::Object *transport = nullptr);

/// Plans depositing hydrogen at the player's own station for Quantum Transfer, the amount the dialog offers
/// (GetNextDepositAmount): the transfer cost of the highest level artifact stored, at most what the station still
/// takes and one full hydrogen storage (LogicCommandDepositArtifactTransferHydrogen).
PlannedStorageOrder PlanDepositTransferHydrogen(game::Object *player, game::Object *station);

/// Plans turning the player's own station's Quantum Transfer on or off, the dialog's switch
/// (LogicCommandSetArtifactAutoTransfer). Refused when it is so already, as the switch would turn it the other way.
PlannedStorageOrder PlanSetQuantumTransfer(game::Object *player, game::Object *station, bool enabled);

/// Plans swapping the places of two artifacts (their shipment ids) stored in the storage the player manages, as
/// dragging one onto the other does (LogicCommandSwapStorageItems). The order names no building: the game swaps them in
/// the storage it finds for the player (LogicArtifactStorageComponent.GetStorageManagedByPlayer), so any other storage
/// is refused.
PlannedStorageOrder PlanSwapStoredArtifacts(game::Object *player, game::Object *storage, int artifact, int other);

/// Plans locking an artifact (its shipment id) stored in the storage the player manages against pickup, or allowing
/// pickup again, the artifact popup's Disable Pickup and Allow Pickup (LogicCommandSetStorageItemLocked). Refused when
/// it is so already, as the popup offers only the other.
PlannedStorageOrder PlanLockStoredArtifact(game::Object *player, game::Object *storage, int artifact, bool locked);

/// A storage order planned and, when the game's checks took it, sent.
struct StorageOrderResult {
    PlannedStorageOrder Plan;  ///< the order as planned, or why there is none
    bool Sent = false;  ///< the client took the order (ClientApplication.SendClientCommand) and sent it to the server
};

/// Sends a planned order through the client's own checks, as the dialog sends it.
StorageOrderResult SendStorageOrder(game::Object *app, PlannedStorageOrder plan);

}  // namespace hslabs::unstable::actions
