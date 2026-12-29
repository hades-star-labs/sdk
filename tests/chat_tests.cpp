// The chat pages as the SDK keeps them (chat.hpp), and the C API's chat calls with no client: neither needs a game.
#define HSLABS_UNSTABLE  // the pages are the unstable tier's, and need no game
#include <doctest.h>

#include <hslabs.h>
#include <hslabs/unstable/client/chat.hpp>

#include <cstring>
#include <string>
#include <vector>

using namespace hslabs;
using unstable::chat::Page;

namespace {

views::ChatLineView Line(int64_t id, const std::string &text) {
    views::ChatLineView line;
    line.Id = id;
    line.Type = "ChatLine";
    line.Text = text;
    return line;
}

std::vector<std::string> Texts(Page page) {
    std::vector<std::string> texts;
    for (const views::ChatLineView &line : unstable::chat::Read(page).Lines) texts.push_back(line.Text);
    return texts;
}

}  // namespace

TEST_CASE(
    "A chat page keeps its lines oldest first, replaces a line it has by its id, and drops the oldest past its "
    "limit") {
    unstable::chat::Forget();
    unstable::chat::Add(Page::Corporation, 0, {Line(1, "one"), Line(2, "two")}, 3);
    unstable::chat::Add(Page::Corporation, 0, {Line(2, "two again"), Line(3, "three")}, 3);
    CHECK(Texts(Page::Corporation) == std::vector<std::string>{"one", "two again", "three"});
    unstable::chat::Add(Page::Corporation, 0, {Line(4, "four")}, 3);
    CHECK(Texts(Page::Corporation) == std::vector<std::string>{"two again", "three", "four"});
    CHECK(Texts(Page::StarSystem).empty());  // the pages are apart
    unstable::chat::Forget();
}

TEST_CASE("The star system's chat page starts again with another star's lines, and keeps the star they were said in") {
    unstable::chat::Forget();
    unstable::chat::Add(Page::StarSystem, 10, {Line(1, "here")}, 100);
    unstable::chat::Add(Page::StarSystem, 10, {Line(2, "still here")}, 100);
    CHECK(Texts(Page::StarSystem) == std::vector<std::string>{"here", "still here"});
    unstable::chat::Add(Page::StarSystem, 20, {Line(3, "elsewhere")}, 100);
    CHECK(unstable::chat::Read(Page::StarSystem).Star == 20);
    CHECK(Texts(Page::StarSystem) == std::vector<std::string>{"elsewhere"});
    unstable::chat::Forget();
}

TEST_CASE("The C API's chat calls answer without a client or a view") {
    hslabs_chat_view *chat = reinterpret_cast<hslabs_chat_view *>(1);
    CHECK(hslabs_read_chat(nullptr, HSLABS_CHAT_STAR_SYSTEM, &chat) == HSLABS_NO_STAR);
    CHECK(chat == nullptr);
    CHECK(hslabs_chat_count(nullptr) == 0);
    hslabs_chat_line line{};
    CHECK(hslabs_chat_line_at(nullptr, 0, &line) == -1);
    hslabs_free_chat(nullptr);
    hslabs_outcome outcome;
    std::memset(&outcome, 0, sizeof outcome);
    CHECK(hslabs_send_chat(nullptr, HSLABS_CHAT_CORPORATION, "hello", 0, &outcome) == HSLABS_NO_STAR);
    CHECK(std::string(outcome.reason) == "no client");
}
