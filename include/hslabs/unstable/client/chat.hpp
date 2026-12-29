// The chat as the game's chat window gets it: the star system's page (LogicMessageSolarSystemChatEntries, for the star
// the client is in) and the corporation's (LogicMessageAllianceChatEntries). The client library's handlers pass each
// entry only to the front end (LogicCallbacks.onSolarSystemChatMessageReceived and OnAllianceChatReceived), so hooks on
// the two handlers read the entries themselves and keep them here, as ChatContainer keeps its page's lines.
#pragma once

#include <hslabs/unstable/tier.hpp>
#include <hslabs/unstable/game.hpp>
#include <hslabs/views.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace hslabs::unstable::chat {

/// The chat window's pages, as its tabs number them.
enum class Page { StarSystem = 0, Corporation = 1 };

/// What a page keeps: its lines, oldest first, and for the star system page the star they were said in.
struct PageLines {
    int64_t Star = 0;
    std::vector<views::ChatLineView> Lines;
};

/// Adds lines to a page. The star system page given another star's lines starts again with them, as the window
/// clears its page for a new star (ResetAllStarSystemMessages). A line already kept, by its id, is replaced in place;
/// at most `limit` lines are kept, the oldest dropped (Globals.MaxChatMessages). Needs no game.
void Add(Page page, int64_t star, const std::vector<views::ChatLineView> &lines, int limit);
/// A copy of what a page keeps.
PageLines Read(Page page);
/// Forgets both pages, as a new process starts: for tests.
void Forget();

/// Reads the entries of a LogicMessageSolarSystemChatEntries (page StarSystem) or LogicMessageAllianceChatEntries
/// (Corporation) and adds them. The star system's entries count only for the star the client is in, as its handler
/// takes them. Called from the handlers' hooks, on the game's thread.
void Received(Page page, game::Object *message);

/// The chat line the window would send to a page now (ChatContainer.OnSendButtonClicked): a
/// LogicMessageSendSolarSystemChatLine for the star the client is in, or a LogicMessageSendAllianceChatLine; or why it
/// would not. The text is trimmed as the window trims it.
struct PlannedLine {
    std::string Refusal;  ///< empty when Message is set
    game::Handle Message;
};
PlannedLine PlanLine(Page page, game::Object *system, game::Object *player, const std::string &text);

}  // namespace hslabs::unstable::chat
