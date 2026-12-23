#include <hslabs/unstable/client/members.hpp>

#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>

#include <mutex>

namespace hslabs::unstable::members {

namespace {

using game::Object;

const game::ClassName AllianceInfoMessage{"Logic", "Logic", "LogicMessageAllianceInfo"};
const game::FieldName AllianceData{AllianceInfoMessage, "AllianceData"};
const game::ClassName AllianceInfoHandler{"client_lib", "client_lib", "LogicMessageAllianceInfoHandler"};
const game::MethodName HandleAllianceInfo{AllianceInfoHandler, "HandleMessage", 1};
const game::ClassName ByteBuffer{"Logic", "FlatBuffers", "ByteBuffer"};
const game::MethodName NewByteBuffer{ByteBuffer, ".ctor", {"System.Byte[]"}};
const game::ClassName AllianceSaveData{"Logic", "Logic", "LogicAllianceSaveData"};
const game::MethodName GetRootAsAlliance{
    AllianceSaveData, "GetRootAsLogicAllianceSaveData", {"FlatBuffers.ByteBuffer"}};
const game::ClassName Alliance{"Logic", "Logic", "LogicAlliance"};
const game::MethodName NewAlliance{Alliance, ".ctor", 0};
const game::FieldName AllianceMembers{Alliance, "m_lstMembers"};
const game::MethodName AllianceLoad{Alliance, "LoadFromFB", 1};
const game::ClassName AllianceMember{"Logic", "Logic", "LogicAllianceMember"};
const game::FieldName MemberInfo{AllianceMember, "PlayerInfo"};
const game::ClassName PlayerInfo{"Logic", "Logic", "LogicPlayerInfo"};
const game::FieldName InfoPlayerId{PlayerInfo, "PlayerID"};
const game::FieldName InfoRSLevel{PlayerInfo, "RSLevel"};

// A FlatBuffers table struct (FlatBuffers.Table, its buffer and position), as GetRootAsAlliance returns it and
// LoadFromFB takes it: 16 bytes passed in two registers, never read here.
struct FlatTable {
    alignas(8) uint8_t bytes[16];
};

std::mutex lock;
std::map<int64_t, int> levels;
int answers = 0;

using HandleCode = void (*)(Object *, Object *);
HandleCode originalHandle;

void HandleHook(Object *handler, Object *message) {
    try {
        Read(message);
    } catch (...) {  // NOLINT(bugprone-empty-catch): the game's handler runs whatever happens here
    }
    originalHandle(handler, message);
}

}  // namespace

void Install() {
    static std::once_flag once;
    std::call_once(once, [] { game::Hook(HandleAllianceInfo, HandleHook, originalHandle); });
}

std::map<int64_t, int> Read(Object *message) {
    auto *bytes = message ? AllianceData.Read<game::ByteArray *>(message) : nullptr;
    if (!bytes) return {};
    Object *buffer = ByteBuffer.Get().CreateNewInstance();
    NewByteBuffer.As<void>()[buffer](bytes);
    FlatTable table = GetRootAsAlliance.As<FlatTable>()(buffer);
    Object *alliance = Alliance.Get().CreateNewInstance();
    NewAlliance.As<void>()[alliance]();
    AllianceLoad.As<void>()[alliance](table);
    std::map<int64_t, int> found;
    for (Object *member :
         objects::ListItems(AllianceMembers.Read<game::List<Object *> *>(alliance), "corporation members")) {
        Object *info = member ? MemberInfo.Read<Object *>(member) : nullptr;
        if (info && InfoRSLevel.Read<uint8_t>(info) > 0) {
            found[InfoPlayerId.Read<int64_t>(info)] = InfoRSLevel.Read<uint8_t>(info);
        }
    }
    game::LockGuard guard(lock);
    for (const auto &[player, level] : found) levels[player] = level;
    answers++;
    return found;
}

std::map<int64_t, int> Levels() {
    game::LockGuard guard(lock);
    return levels;
}

int Answers() {
    game::LockGuard guard(lock);
    return answers;
}

void Forget() {
    game::LockGuard guard(lock);
    levels.clear();
    answers = 0;
}

}  // namespace hslabs::unstable::members
