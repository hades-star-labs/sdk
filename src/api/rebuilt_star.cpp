// A star rebuilt from its snapshot and played on (rebuilt_star.hpp): the client's own setting up of a star it arrives
// in (LogicMessageSolarSystemDataHandler), on a star of its own with a plain listener, as the server gives a star.
#include <hslabs/rebuilt_star.hpp>

#include "client_impl.hpp"
#include <hslabs/unstable/client/held_orders.hpp>
#include <hslabs/unstable/client/messages.hpp>
#include <hslabs/unstable/fights.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>
#include <hslabs/unstable/message_export.hpp>
#include <hslabs/unstable/rebuilt_star.hpp>
#include <hslabs/unstable/replay_recorder.hpp>
#include <hslabs/unstable/views/star_views.hpp>

#include <algorithm>
#include <stdexcept>

namespace hslabs {

namespace {

namespace game = unstable::game;
namespace names = unstable::names;
namespace objects = unstable::objects;
namespace messages = unstable::messages;
using game::Object;

const game::ClassName Message{"Logic", "Logic", "LogicMessage"};
const game::MethodName Unpackage{Message, "Unpackage", 1};
const game::ClassName MessageGenerator{"Logic", "Logic", "LogicMessageGenerator"};
const game::MethodName CreateMessage{MessageGenerator, "createMessageFromType", 1};
const game::ClassName BinaryReader{"mscorlib", "System.IO", "BinaryReader"};
const game::MethodName ReadUInt16{BinaryReader, "ReadUInt16", 0};

const game::ClassName SolarSystemData{"Logic", "Logic", "LogicMessageSolarSystemData"};
const game::FieldName SnapshotStar{SolarSystemData, "m_solarSystemId"};
const game::FieldName SnapshotBinary{SolarSystemData, "m_solarSystemBinaryCompressed"};
const game::FieldName SnapshotStartingSubtick{SolarSystemData, "m_startingSubtick"};
const game::FieldName SnapshotCallInit{SolarSystemData, "CallInitFunction"};
const game::FieldName SnapshotFastForward{SolarSystemData, "m_numSecondsToFastForward"};
const game::FieldName SnapshotInitialCommands{SolarSystemData, "m_lstInitialCommandsToSchedule"};
const game::FieldName SnapshotHydrogen{SolarSystemData, "OverrideInitialHydrogenAmount"};
const game::FieldName SnapshotCatchUp{SolarSystemData, "StartingSubtickForWSCatchup"};
const game::FieldName SnapshotFuture{SolarSystemData, "ScheduledFutureCommands"};
const game::ClassName ScheduleCommands{"Logic", "Logic", "LogicMessageScheduleCommands"};
const game::FieldName ScheduledStar{ScheduleCommands, "SolarSystemId"};
const game::FieldName ScheduledList{ScheduleCommands, "m_lstCommandsToSchedule"};
const game::ClassName ValidateClientTurn{"Logic", "Logic", "LogicMessageValidateClientTurn"};
const game::FieldName TurnStar{ValidateClientTurn, "SolarSystemID"};
const game::FieldName TurnSubtick{ValidateClientTurn, "m_lastSubtick"};
const game::FieldName TurnChecksum{ValidateClientTurn, "m_checksum"};
const game::ClassName Checkpoint{"Logic", "Logic", "LogicMessageCheckpoint"};
const game::FieldName CheckpointStar{Checkpoint, "StarID"};
const game::FieldName CheckpointSubtick{Checkpoint, "m_subtick"};
const game::ClassName FullPlayerUpdate{"Logic", "Logic", "LogicMessageFullPlayerUpdate"};
const game::FieldName FullPlayerId{FullPlayerUpdate, "m_playerId"};

const game::ClassName LogicCommandManager{"Logic", "Logic", "LogicCommandManager"};
const game::ClassName PendingCommand{LogicCommandManager, "PendingCommand"};
const game::FieldName PendingCmd{PendingCommand, "cmd"};
const game::FieldName PendingSubtick{PendingCommand, "subtick"};
const game::MethodName ScheduleCommand{LogicCommandManager, "ScheduleCommand", 2};
const game::MethodName GetCommandManager{names::LogicSolarSystem, "get_CommandManager", 0};

const game::ClassName Compression{"Logic", "Logic", "Compression"};
const game::MethodName Decompress{Compression, "Decompress", 2};
const game::ClassName ByteBuffer{"Logic", "FlatBuffers", "ByteBuffer"};
const game::MethodName NewByteBuffer{ByteBuffer, ".ctor", {"System.Byte[]"}};
const game::MethodName NewSolarSystem{names::LogicSolarSystem, ".ctor", {"System.Int64"}};
const game::MethodName LoadFromFB{names::LogicSolarSystem, "LoadFromFB", {"FlatBuffers.ByteBuffer"}};
const game::ClassName LogicSolarSystemListener{"Logic", "Logic", "LogicSolarSystemListener"};
const game::MethodName NewListener{LogicSolarSystemListener, ".ctor", 0};
const game::FieldName ListenerField{names::LogicSolarSystem, "Listener"};
const game::MethodName VisitWithSubtick{names::LogicSolarSystem, "VisitSolarSystemWithInitialSubTick", 1};
const game::MethodName OnInitialized{names::LogicSolarSystem, "OnInitialized", 0};
const game::FieldName OwnerHydrogen{names::LogicSolarSystem, "CurrentOwnerPlayerHydrogenAmount"};
const game::MethodName FastForwardSystem{names::LogicSolarSystem, "FastForwardSystem", 1};
const game::FieldName TickConfig{names::LogicSolarSystem, "m_tickConfig"};
const game::MethodName CatchUpToSubtick{names::LogicSolarSystem, "CatchUpToSubtick", 3};
const game::MethodName CalculateChecksum{names::LogicSolarSystem, "CalculateChecksum", 0};
const game::MethodName SystemTick{names::LogicSolarSystem, "Tick", 0};
const game::MethodName IsValidForSystem{names::LogicCommand, "IsValidCommandForSolarSystem", 2};
const game::FieldName CommandPlayer{names::LogicCommand, "m_playerId"};

const game::FieldName SortedShips{names::LogicSolarSystem, "SortedShips"};
const game::FieldName AllPlayers{names::LogicSolarSystem, "m_lstAllPlayersInThisSystem"};
const game::ClassName LogicPlayerInfo{"Logic", "Logic", "LogicPlayerInfo"};
const game::FieldName InfoPlayerName{LogicPlayerInfo, "PlayerName"};
const game::ClassName LogicCapitalShip{"Logic", "Logic", "LogicCapitalShip"};
const game::FieldName ShipUpgradeLevel{LogicCapitalShip, "ShipUpgradeLevel"};
const game::FieldName LastDamager{LogicCapitalShip, "LastDamagerPlayerId"};
const game::MethodName GetCurrentHP{LogicCapitalShip, "get_CurrentHP", 0};
const game::MethodName GetMaxHP{LogicCapitalShip, "get_MaxHP", 0};
const game::FieldName JumpStatus{LogicCapitalShip, "JumpStatus"};
const game::FieldName PendingJump{LogicCapitalShip, "PendingJump"};
const game::FieldName DestroyedPendingJump{LogicCapitalShip, "DestroyedPendingJump"};
const game::FieldName DroneLifetimeTicks{LogicCapitalShip, "m_droneLifetimeTicks"};

// A recording is best effort, so a message's bytes may be cut short (the recorder stopped mid-write). The game's
// decoder would read past their end and throw (on NativeAOT, stopping the process), so it reads them followed by zeros;
// a message it read past the real end of is cut short.
constexpr size_t UnpackPadding = 64 * 1024;

int ListSize(Object *list) { return list ? reinterpret_cast<game::List<Object *> *>(list)->size : 0; }

// The orders of a list of LogicCommandManager.PendingCommand, each with its tick.
std::vector<std::pair<int, game::Handle>> Pending(Object *list) {
    std::vector<std::pair<int, game::Handle>> commands;
    if (!list) return commands;
    for (Object *pending : objects::ListItems(reinterpret_cast<game::List<Object *> *>(list), "pending commands")) {
        commands.emplace_back(PendingSubtick.Read<int>(pending), game::Handle(PendingCmd.Read<Object *>(pending)));
    }
    return commands;
}

int HeldCount(Object *future) {
    int orders = 0;
    game::ForEachEntry<int32_t, Object *>(future, [&](int32_t, Object *list) { orders += ListSize(list); });
    return orders;
}

}  // namespace

namespace unstable::rebuilt {

Object *Unpack(const std::vector<uint8_t> &bytes) {
    if (bytes.size() < 2) return nullptr;
    Object *message = nullptr;
    try {
        message = game::RunStatic<Object *>(CreateMessage, messages::TypeOf(bytes));
    } catch (const game::GameException &) {
        return nullptr;
    }
    if (!message) return nullptr;
    std::vector<uint8_t> padded(bytes);
    padded.resize(bytes.size() + UnpackPadding, 0);
    Object *stream = nullptr;
    Object *reader = game::NewBinaryReader(padded, &stream);
    // The type, already read from the bytes, is skipped as the C# reader's ReadUInt16 skips it.
    game::CallVirtual<uint16_t>(reader, ReadUInt16);
    game::CallVirtual<void>(message, Unpackage, reader);
    if (game::StreamPosition(stream) > (int64_t)bytes.size()) return nullptr;
    return message;
}

}  // namespace unstable::rebuilt

RecordedMessage ReadRecordedMessage(const std::vector<uint8_t> &bytes) {
    RecordedMessage read;
    read.Type = messages::TypeOf(bytes);
    if (read.Type < 0) return read;
    read.Name = messages::NameOf(read.Type);
    if (read.Name == "unknown") {
        read.Kind = RecordedMessage::Kinds::Unknown;
        return read;
    }
    Object *message = unstable::rebuilt::Unpack(bytes);
    if (!message) return read;
    read.Kind = RecordedMessage::Kinds::Other;
    if (game::IsA(message, SolarSystemData)) {
        read.Kind = RecordedMessage::Kinds::StarData;
        read.Star = SnapshotStar.Read<int64_t>(message);
        read.Subtick = SnapshotStartingSubtick.Read<int>(message);
        read.Orders = ListSize(SnapshotInitialCommands.Read<Object *>(message));
        read.FastForwardSeconds = SnapshotFastForward.Read<int>(message);
    } else if (game::IsA(message, FullPlayerUpdate)) {
        read.Kind = RecordedMessage::Kinds::PlayerUpdate;
        read.Player = FullPlayerId.Read<int64_t>(message);
    } else if (game::IsA(message, ScheduleCommands)) {
        read.Kind = RecordedMessage::Kinds::ScheduledOrders;
        read.Star = ScheduledStar.Read<int64_t>(message);
        read.Orders = ListSize(ScheduledList.Read<Object *>(message));
    } else if (game::IsA(message, messages::FutureCommandsForAllianceResponse.Class())) {
        read.Kind = RecordedMessage::Kinds::HeldOrders;
        read.Orders = HeldCount(unstable::held_orders::Orders(message));
    } else if (game::IsA(message, ValidateClientTurn)) {
        read.Kind = RecordedMessage::Kinds::ClientTurn;
        read.Star = TurnStar.Read<int64_t>(message);
        read.Subtick = TurnSubtick.Read<int>(message);
        read.Checksum = TurnChecksum.Read<int>(message);
    } else if (game::IsA(message, Checkpoint)) {
        read.Kind = RecordedMessage::Kinds::Checkpoint;
        read.Star = CheckpointStar.Read<int64_t>(message);
        read.Subtick = CheckpointSubtick.Read<int>(message);
    }
    return read;
}

struct RebuiltStar::Impl {
    game::Handle System;
    // The ships that left while RecordDepartures was on.
    std::unique_ptr<unstable::fights::Departures> Departures;
    // The orders Schedule scheduled, in the order they came.
    std::vector<std::pair<int, game::Handle>> Scheduled;
    // The fast-forward LoadRecordingFastForward recorded.
    std::optional<FastForward> TimeAway;
    // The replay RecordReplay began.
    std::unique_ptr<unstable::replay::Recorder> Replay;

    static Object *SystemOf(const RebuiltStar &star) { return star.impl_->System.Get(); }
};

RebuiltStar::RebuiltStar(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
RebuiltStar::~RebuiltStar() = default;

std::unique_ptr<RebuiltStar> RebuiltStar::Load(const std::vector<uint8_t> &starData) {
    return LoadStar(starData, false);
}

std::unique_ptr<RebuiltStar> RebuiltStar::LoadRecordingFastForward(const std::vector<uint8_t> &starData) {
    return LoadStar(starData, true);
}

std::optional<FastForward> RebuiltStar::FastForwardOnLoad() const { return impl_->TimeAway; }

std::unique_ptr<RebuiltStar> RebuiltStar::LoadStar(const std::vector<uint8_t> &starData, bool recordFastForward) {
    Object *snapshot = unstable::rebuilt::Unpack(starData);
    if (!snapshot || !game::IsA(snapshot, SolarSystemData)) {
        throw std::invalid_argument("not a readable message of a star's snapshot");
    }
    game::Handle held(snapshot);
    game::ByteArray *saved = nullptr;
    game::RunStatic<void>(Decompress, SnapshotBinary.Read<game::ByteArray *>(snapshot), &saved);
    Object *system = names::LogicSolarSystem.Get().CreateNewInstance();
    auto impl = std::make_unique<Impl>();
    impl->System = game::Handle(system);
    game::Run<void>(NewSolarSystem, system, SnapshotStar.Read<int64_t>(snapshot));
    Object *listener = LogicSolarSystemListener.Get().CreateNewInstance();
    game::Run<void>(NewListener, listener);
    ListenerField.Write(system, listener);
    Object *buffer = ByteBuffer.Get().CreateNewInstance();
    game::Run<void>(NewByteBuffer, buffer, saved);
    game::Run<void>(LoadFromFB, system, buffer);
    int hydrogen = SnapshotHydrogen.Read<int>(snapshot);
    int fastForward = SnapshotFastForward.Read<int>(snapshot);
    game::Run<void>(VisitWithSubtick, system, SnapshotStartingSubtick.Read<int>(snapshot));
    if (SnapshotCallInit.Read<bool>(snapshot)) game::Run<void>(OnInitialized, system);
    // The star's checksum counts the owner's hydrogen, and the message can carry a newer figure than the save inside
    // it; the client applies it at this point.
    if (hydrogen != -1) OwnerHydrogen.Write<int>(system, hydrogen);
    if (fastForward > 0 && recordFastForward) {
        impl->TimeAway =
            detail::RecordFastForward(system, [&] { game::Run<void>(FastForwardSystem, system, fastForward); });
    } else if (fastForward > 0) {
        game::Run<void>(FastForwardSystem, system, fastForward);
    }
    if (TickConfig.Read<Object *>(system)) {
        game::Run<void>(CatchUpToSubtick, system, SnapshotCatchUp.Read<int>(snapshot),
                        SnapshotFuture.Read<Object *>(snapshot), static_cast<Object *>(nullptr));
    }
    Object *manager = game::Run<Object *>(GetCommandManager, system);
    for (const auto &[subtick, command] : Pending(SnapshotInitialCommands.Read<Object *>(snapshot))) {
        game::Run<void>(ScheduleCommand, manager, command.Get(), subtick);
    }
    return std::unique_ptr<RebuiltStar>(new RebuiltStar(std::move(impl)));
}

int64_t RebuiltStar::Id() const { return names::SolarSystemId.Read<int64_t>(impl_->System.Get()); }

int RebuiltStar::Subtick() const { return names::CurrentSubtick(impl_->System.Get()); }

int RebuiltStar::Checksum() const { return game::Run<int>(CalculateChecksum, impl_->System.Get()); }

int RebuiltStar::TicksPerSecond() {
    static const game::ClassName LogicTime{"Logic", "Logic", "LogicTime"};
    static const game::FieldName Constant{LogicTime, "CONST_TicksPerSecond"};
    static const int value = Constant.Constant<int>();
    return value;
}

std::pair<int, int> RebuiltStar::Schedule(const std::vector<uint8_t> &scheduledOrders) {
    Object *message = unstable::rebuilt::Unpack(scheduledOrders);
    if (!message || !game::IsA(message, ScheduleCommands)) {
        throw std::invalid_argument("not a readable message of scheduled orders");
    }
    Object *system = impl_->System.Get();
    Object *manager = game::Run<Object *>(GetCommandManager, system);
    int now = Subtick(), scheduled = 0, last = now;
    for (auto &[subtick, command] : Pending(ScheduledList.Read<Object *>(message))) {
        if (subtick <= now) continue;
        game::Run<void>(ScheduleCommand, manager, command.Get(), subtick);
        impl_->Scheduled.emplace_back(subtick, std::move(command));
        scheduled++;
        last = std::max(last, subtick);
    }
    return {scheduled, last};
}

std::pair<int, int> RebuiltStar::ScheduleHeld(const std::vector<uint8_t> &heldOrders) {
    Object *message = unstable::rebuilt::Unpack(heldOrders);
    if (!message || !game::IsA(message, messages::FutureCommandsForAllianceResponse.Class())) {
        throw std::invalid_argument("not a readable message of held orders");
    }
    game::Handle held(message);
    Object *manager = game::Run<Object *>(GetCommandManager, impl_->System.Get());
    int now = Subtick(), orders = 0, last = now;
    game::ForEachEntry<int32_t, Object *>(unstable::held_orders::Orders(message), [&](int32_t subtick, Object *list) {
        if (!list || subtick <= now) return;
        auto *each = reinterpret_cast<game::List<Object *> *>(list);
        for (int i = 0; i < each->size; i++) {
            if (!each->items->m_Items[i]) continue;
            game::Run<void>(ScheduleCommand, manager, each->items->m_Items[i], subtick);
            orders++;
            last = std::max(last, (int)subtick);
        }
    });
    return {orders, last};
}

std::vector<RebuiltStar::Order> RebuiltStar::Due() const {
    Object *system = impl_->System.Get();
    int next = Subtick() + 1;
    std::vector<Order> due;
    for (const auto &[subtick, held] : impl_->Scheduled) {
        if (subtick != next) continue;
        Object *command = held.Get();
        Order order;
        order.Subtick = subtick;
        std::string name = game::ClassOf(command);
        order.Class = name.substr(name.find_last_of('.') + 1);
        order.Player = CommandPlayer.Read<int64_t>(command);
        order.Ship = game::IntFieldOf(command, "m_fleetId");
        std::optional<int> moduleId = game::IntFieldOf(command, "m_moduleId");
        Object *ship = order.Ship ? objects::Ship(system, *order.Ship) : nullptr;
        Object *module = ship && moduleId ? objects::FindModule(ship, *moduleId) : nullptr;
        if (module) order.Module = objects::NameOfData(objects::ModuleData(module));
        order.Runs = game::CallVirtual<bool>(command, IsValidForSystem, system, order.Player);
        due.push_back(std::move(order));
    }
    return due;
}

void RebuiltStar::Tick() { game::Run<void>(SystemTick, impl_->System.Get()); }

std::vector<RebuiltStar::Ship> RebuiltStar::Ships() const { return detail::ShipStates(impl_->System.Get()); }

std::optional<RecordedExport> ExportRecordedMessage(const std::vector<uint8_t> &bytes) {
    RecordedMessage::Kinds kind = ReadRecordedMessage(bytes).Kind;
    if (kind != RecordedMessage::Kinds::StarData && kind != RecordedMessage::Kinds::PlayerUpdate) return std::nullopt;
    unstable::message_export::Exported exported = unstable::message_export::Export(bytes);
    return RecordedExport{exported.Star, std::move(exported.SaveData), exported.Description.dump(2)};
}

void RebuiltStar::RecordReplay(int64_t localPlayer, std::optional<int64_t> ourCorporation) {
    Object *system = impl_->System.Get();
    impl_->Replay =
        std::make_unique<unstable::replay::Recorder>(system, names::CurrentSubtick(system), localPlayer, std::nullopt);
    if (ourCorporation) impl_->Replay->SetOurAlliance(*ourCorporation);
}

void RebuiltStar::SampleReplay() {
    if (impl_->Replay) impl_->Replay->Sample();
}

void RebuiltStar::NoteReplayOrder(const std::string &className, int64_t player, std::optional<int> ship,
                                  std::optional<std::string> module, bool ran) {
    if (impl_->Replay) impl_->Replay->Command(className, player, ship, std::move(module), ran);
}

void RebuiltStar::NoteReplayLoss(int ship, int64_t lastDamagedBy, const std::string &how) {
    if (impl_->Replay) impl_->Replay->Lost(ship, lastDamagedBy, how);
}

std::optional<Replay> RebuiltStar::EndReplay() {
    if (!impl_->Replay) return std::nullopt;
    Replay replay{Id(), impl_->Replay->Now(), impl_->Replay->ToJson(Id()).dump()};
    impl_->Replay.reset();
    return replay;
}

std::optional<int64_t> RebuiltStar::PlayerCorporation(int64_t player) const {
    return objects::AllianceOf(impl_->System.Get(), player);
}

void RebuiltStar::RecordDepartures(bool on) {
    if (!on) {
        impl_->Departures.reset();
    } else if (!impl_->Departures) {
        impl_->Departures = std::make_unique<unstable::fights::Departures>();
    }
}

std::vector<ShipDeparture> RebuiltStar::TakeDepartures() {
    std::vector<ShipDeparture> taken;
    if (!impl_->Departures) return taken;
    for (unstable::fights::Departure &left : impl_->Departures->Take(Id())) {
        taken.push_back({left.Ship, left.Owner, std::move(left.Type), left.Level, left.Drone, left.LastDamager,
                         static_cast<DepartureKind>(left.How)});
    }
    return taken;
}

std::vector<HeldOrder> RebuiltStar::ReadHeldOrders(const std::vector<uint8_t> &heldOrders) {
    Object *message = unstable::rebuilt::Unpack(heldOrders);
    if (!message || !game::IsA(message, messages::FutureCommandsForAllianceResponse.Class())) {
        throw std::invalid_argument("not a readable message of held orders");
    }
    game::Handle held(message);
    std::vector<HeldOrder> orders;
    for (const unstable::held_orders::HeldOrder &order : unstable::held_orders::Read(message)) {
        orders.push_back({order.Subtick, order.Player, order.Command, order.Target});
    }
    return orders;
}

std::vector<RebuiltStar::Ship> detail::ShipStates(Object *system) {
    using Ship = RebuiltStar::Ship;
    std::vector<Ship> ships;
    for (Object *ship : objects::SortedValues(SortedShips.Read<Object *>(system))) {
        Ship read;
        read.Id = objects::ObjectId(ship);
        read.Owner = objects::Owner(ship);
        read.Type = objects::NameOfData(objects::ShipData(ship)).value_or("?");
        read.Level = ShipUpgradeLevel.Read<int>(ship);
        read.HP = game::Run<int>(GetCurrentHP, ship);
        read.MaxHP = game::Run<int>(GetMaxHP, ship);
        read.LastDamagedBy = LastDamager.Read<int64_t>(ship);
        read.Jumping = JumpStatus.Read<int>(ship) != 0 || PendingJump.Read<bool>(ship);
        read.DestroyedPendingJump = DestroyedPendingJump.Read<bool>(ship);
        read.Drone = objects::IsDrone(ship);
        read.DroneLifetimeTicks = DroneLifetimeTicks.Read<int>(ship);
        ships.push_back(std::move(read));
    }
    std::sort(ships.begin(), ships.end(), [](const Ship &a, const Ship &b) { return a.Id < b.Id; });
    return ships;
}

std::string RebuiltStar::PlayerName(int64_t player) const {
    if (player == 0) return "Cerberus";
    auto info = objects::DictionaryGet<int64_t, Object *>(AllPlayers.Read<Object *>(impl_->System.Get()), player);
    game::String *name = info && *info ? InfoPlayerName.Read<game::String *>(*info) : nullptr;
    std::string text = name ? game::Text(name) : "";
    return text.empty() ? "player " + std::to_string(player) : text;
}

views::StarView RebuiltStar::Read() const { return views::ReadStar(impl_->System.Get(), nullptr); }

namespace unstable::rebuilt {

game::Object *System(const RebuiltStar &star) { return RebuiltStar::Impl::SystemOf(star); }

}  // namespace unstable::rebuilt

}  // namespace hslabs
