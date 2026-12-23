#include <hslabs/unstable/forecast.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>

namespace hslabs::unstable::forecast {

using game::Object;

namespace {

const game::ClassName FlatBufferBuilder{"Logic", "FlatBuffers", "FlatBufferBuilder"};
const game::MethodName NewBuilder{FlatBufferBuilder, ".ctor", {"System.Int32"}};
const game::ClassName ByteBuffer{"Logic", "FlatBuffers", "ByteBuffer"};
const game::MethodName NewByteBuffer{ByteBuffer, ".ctor", {"System.Byte[]"}};
const game::ClassName FlatBufferHelper{"Logic", "Logic.Utils", "FlatBufferHelper"};
const game::MethodName GetArrayFromFB{FlatBufferHelper, "GetArrayFromFB", 2};
const game::MethodName SaveToFB{names::LogicSolarSystem, "SaveToFB", 2};
const game::MethodName NewSolarSystem{names::LogicSolarSystem, ".ctor", {"System.Int64"}};
const game::MethodName LoadFromFB{names::LogicSolarSystem, "LoadFromFB", {"FlatBuffers.ByteBuffer"}};
const game::FieldName CurrentSubtickField{names::LogicSolarSystem, "m_currentSubtick"};
const game::FieldName ListenerField{names::LogicSolarSystem, "Listener"};
const game::ClassName LogicSolarSystemListener{"Logic", "Logic", "LogicSolarSystemListener"};
const game::MethodName NewListener{LogicSolarSystemListener, ".ctor", 0};
const game::MethodName SystemTick{names::LogicSolarSystem, "Tick", 0};
const game::FieldName PlayerIdField{names::LogicCommand, "m_playerId"};
const game::FieldName SkipSystemValidation{names::LogicCommand, "SkipSolarSystemValidationOnClient"};
const game::FieldName ErrorTID{names::LogicCommand, "ErrorTID"};
const game::MethodName ServerInit{names::LogicCommand, "ServerInit", 1};
const game::MethodName GetCommandManager{names::LogicSolarSystem, "get_CommandManager", 0};
const game::ClassName LogicCommandManager{"Logic", "Logic", "LogicCommandManager"};
const game::MethodName ScheduleCommand{LogicCommandManager, "ScheduleCommand", 2};
const game::MethodName GetCurrentSubtick{names::LogicSolarSystem, "get_CurrentSubtick", 0};
const game::MethodName CreateNewRandom{names::LogicSolarSystem, "CreateNewRandom", 0};
const game::ClassName ScannerComponent{"Logic", "Logic", "LogicSectorScannerComponent"};
const game::FieldName ScanningQ{ScannerComponent, "m_sectorQ"};
const game::FieldName ScanningR{ScannerComponent, "m_sectorR"};
const game::MethodName FinishSectorReveal{ScannerComponent, "FinishSectorReveal", 0};

std::string Reason(Object *command) {
    game::String *tid = ErrorTID.Read<game::String *>(command);
    std::string text = tid ? game::Text(tid) : "";
    return text.empty() ? "TID_CMD_FAILED_GENERIC" : text;
}

}  // namespace

Object *Copy(Object *system) {
    Object *builder = FlatBufferBuilder.Get().CreateNewInstance();
    game::Run<void>(NewBuilder, builder, 32768);
    game::Run<void>(SaveToFB, system, builder, true);
    game::ByteArray *saved = nullptr;
    game::RunStatic<void>(GetArrayFromFB, builder, &saved);
    Object *copy = names::LogicSolarSystem.Get().CreateNewInstance();
    game::Run<void>(NewSolarSystem, copy, names::SolarSystemId.Read<int64_t>(system));
    Object *buffer = ByteBuffer.Get().CreateNewInstance();
    game::Run<void>(NewByteBuffer, buffer, saved);
    game::Run<void>(LoadFromFB, copy, buffer);
    CurrentSubtickField.Write(copy, names::CurrentSubtick(system));
    Object *listener = LogicSolarSystemListener.Get().CreateNewInstance();
    game::Run<void>(NewListener, listener);
    ListenerField.Write(copy, listener);
    return copy;
}

std::optional<std::string> Schedule(Object *copy, Object *player, Object *command) {
    int64_t playerId = names::PlayerId(player);
    PlayerIdField.Write<int64_t>(command, playerId);
    if (!objects::IsValidForPlayer(command, player)) return Reason(command);
    if (!SkipSystemValidation.Read<bool>(command) && !objects::IsValidForSolarSystem(command, copy, playerId)) {
        return Reason(command);
    }
    game::CallVirtual<void>(command, ServerInit, player);
    Object *manager = game::Run<Object *>(GetCommandManager, copy);
    game::Run<void>(ScheduleCommand, manager, command, game::Run<int>(GetCurrentSubtick, copy) + 1);
    return std::nullopt;
}

void Tick(Object *copy, int ticks) {
    for (int i = 0; i < ticks; i++) game::Run<void>(SystemTick, copy);
}

void RollCounter(Object *copy, int rolls) {
    for (int i = 0; i < rolls; i++) game::Run<Object *>(CreateNewRandom, copy);
}

bool RevealSector(Object *copy, int scanner, int q, int r) {
    Object *building = objects::StaticObject(copy, scanner);
    Object *scan = building ? objects::Component(building, ScannerComponent) : nullptr;
    if (!scan) return false;
    ScanningQ.Write<int>(scan, q);
    ScanningR.Write<int>(scan, r);
    game::Run<void>(FinishSectorReveal, scan);
    return true;
}

namespace {
thread_local const Scheduling *active = nullptr;
}  // namespace

Scheduling::Scheduling(Object *copy, Object *player) : copy_(copy), player_(player), previous_(active) {
    active = this;
}

Scheduling::~Scheduling() { active = previous_; }

const Scheduling *Scheduling::Active() { return active; }

}  // namespace hslabs::unstable::forecast
