// The game's UTF-16 strings as UTF-8: pairs joined, and a lone half of a pair as the replacement character, so the
// text is always valid UTF-8.
#define HSLABS_UNSTABLE  // the decode is the unstable tier's, and needs no game
#include <doctest.h>

#include <hslabs/unstable/game.hpp>

#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using hslabs::unstable::game::String;

namespace {

std::string TextOf(const std::vector<char16_t> &chars) {
    std::vector<unsigned char> memory(sizeof(String) + chars.size() * sizeof(char16_t));
    auto *text = reinterpret_cast<String *>(memory.data());
    text->length = static_cast<int32_t>(chars.size());
    std::memcpy(text->chars, chars.data(), chars.size() * sizeof(char16_t));
    return hslabs::unstable::game::Text(text);
}

}  // namespace

TEST_CASE("A game string is read as UTF-8, a lone half of a surrogate pair as the replacement character") {
    CHECK(TextOf({u'a', u'é'}) == "a\xC3\xA9");
    CHECK(TextOf({0xD83D, 0xDE80}) == "\xF0\x9F\x9A\x80");  // a rocket, one pair
    CHECK(TextOf({u'a', 0xD83D}) == "a\xEF\xBF\xBD");       // cut after the first half
    CHECK(TextOf({0xDE80, u'b'}) == "\xEF\xBF\xBD" "b");    // the second half alone
    CHECK(TextOf({0xD83D, u'c'}) == "\xEF\xBF\xBD" "c");
    CHECK(hslabs::unstable::game::Text(nullptr).empty());
}
