#include <hslabs/common/dotnet_format.hpp>

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace hslabs::dotnet {

std::string Format(double value, int decimals, bool optional) {
    if (std::isnan(value)) return "NaN";
    if (std::isinf(value)) return value > 0 ? "Infinity" : "-Infinity";
    bool negative = std::signbit(value);
    // 15 significant digits, as d.dddddddddddddde±x.
    char text[40];
    std::snprintf(text, sizeof text, "%.14e", std::fabs(value));
    std::string digits;
    const char *at = text;
    for (; *at && *at != 'e'; at++) {
        if (*at >= '0' && *at <= '9') digits += *at;
    }
    int exponent = std::atoi(at + 1);
    // The value in units of the last place kept is the first `kept` digits; the next digit rounds it, half away from
    // zero.
    int kept = exponent + 1 + decimals;
    std::string units;
    bool up = false;
    if (kept <= 0) {
        up = kept == 0 && digits[0] >= '5';
        units = "0";
    } else {
        for (int i = 0; i < kept; i++) units += i < (int)digits.size() ? digits[i] : '0';
        up = kept < (int)digits.size() && digits[kept] >= '5';
    }
    if (up) {
        int i = (int)units.size() - 1;
        while (i >= 0 && units[i] == '9') units[i--] = '0';
        if (i < 0) {
            units.insert(units.begin(), '1');
        } else {
            units[i]++;
        }
    }
    if ((int)units.size() < decimals + 1) units.insert(0, decimals + 1 - units.size(), '0');
    std::string whole = units.substr(0, units.size() - decimals);
    std::string fraction = units.substr(units.size() - decimals);
    size_t first = whole.find_first_not_of('0');
    whole = first == std::string::npos ? "0" : whole.substr(first);
    if (optional) {
        size_t last = fraction.find_last_not_of('0');
        fraction = last == std::string::npos ? "" : fraction.substr(0, last + 1);
    }
    return (negative ? "-" : "") + whole + (fraction.empty() ? "" : "." + fraction);
}

std::optional<int> ParseInt(std::string text) {
    auto space = [](char c) { return c == ' ' || (c >= '\t' && c <= '\r'); };
    while (!text.empty() && space(text.front())) text.erase(text.begin());
    while (!text.empty() && space(text.back())) text.pop_back();
    size_t i = 0;
    bool negative = false;
    if (i < text.size() && (text[i] == '+' || text[i] == '-')) negative = text[i++] == '-';
    if (i == text.size()) return std::nullopt;
    int64_t value = 0;
    for (; i < text.size(); i++) {
        if (text[i] < '0' || text[i] > '9') return std::nullopt;
        value = value * 10 + (text[i] - '0');
        if (value > (int64_t)INT32_MAX + 1) return std::nullopt;
    }
    value = negative ? -value : value;
    if (value > INT32_MAX || value < INT32_MIN) return std::nullopt;
    return (int)value;
}

std::optional<Guid> ParseGuid(const std::string &text) {
    std::string hex;
    std::string trimmed = text;
    if (trimmed.size() >= 2 &&
        ((trimmed.front() == '{' && trimmed.back() == '}') || (trimmed.front() == '(' && trimmed.back() == ')'))) {
        trimmed = trimmed.substr(1, trimmed.size() - 2);
    }
    bool hyphens = trimmed.size() == 36;
    if (!hyphens && trimmed.size() != 32) return std::nullopt;
    for (size_t i = 0; i < trimmed.size(); i++) {
        char c = trimmed[i];
        if (hyphens && (i == 8 || i == 13 || i == 18 || i == 23)) {
            if (c != '-') return std::nullopt;
            continue;
        }
        if (!std::isxdigit((unsigned char)c)) return std::nullopt;
        hex += (char)std::tolower((unsigned char)c);
    }
    std::array<uint8_t, 16> ordered{};
    for (size_t i = 0; i < 16; i++) ordered[i] = (uint8_t)std::stoi(hex.substr(i * 2, 2), nullptr, 16);
    Guid guid;
    // .NET keeps the first three groups as little-endian integers.
    static constexpr int order[16] = {3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15};
    for (size_t i = 0; i < 16; i++) guid.bytes[i] = ordered[order[i]];
    guid.n = hex;
    guid.d = hex.substr(0, 8) + "-" + hex.substr(8, 4) + "-" + hex.substr(12, 4) + "-" + hex.substr(16, 4) + "-" +
             hex.substr(20);
    return guid;
}

}  // namespace hslabs::dotnet
