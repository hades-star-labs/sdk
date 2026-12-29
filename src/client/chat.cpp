#include <hslabs/unstable/client/chat.hpp>

#include <hslabs/unstable/client/client.hpp>
#include <hslabs/unstable/client/messages.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs/unstable/game_objects.hpp>

#include <algorithm>
#include <mutex>

namespace hslabs::unstable::chat {

namespace {

using game::Object;

const game::ClassName ChatBase{"Logic", "Logic", "LogicMessageChatBase"};
const game::FieldName ChatEntries{ChatBase, "m_lstChatEntries"};
const game::ClassName StarEntries{"Logic", "Logic", "LogicMessageSolarSystemChatEntries"};
const game::FieldName EntriesStar{StarEntries, "m_solarSystemId"};
const game::ClassName StreamEntry{"Logic", "Logic", "LogicStreamEntry"};
const game::ClassName StreamEntryType{StreamEntry, "StreamEntryType"};
const game::FieldName EntryId{StreamEntry, "ID"};
const game::FieldName EntryType{StreamEntry, "EntryType"};
const game::FieldName EntrySender{StreamEntry, "sender"};
const game::FieldName EntryLine{StreamEntry, "entryLine"};
const game::FieldName EntrySent{StreamEntry, "dateSent"};
const game::FieldName EntryIntParam{StreamEntry, "IntParam"};
const game::FieldName EntryLongParam{StreamEntry, "LongParam"};
const game::FieldName EntryStringParam{StreamEntry, "StringParam"};
const game::FieldName EntryChannel{StreamEntry, "Channel"};
const game::ClassName PlayerInfo{"Logic", "Logic", "LogicPlayerInfo"};
const game::FieldName InfoId{PlayerInfo, "PlayerID"};
const game::FieldName InfoName{PlayerInfo, "PlayerName"};
const game::FieldName InfoRedStar{PlayerInfo, "RSLevel"};
const game::ClassName DataTables{"Logic", "Logic", "LogicDataTables"};
const game::FieldName DataTablesInstance{DataTables, "Instance"};
const game::FieldName Globals{DataTables, "Globals"};
const game::ClassName LogicGlobals{"Logic", "Logic", "LogicGlobals"};
const game::FieldName MaxChatMessages{LogicGlobals, "MaxChatMessages"};
const game::FieldName MaxChatLineLength{LogicGlobals, "MaxChatLineLength"};

const messages::MessageClass SendStarLine{"LogicMessageSendSolarSystemChatLine"};
const messages::MessageClass SendCorporationLine{"LogicMessageSendAllianceChatLine"};
const game::FieldName StarLineText{SendStarLine.Class(), "m_chatLine"};
const game::FieldName StarLineOwner{SendStarLine.Class(), "StarOwnerPlayerId"};
const game::FieldName StarLineYellow{SendStarLine.Class(), "IsForYellowStar"};
const game::FieldName CorporationLineText{SendCorporationLine.Class(), "m_chatLine"};
const game::FieldName StarOwner{names::LogicSolarSystem, "OwnerPlayerId"};
const game::FieldName BlueStarStats{names::LogicSolarSystem, "BlueStarStats"};
const game::FieldName WhiteStarStats{names::LogicSolarSystem, "WhiteStarStats"};
const game::MethodName IsHubSystem{names::LogicSolarSystem, "IsHubSystem", 0};
const game::MethodName CanSendLocalChat{names::LogicSolarSystem, "CanPlayerSendLocalChat_NonYSOnly", 2};
const game::ClassName WhiteStarMission{"Logic", "Logic", "LogicWhiteStarMissionStats"};
const game::FieldName WhiteAlliance1{WhiteStarMission, "Alliance1"};
const game::FieldName WhiteAlliance2{WhiteStarMission, "Alliance2"};
const game::ClassName AllianceHeader{"Logic", "Logic", "LogicAllianceHeader"};
const game::FieldName HeaderAllianceId{AllianceHeader, "m_allianceId"};
const game::FieldName PlayerAlliance{names::LogicHumanPlayer, "AllianceId"};
const game::MethodName FriendManager{names::LogicHumanPlayer, "get_FriendManager", 0};
const game::ClassName FriendManagerClass{"Logic", "Logic", "LogicFriendManager"};
const game::MethodName IsFriend{FriendManagerClass, "IsFriend", 1};

std::mutex lock;
PageLines pages[2];

// .NET's DateTime: its ticks in the low 62 bits (the top two give its kind), from 0001-01-01.
int64_t UnixMilliseconds(uint64_t dateData) {
    constexpr int64_t UnixEpochTicks = 621'355'968'000'000'000;
    const int64_t ticks = int64_t(dateData & 0x3FFF'FFFF'FFFF'FFFFull);
    return (ticks - UnixEpochTicks) / 10'000;
}

std::string Text(Object *object, const game::FieldName &field) {
    auto *text = field.Read<game::String *>(object);
    return text ? game::Text(text) : "";
}

views::ChatLineView Line(Object *entry) {
    views::ChatLineView line;
    line.Id = EntryId.Read<int64_t>(entry);
    line.Type = game::EnumName(StreamEntryType, EntryType.Read<int32_t>(entry));
    if (Object *sender = EntrySender.Read<Object *>(entry)) {
        line.Sender = views::PlayerInfoView{InfoId.Read<int64_t>(sender), Text(sender, InfoName),
                                            InfoRedStar.Read<uint8_t>(sender)};
    }
    line.SentMilliseconds = UnixMilliseconds(EntrySent.Read<uint64_t>(entry));
    line.Text = Text(entry, EntryLine);
    line.Channel = EntryChannel.Read<uint8_t>(entry);
    line.IntParam = EntryIntParam.Read<int32_t>(entry);
    line.LongParam = EntryLongParam.Read<int64_t>(entry);
    line.StringParam = Text(entry, EntryStringParam);
    return line;
}

int Limit() {
    Object *tables = DataTablesInstance.Read<Object *>(nullptr);
    Object *globals = tables ? Globals.Read<Object *>(tables) : nullptr;
    int limit = globals ? MaxChatMessages.Read<int32_t>(globals) : 0;
    return limit > 0 ? limit : 100;
}

}  // namespace

void Add(Page page, int64_t star, const std::vector<views::ChatLineView> &lines, int limit) {
    std::lock_guard guard(lock);
    PageLines &kept = pages[int(page)];
    if (page == Page::StarSystem && kept.Star != star) kept = PageLines{star, {}};
    for (const views::ChatLineView &line : lines) {
        auto same = std::find_if(kept.Lines.begin(), kept.Lines.end(),
                                 [&](const views::ChatLineView &other) { return other.Id == line.Id; });
        if (same != kept.Lines.end()) {
            *same = line;
        } else {
            kept.Lines.push_back(line);
        }
    }
    if (limit > 0 && int(kept.Lines.size()) > limit) {
        kept.Lines.erase(kept.Lines.begin(), kept.Lines.end() - limit);
    }
}

PageLines Read(Page page) {
    std::lock_guard guard(lock);
    return pages[int(page)];
}

void Forget() {
    std::lock_guard guard(lock);
    pages[0] = PageLines{};
    pages[1] = PageLines{};
}

void Received(Page page, Object *message) {
    if (!message) return;
    int64_t star = 0;
    if (page == Page::StarSystem) {
        star = EntriesStar.Read<int64_t>(message);
        Object *app = names::ApplicationInstance.Read<Object *>(nullptr);
        Object *system = app ? names::CurrentSolarSystem.Read<Object *>(app) : nullptr;
        if (!system || names::SolarSystemId.Read<int64_t>(system) != star) return;
    }
    std::vector<views::ChatLineView> lines;
    auto *entries = ChatEntries.Read<game::List<Object *> *>(message);
    if (!entries) return;
    for (const auto &stored : objects::ListItems(entries, "the chat entries")) {
        if (Object *entry = stored.Get()) lines.push_back(Line(entry));
    }
    Add(page, star, lines, Limit());
}

namespace {

// C#'s String.Trim: white space off both ends.
std::string Trimmed(const std::string &text) {
    const char *space = " \t\n\r\f\v";
    size_t from = text.find_first_not_of(space);
    if (from == std::string::npos) return "";
    return text.substr(from, text.find_last_not_of(space) - from + 1);
}

// Whether the chat window lets the player write to the star's page (ChatWindow: the header bar with the input shows).
bool StarChatOpen(Object *system, Object *player) {
    if (BlueStarStats.Read<Object *>(system)) return false;
    const int64_t me = names::PlayerId(player), alliance = PlayerAlliance.Read<int64_t>(player);
    if (Object *white = WhiteStarStats.Read<Object *>(system)) {
        Object *one = WhiteAlliance1.Read<Object *>(white), *two = WhiteAlliance2.Read<Object *>(white);
        return (one && HeaderAllianceId.Read<int64_t>(one) == alliance) ||
               (two && HeaderAllianceId.Read<int64_t>(two) == alliance);
    }
    if (game::Run<bool>(IsHubSystem, system)) return true;
    if (!objects::IsYellowStar(system)) return game::Run<bool>(CanSendLocalChat, system, me, alliance);
    const int64_t owner = StarOwner.Read<int64_t>(system);
    if (owner == me) return true;
    Object *friends = game::Run<Object *>(FriendManager, player);
    return friends && game::Run<bool>(IsFriend, friends, owner);
}

int MaxLineLength() {
    Object *tables = DataTablesInstance.Read<Object *>(nullptr);
    Object *globals = tables ? Globals.Read<Object *>(tables) : nullptr;
    return globals ? MaxChatLineLength.Read<int32_t>(globals) : 0;
}

}  // namespace

PlannedLine PlanLine(Page page, Object *system, Object *player, const std::string &text) {
    PlannedLine plan;
    if (!system || !player) {
        plan.Refusal = "the client is in no star";
        return plan;
    }
    const std::string line = Trimmed(text);
    if (line.empty()) {
        plan.Refusal = "the line is empty";
        return plan;
    }
    game::String *value = game::NewString(line);
    // The messages' own checks (ValidateParameters), on the line's length in the game's characters: the star's
    // takes fewer than MaxChatLineLength, the corporation's that many.
    const int limit = MaxLineLength();
    const int most = page == Page::Corporation ? limit : limit - 1;
    if (limit > 0 && value->length > most) {
        plan.Refusal = "the line is longer than the chat takes (" + std::to_string(most) + " characters)";
        return plan;
    }
    if (page == Page::Corporation) {
        if (PlayerAlliance.Read<int64_t>(player) == 0) {
            plan.Refusal = "the player is in no corporation";
            return plan;
        }
        // Each object is held before the next is made: making one may collect, which moves the others.
        game::Handle held(game::NewString(line));
        plan.Message = game::Handle(client::NewMessage(SendCorporationLine));
        CorporationLineText.Write(plan.Message.Get(), held.Get());
        return plan;
    }
    if (!StarChatOpen(system, player)) {
        plan.Refusal = "the star's chat is closed to the player";
        return plan;
    }
    const bool yellow = objects::IsYellowStar(system);
    const int64_t owner = StarOwner.Read<int64_t>(system);
    if (yellow && owner == 0) {
        plan.Refusal = "the star has no owner";
        return plan;
    }
    game::Handle held(game::NewString(line));
    plan.Message = game::Handle(client::NewMessage(SendStarLine));
    StarLineText.Write(plan.Message.Get(), held.Get());
    StarLineOwner.Write<int64_t>(plan.Message.Get(), owner);
    StarLineYellow.Write<bool>(plan.Message.Get(), yellow);
    return plan;
}

}  // namespace hslabs::unstable::chat
