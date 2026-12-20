// The SDK's parts that need no game: .NET's number and GUID formats, its HashSet order, times, gzip and the log.
#include <doctest.h>

#include <hslabs/common/dotnet_collections.hpp>
#include <hslabs/common/dotnet_format.hpp>
#include <hslabs/common/gzip.hpp>
#include <hslabs/common/log.hpp>
#include <hslabs/common/utc.hpp>

#include <cstdint>
#include <string>
#include <vector>

using namespace hslabs;

// Each expectation measured in .NET 10 (invariant culture): value.ToString("0.#"), "0.##", "0.0" and "0".
TEST_CASE("Numbers are written as .NET's custom formats write them, half away from zero on the decimal digits") {
    struct Case {
        double value;
        const char *oneOptional, *twoOptional, *oneFixed, *whole;
    };
    const Case cases[] = {
        {0, "0", "0", "0.0", "0"},          {-0.04, "-0", "-0.04", "-0.0", "-0"},
        {0.05, "0.1", "0.05", "0.1", "0"},  {2.45, "2.5", "2.45", "2.5", "2"},
        {9.95, "10", "9.95", "10.0", "10"}, {-12.3456, "-12.3", "-12.35", "-12.3", "-12"},
        {1.005, "1", "1.01", "1.0", "1"},   {1234567.85, "1234567.9", "1234567.85", "1234567.9", "1234568"},
        {7.0, "7", "7", "7.0", "7"},        {0.49999999999999994, "0.5", "0.5", "0.5", "1"},
    };
    for (const Case &c : cases) {
        CAPTURE(c.value);
        CHECK(dotnet::Format(c.value, 1, true) == c.oneOptional);
        CHECK(dotnet::Format(c.value, 2, true) == c.twoOptional);
        CHECK(dotnet::Format(c.value, 1, false) == c.oneFixed);
        CHECK(dotnet::Whole(c.value) == c.whole);
    }
}

TEST_CASE("Whole numbers are read as int.TryParse reads them") {
    CHECK(dotnet::ParseInt("42") == 42);
    CHECK(dotnet::ParseInt("  -7 ") == -7);
    CHECK(dotnet::ParseInt("+3") == 3);
    CHECK(dotnet::ParseInt("2147483647") == 2147483647);
    CHECK_FALSE(dotnet::ParseInt("2147483648"));
    CHECK_FALSE(dotnet::ParseInt("1.5"));
    CHECK_FALSE(dotnet::ParseInt(""));
}

// .NET keeps a GUID's first three groups little-endian: 00112233-4455-6677-... is 33 22 11 00 55 44 77 66 ...
TEST_CASE("A GUID is read in each of .NET's formats into the bytes .NET keeps") {
    const std::vector<uint8_t> bytes{0x33, 0x22, 0x11, 0x00, 0x55, 0x44, 0x77, 0x66,
                                     0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff};
    for (const char *text : {"00112233-4455-6677-8899-aabbccddeeff", "00112233445566778899AABBCCDDEEFF",
                             "{00112233-4455-6677-8899-aabbccddeeff}", "(00112233-4455-6677-8899-AABBCCDDEEFF)"}) {
        CAPTURE(text);
        auto guid = dotnet::ParseGuid(text);
        REQUIRE(guid);
        CHECK(std::vector<uint8_t>(guid->bytes.begin(), guid->bytes.end()) == bytes);
        CHECK(guid->d == "00112233-4455-6677-8899-aabbccddeeff");
        CHECK(guid->n == "00112233445566778899aabbccddeeff");
    }
    CHECK_FALSE(dotnet::ParseGuid("00112233-4455-6677-8899-aabbccddeef"));
    CHECK_FALSE(dotnet::ParseGuid("not a guid"));
}

// HashSet<int>: a removed value's slot goes to the next value added, the most recently freed first.
TEST_CASE("A set of whole numbers keeps .NET's HashSet order") {
    dotnet::IntSet set;
    for (int value : {10, 20, 30, 40}) CHECK(set.Add(value));
    CHECK_FALSE(set.Add(20));
    CHECK(set.Remove(20));
    CHECK(set.Remove(40));
    CHECK_FALSE(set.Remove(40));
    CHECK(set.Add(50));  // into 40's slot, freed last
    CHECK(set.Add(60));  // into 20's
    CHECK(set.Values() == std::vector<int>{10, 60, 30, 50});
    CHECK(set.RemoveWhere([](int value) { return value > 40; }) == 2);
    CHECK(set.Values() == std::vector<int>{10, 30});
    CHECK(set.Count() == 2);
}

TEST_CASE("Times are written and read as System.Text.Json writes a UTC DateTime") {
    utc::Time time = utc::FromUnixMilliseconds(1797816300000);  // 2026-12-21T01:25:00Z
    CHECK(utc::Iso(time) == "2026-12-21T01:25:00Z");
    CHECK(utc::Iso(time + utc::Ticks(1'230'000)) == "2026-12-21T01:25:00.123Z");
    CHECK(utc::Iso(time + utc::Ticks(1)) == "2026-12-21T01:25:00.0000001Z");
    CHECK(utc::ParseIso("2026-12-21T01:25:00.123Z") == time + utc::Ticks(1'230'000));
    CHECK(utc::ParseIso("2026-12-21T14:25:00+13:00") == time);
    CHECK_FALSE(utc::ParseIso("21 December 2026"));
    CHECK(utc::HourMinute(time) == "01:25");
    CHECK(utc::HourMinuteSecond(time + utc::Seconds(7)) == "01:25:07");
    CHECK(utc::DayHourMinute(time) == "Mon 01:25");
    CHECK(utc::UnixSeconds(time) == 1797816300);
    CHECK(utc::UnixMilliseconds(time - utc::Ticks(1)) == 1797816299999);  // rounded down, as .NET does
    CHECK(utc::AddSeconds(time, 1.5) == time + utc::Ticks(15'000'000));
}

namespace {

uint32_t Little32(const std::string &bytes, size_t at) {
    uint32_t value = 0;
    for (int i = 3; i >= 0; i--) value = (value << 8) | (uint8_t)bytes[at + i];
    return value;
}

}  // namespace

// A gzip member of stored blocks: the header, each block's length and its complement, the bytes, then CRC-32 and size.
TEST_CASE("Bytes are wrapped in gzip as stored blocks with their CRC-32 and size") {
    std::string wrapped = gzip::Stored("hello");
    REQUIRE(wrapped.size() == 10 + 5 + 5 + 8);
    CHECK(wrapped.substr(0, 3) == std::string("\x1f\x8b\x08", 3));
    CHECK((uint8_t)wrapped[10] == 1);  // the last block
    CHECK(wrapped.substr(15, 5) == "hello");
    CHECK(Little32(wrapped, 20) == 0x3610a686u);  // CRC-32 of "hello"
    CHECK(Little32(wrapped, 24) == 5);

    std::string large(70000, 'x');
    std::string split = gzip::Stored(large);
    CHECK(split.size() == 10 + 2 * 5 + 70000 + 8);  // two blocks: 65535 bytes, then the rest
    CHECK((uint8_t)split[10] == 0);
    CHECK(Little32(split, split.size() - 4) == 70000);
}

namespace {

std::vector<std::string> sunk;
void Sink(const char *line, bool) { sunk.emplace_back(line); }

}  // namespace

TEST_CASE("The log's lines go to the sink a program sets, each with its time in UTC") {
    sunk.clear();
    log::SetSink(Sink);
    log::Line("first line");
    log::Line("second line");
    log::SetSink(nullptr);
    log::Line("not sunk");
    REQUIRE(sunk.size() == 2);
    CHECK(sunk[0].find("first line") != std::string::npos);
    CHECK(sunk[0].find("Z ") == 19);  // "2026-12-21 01:25:00Z first line"
    CHECK(sunk[1].find("second line") != std::string::npos);
}
