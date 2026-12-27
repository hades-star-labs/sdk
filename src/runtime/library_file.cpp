#include "library_file.hpp"

#include <hslabs/unstable/game.hpp>

#include <fstream>
#include <iterator>

namespace hslabs::unstable::game {

namespace {

uint32_t U16(const std::string &bytes, size_t at) {
    return uint32_t((uint8_t)bytes[at]) | uint32_t((uint8_t)bytes[at + 1]) << 8;
}

uint32_t U32(const std::string &bytes, size_t at) { return U16(bytes, at) | U16(bytes, at + 2) << 16; }

}  // namespace

std::vector<uint8_t> ReadLibraryFile(const std::string &path) {
    size_t bang = path.find("!/");
    const std::string file = bang == std::string::npos ? path : path.substr(0, bang);
    std::ifstream in(file, std::ios::binary);
    if (!in) throw LayerError("could not read " + file);
    if (bang == std::string::npos) {
        return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    const std::string entry = path.substr(bang + 2);
    auto read = [&](uint64_t at, size_t size) {
        std::string bytes(size, '\0');
        in.clear();
        in.seekg((std::streamoff)at);
        if (!in.read(bytes.data(), (std::streamsize)size)) throw LayerError("could not read " + path);
        return bytes;
    };
    in.seekg(0, std::ios::end);
    const uint64_t size = (uint64_t)in.tellg();
    // The end of central directory record: its 22 bytes and a comment of up to 64 KiB, at the end.
    const uint64_t tailAt = size > 22 + 65535 ? size - (22 + 65535) : 0;
    const std::string tail = read(tailAt, size - tailAt);
    const size_t end = tail.rfind(std::string("PK\x05\x06", 4));
    if (end == std::string::npos || end + 22 > tail.size()) throw LayerError(file + " is no zip file");
    const uint32_t count = U16(tail, end + 10), directorySize = U32(tail, end + 12), directoryAt = U32(tail, end + 16);
    const std::string directory = read(directoryAt, directorySize);
    size_t at = 0;
    for (uint32_t i = 0; i < count && at + 46 <= directory.size(); i++) {
        if (U32(directory, at) != 0x02014b50) throw LayerError(file + ": a damaged zip directory");
        const uint32_t method = U16(directory, at + 10), stored = U32(directory, at + 20),
                       nameSize = U16(directory, at + 28), extraSize = U16(directory, at + 30),
                       commentSize = U16(directory, at + 32), local = U32(directory, at + 42);
        if (nameSize == entry.size() && directory.compare(at + 46, nameSize, entry) == 0) {
            if (method != 0) throw LayerError(path + ": the entry is compressed, so the loader cannot map it");
            const std::string header = read(local, 30);
            if (U32(header, 0) != 0x04034b50) throw LayerError(path + ": a damaged zip entry");
            const std::string bytes = read(local + 30 + U16(header, 26) + U16(header, 28), stored);
            return std::vector<uint8_t>(bytes.begin(), bytes.end());
        }
        at += 46 + nameSize + extraSize + commentSize;
    }
    throw LayerError(path + ": the APK holds no such entry");
}

}  // namespace hslabs::unstable::game
