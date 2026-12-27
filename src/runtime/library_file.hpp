// Reading the game library's file, for the name index: a path, or `<apk>!/<entry>` for a library Android maps from
// inside its APK (stored there, not compressed), as its loader names such a library.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace hslabs::unstable::game {

// The file's bytes. Throws LayerError when it cannot be read, the APK holds no such entry, or the entry is compressed.
std::vector<uint8_t> ReadLibraryFile(const std::string &path);

}  // namespace hslabs::unstable::game
