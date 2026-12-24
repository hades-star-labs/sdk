// A star rebuilt from the messages the client received for it, and played on by the game's own logic in the process:
// nothing reaches a server. A program that keeps the messages a message listener gives (SetMessageListener) can
// rebuild what happened in a star from them: the star's snapshot as the client got it on arriving, then each order the
// server confirmed for its ticks, the client's checksums telling whether the rebuild still agrees with the client.
//
// Needs the runtime started (Client::Start) and runs on its thread, as everything else does; no client need be open.
#pragma once

#include <hslabs/views.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace hslabs {

/// A star's replay as RecordReplay records it: the star it is of, its clock (seconds since recording began) and the
/// replay itself, as JSON in the replay format of the game's C# capture tool (unstable/replay_recorder.hpp).
struct Replay {
    int64_t Star = 0;  ///< the star it is of
    double Clock = 0;  ///< seconds since recording began
    std::string Json;  ///< the replay, in the capture tool's replay format
};

/// A fast-forward of a star as the client makes it on arriving, the star sent being as it was saved: the star, when it
/// arrived (Unix milliseconds, the program's clock; 0 for a rebuilt star's, whose arrival the recording gives), the
/// seconds and steps fast-forwarded, and the star at the save, after a step at most every five minutes of the star's
/// time, and at the arrival, each with the seconds into the fast-forward it is at.
struct FastForward {
    /// The star at one point of the fast-forward.
    struct State {
        int SecondsIn = 0;     ///< the seconds into the fast-forward it is at
        views::StarView Star;  ///< the star then, read for its owner
    };
    int64_t Star = 0;           ///< the star
    int64_t ArrivedMs = 0;      ///< when it arrived, Unix milliseconds; 0 for a rebuilt star's
    int Seconds = 0;            ///< the seconds fast-forwarded
    int Steps = 0;              ///< the steps the game took
    std::vector<State> States;  ///< the star at the save, after the steps and at the arrival
};

/// What a message says, as far as a rebuild needs it (ReadRecordedMessage).
struct RecordedMessage {
    /// The messages a rebuild reads.
    enum class Kinds {
        Unreadable,       ///< too short, or cut short: the game's decoder would read past its end
        Unknown,          ///< of a type the game does not make
        Other,            ///< a message a rebuild does not use
        StarData,         ///< a star's snapshot, as the client gets it on arriving (LogicMessageSolarSystemData)
        PlayerUpdate,     ///< the player's whole record (LogicMessageFullPlayerUpdate)
        ScheduledOrders,  ///< orders the server confirmed for a star's ticks (LogicMessageScheduleCommands)
        /// the orders a corporation's players set ahead for a White Star's later ticks, as the server gives them to a
        /// member (LogicMessageFutureCommandsForAllianceResponse)
        HeldOrders,
        ClientTurn,  ///< the client's checksum of a star at a tick, which the client sends
                     ///< (LogicMessageValidateClientTurn)
        Checkpoint,  ///< the server's checkpoint of a star at a tick (LogicMessageCheckpoint)
    };
    Kinds Kind = Kinds::Unreadable;  ///< what it is
    int Type = -1;                   ///< its type, the bytes' first two; -1 for fewer than two bytes
    std::string Name;                ///< its class, such as "LogicMessageCheckpoint"; "unknown" for an Unknown type
    int64_t Star = 0;                ///< StarData, ScheduledOrders, ClientTurn, Checkpoint: the star
    int64_t Player = 0;              ///< PlayerUpdate: the player
    int Subtick = 0;                 ///< StarData: the tick it starts at; ClientTurn, Checkpoint: the tick
    int Checksum = 0;                ///< ClientTurn: the client's checksum
    int Orders = 0;                  ///< StarData, ScheduledOrders, HeldOrders: how many orders it carries
    int FastForwardSeconds = 0;      ///< StarData: the seconds the client fast-forwards the star on arriving
};

/// What the bytes of a message say (a message's type then its body, as the message listener gives them). Needs the
/// runtime started; throws std::runtime_error on an error inside the library.
RecordedMessage ReadRecordedMessage(const std::vector<uint8_t> &bytes);

/// A recorded star's or player's message described as the game's C# capture tool exports it beside a recording.
struct RecordedExport {
    bool Star = false;              ///< a star's data (StarData); else the player's record (PlayerUpdate)
    std::vector<uint8_t> SaveData;  ///< for a star: its save data, decompressed as the client loads it
    /// The description, indented by two spaces as the capture tool writes it: for a star, every sector with its
    /// planets, moons, buildings, ships and their modules, Cerberus bases and wave; for the player, level, influence,
    /// economy, Red Star progress, research and ship design levels, with contact details left out.
    std::string Json;
};

/// Exports a recorded StarData or PlayerUpdate message, loaded as the client loads it; none for a message of another
/// kind. Needs the runtime started and the data tables loaded (a client open); throws std::runtime_error for one
/// that cannot be read.
std::optional<RecordedExport> ExportRecordedMessage(const std::vector<uint8_t> &bytes);

/// How a ship left a star.
enum class DepartureKind {
    Destroyed,   ///< destroyed in combat
    Expired,     ///< destroyed otherwise: a drone at the end of its lifetime
    JumpedAway,  ///< jumped to another star
    Disbanded,   ///< disbanded by its player
    Removed      ///< taken away by the star itself
};

/// A ship that left a star, as the game told it while it left.
struct ShipDeparture {
    int Ship = 0;                                ///< its object id
    int64_t Owner = 0;                           ///< its player; 0 for Cerberus
    std::string Type;                            ///< its data name, such as "Battleship"
    int Level = 0;                               ///< ShipUpgradeLevel, from 0
    bool Drone = false;                          ///< a drone
    int64_t LastDamager = 0;                     ///< the player the game credits; 0 for none
    DepartureKind How = DepartureKind::Removed;  ///< how it left
};

/// An order a corporation holds for a later tick of its White Star, as the server's answer to AskForHeldOrders gives
/// it: a move, jump or module use its players set ahead in the time machine.
struct HeldOrder {
    int Subtick = 0;      ///< the tick it runs at
    int64_t Player = 0;   ///< whose it is
    std::string Command;  ///< its type, such as "SetStaticObjectWaypoint"
    int Target = -1;      ///< the object it acts on, such as a moved ship's fleet; -1 for none
};

/// A star rebuilt from its snapshot and played on.
class RebuiltStar {
public:
    /// An order the star was to run at a tick (Due).
    struct Order {
        int Subtick = 0;                    ///< the tick it is for
        std::string Class;                  ///< its class, such as "LogicCommandActivateModule"
        int64_t Player = 0;                 ///< whose it is (m_playerId)
        std::optional<int> Ship;            ///< the ship it names (m_fleetId), when it names one
        std::optional<std::string> Module;  ///< the type of the ship's module it names (m_moduleId), when found
        bool Runs = false;                  ///< whether the star takes it (IsValidCommandForSolarSystem), checked now
    };

    /// A ship as the star has it now: what a rebuild follows each tick, read cheaply.
    struct Ship {
        int Id = 0;                         ///< its object id
        int64_t Owner = 0;                  ///< the player it belongs to; 0 for Cerberus
        std::string Type;                   ///< its data name, such as "Battleship"
        int Level = 0;                      ///< ShipUpgradeLevel, from 0
        int HP = 0;                         ///< its hull now
        int MaxHP = 0;                      ///< its hull when whole
        int64_t LastDamagedBy = 0;          ///< the player who damaged it last (LastDamagerPlayerId); 0 for none
        bool Jumping = false;               ///< a jump under way (JumpStatus set, or PendingJump)
        bool DestroyedPendingJump = false;  ///< destroyed, and jumping home as the game sends some destroyed ships
        bool Drone = false;                 ///< a drone
        int DroneLifetimeTicks = 0;         ///< for a drone: the ticks it has left
    };

    /// The star a StarData message sets up, set up as the client sets it up on arriving: its save loaded, at the
    /// message's tick, the owner's hydrogen the message carries, its time away fast-forwarded, a White Star caught up
    /// to the tick the message names with the orders held for it, and the orders the message carries scheduled. Throws
    /// std::invalid_argument for bytes that are not a readable StarData message, and std::runtime_error on an error
    /// inside the library.
    static std::unique_ptr<RebuiltStar> Load(const std::vector<uint8_t> &starData);
    /// As Load, and records the fast-forward of the star's time away as the load makes it, read for the star's owner:
    /// FastForwardOnLoad gives it.
    static std::unique_ptr<RebuiltStar> LoadRecordingFastForward(const std::vector<uint8_t> &starData);
    /// The fast-forward LoadRecordingFastForward recorded; none for a star loaded otherwise or with no time away.
    std::optional<FastForward> FastForwardOnLoad() const;
    ~RebuiltStar();
    RebuiltStar(const RebuiltStar &) = delete;
    RebuiltStar &operator=(const RebuiltStar &) = delete;

    int64_t Id() const;           ///< the star
    int Subtick() const;          ///< the tick it is at
    int Checksum() const;         ///< the client's checksum of it now (LogicSolarSystem.CalculateChecksum)
    static int TicksPerSecond();  ///< the game's ticks a second (LogicTime.CONST_TicksPerSecond)

    /// Schedules the orders a ScheduledOrders message for this star holds, each at its tick, as the client schedules
    /// them; those for ticks the star has passed are left out, as the server ran them before the snapshot. Gives how
    /// many it scheduled and the last tick one is for (the star's tick for none). Throws std::invalid_argument for
    /// bytes that are not a readable ScheduledOrders message.
    std::pair<int, int> Schedule(const std::vector<uint8_t> &scheduledOrders);
    /// Schedules the orders a HeldOrders message holds for this star's later ticks, as the server will run them: the
    /// corporation's own and no other's. Gives how many it scheduled and the last tick one is for (the star's tick
    /// for none). Throws std::invalid_argument for bytes that are not a readable HeldOrders message.
    std::pair<int, int> ScheduleHeld(const std::vector<uint8_t> &heldOrders);
    /// The orders Schedule scheduled for the next tick, in the order they came, each checked as the star checks it
    /// before it runs. Call it before Tick to know which the tick runs.
    std::vector<Order> Due() const;
    /// Plays the star on one tick of its own logic (LogicSolarSystem.Tick).
    void Tick();

    /// The ships in the star now, by id.
    std::vector<Ship> Ships() const;
    /// The name a player goes by in the star: "Cerberus" for 0, "player <id>" for one the star does not name.
    std::string PlayerName(int64_t player) const;
    /// The star in full, for no player (ReadStar's view, with nothing of a player's own).
    views::StarView Read() const;
    /// The corporation of a player in the star, as the star knows it; 0 for none; none for a player it does not know.
    std::optional<int64_t> PlayerCorporation(int64_t player) const;
    /// Records the ships that leave the star while on, as the game tells it while they leave; TakeDepartures gives
    /// them.
    void RecordDepartures(bool on);
    /// The ships that left the star since the last take, in the order they left.
    std::vector<ShipDeparture> TakeDepartures();
    /// Begins a replay of the star from its tick now, in the replay format of the game's C# capture tool, for a
    /// rebuild that plays it: `localPlayer` is the recording account's player, and `ourCorporation` its corporation,
    /// which marks each player as on its side or not in a star it has no ships in. A replay already begun is dropped.
    void RecordReplay(int64_t localPlayer, std::optional<int64_t> ourCorporation);
    /// For a replay begun: a frame of the star as it is, taken once a tick.
    void SampleReplay();
    /// For a replay begun: an order the server confirmed, before the tick it is for runs: its class (such as
    /// "LogicCommandActivateModule"), its player, the ship and the module type it names, and whether it ran.
    void NoteReplayOrder(const std::string &className, int64_t player, std::optional<int> ship,
                         std::optional<std::string> module, bool ran);
    /// For a replay begun: a ship gone, how (destroyed, jumped or expired), with the player who damaged it last (0:
    /// none).
    void NoteReplayLoss(int ship, int64_t lastDamagedBy, const std::string &how);
    /// The replay begun, ending it; none when none was begun.
    std::optional<Replay> EndReplay();
    /// The orders a HeldOrders message holds, as AskForHeldOrders's answer gives them. Throws std::invalid_argument
    /// for bytes that are not a readable HeldOrders message.
    static std::vector<HeldOrder> ReadHeldOrders(const std::vector<uint8_t> &heldOrders);

    /// The library's own state for this star.
    struct Impl;

private:
    explicit RebuiltStar(std::unique_ptr<Impl> impl);
    static std::unique_ptr<RebuiltStar> LoadStar(const std::vector<uint8_t> &starData, bool recordFastForward);
    std::unique_ptr<Impl> impl_;
    friend struct Impl;
};

}  // namespace hslabs
