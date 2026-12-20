// Numbers written as .NET writes them, for text a program must give exactly as the C# version gave it.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace hslabs::dotnet {

/// double.ToString with a custom format of a whole part "0" and `decimals` places after the point, each "#" (optional,
/// trailing zeros dropped, and the point with them) or each "0" (kept): "0", "0.#", "0.##", "0.0". The value is cut to
/// 15 significant digits, then rounded half away from zero, a negative value keeping its sign even when it rounds to
/// 0 ("-0").
std::string Format(double value, int decimals, bool optional);

/// double.ToString("0").
inline std::string Whole(double value) { return Format(value, 0, false); }

/// int.TryParse with the default style: white space either side, an optional sign, decimal digits.
std::optional<int> ParseInt(std::string text);

/// A System.Guid: its 16 bytes as .NET keeps them (the first three groups little-endian), and its text in the "D"
/// (hyphens) and "N" (none) formats, lower case.
struct Guid {
    std::array<uint8_t, 16> bytes;  ///< as .NET keeps them
    std::string d;                  ///< the "D" format, with hyphens
    std::string n;                  ///< the "N" format, without
};
/// A GUID in the D, N, B ({D}) or P ((D)) format, either case; none for anything else.
std::optional<Guid> ParseGuid(const std::string &text);

}  // namespace hslabs::dotnet
