// Reading the game library's file for the name index: a plain path, and a library stored inside an APK, named as
// Android's loader names it (`<apk>!/<entry>`). A refusal is the layer's LayerError, a std::runtime_error.
#include <doctest.h>

#include "../src/runtime/library_file.hpp"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

using hslabs::unstable::game::ReadLibraryFile;

namespace {

void Put16(std::string &out, uint32_t value) {
    out += char(value & 0xff);
    out += char(value >> 8 & 0xff);
}

void Put32(std::string &out, uint32_t value) {
    Put16(out, value & 0xffff);
    Put16(out, value >> 16);
}

struct Entry {
    std::string name, data;
    uint16_t method;  // 0 stored, 8 deflated (the data is then only a stand-in: the reader refuses it)
};

// A zip file as an APK lays one out: local headers with an extra field (as alignment padding), a central directory
// and its end record, with a comment.
std::string Zip(const std::vector<Entry> &entries) {
    std::string out, directory;
    for (const Entry &entry : entries) {
        uint32_t local = (uint32_t)out.size();
        const std::string extra(5, '\0');
        Put32(out, 0x04034b50);
        Put16(out, 20), Put16(out, 0), Put16(out, entry.method), Put32(out, 0), Put32(out, 0);
        Put32(out, (uint32_t)entry.data.size()), Put32(out, (uint32_t)entry.data.size());
        Put16(out, (uint32_t)entry.name.size()), Put16(out, (uint32_t)extra.size());
        out += entry.name + extra + entry.data;
        Put32(directory, 0x02014b50);
        Put16(directory, 20), Put16(directory, 20), Put16(directory, 0), Put16(directory, entry.method);
        Put32(directory, 0), Put32(directory, 0);
        Put32(directory, (uint32_t)entry.data.size()), Put32(directory, (uint32_t)entry.data.size());
        Put16(directory, (uint32_t)entry.name.size()), Put16(directory, 0), Put16(directory, 0);
        Put16(directory, 0), Put16(directory, 0), Put32(directory, 0), Put32(directory, local);
        directory += entry.name;
    }
    uint32_t directoryAt = (uint32_t)out.size();
    out += directory;
    const std::string comment = "a comment";
    Put32(out, 0x06054b50);
    Put16(out, 0), Put16(out, 0), Put16(out, (uint32_t)entries.size()), Put16(out, (uint32_t)entries.size());
    Put32(out, (uint32_t)directory.size()), Put32(out, directoryAt), Put16(out, (uint32_t)comment.size());
    return out + comment;
}

std::string Write(const std::string &name, const std::string &bytes) {
    std::string path = std::string(P_tmpdir) + "/hslabs-tests-" + name;
    std::ofstream(path, std::ios::binary) << bytes;
    return path;
}

std::string Text(const std::vector<uint8_t> &bytes) { return std::string(bytes.begin(), bytes.end()); }

}  // namespace

TEST_CASE("A library's file is read whole from a path") {
    std::string path = Write("plain.so", std::string("\x7f"
                                                     "ELF and the rest",
                                                     16));
    CHECK(Text(ReadLibraryFile(path)) == std::string("\x7f"
                                                     "ELF and the rest",
                                                     16));
    std::remove(path.c_str());
}

TEST_CASE("A library stored in an APK is read from its entry, named as Android's loader names it") {
    std::string apk = Write("split.apk", Zip({{"AndroidManifest.xml", "manifest", 8},
                                              {"lib/arm64-v8a/libother.so", "another library", 0},
                                              {"lib/arm64-v8a/libgame.so", "the game's library", 0}}));
    CHECK(Text(ReadLibraryFile(apk + "!/lib/arm64-v8a/libgame.so")) == "the game's library");
    CHECK(Text(ReadLibraryFile(apk + "!/lib/arm64-v8a/libother.so")) == "another library");
    // A compressed entry cannot be mapped by the loader, so it is never the library: refused, not inflated.
    CHECK_THROWS_AS(ReadLibraryFile(apk + "!/AndroidManifest.xml"), std::runtime_error);
    CHECK_THROWS_AS(ReadLibraryFile(apk + "!/lib/arm64-v8a/libgame"), std::runtime_error);
    CHECK_THROWS_AS(ReadLibraryFile(apk + "!/lib/arm64-v8a/libmissing.so"), std::runtime_error);
    std::remove(apk.c_str());
}

TEST_CASE("A file that is not there, or no zip file, is refused") {
    CHECK_THROWS_AS(ReadLibraryFile("/no/such/library.so"), std::runtime_error);
    std::string notZip = Write("not.apk", "plainly not a zip file");
    CHECK_THROWS_AS(ReadLibraryFile(notZip + "!/lib/arm64-v8a/libgame.so"), std::runtime_error);
    std::remove(notZip.c_str());
}
