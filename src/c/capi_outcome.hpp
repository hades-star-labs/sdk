// The C API's outcomes and text, from the stable API's.
#pragma once

#include <hslabs.h>
#include <hslabs/hslabs.hpp>

#include <algorithm>
#include <cstring>
#include <string>

namespace hslabs::capi {

// Copies text into a buffer of `size`, cut to it between UTF-8 characters and NUL-terminated.
inline void CopyText(char *to, int size, const std::string &from) {
    if (!to || size <= 0) return;
    size_t length = std::min(from.size(), size_t(size - 1));
    // Cut before the character the end would split: back over its continuation bytes to its first.
    if (length < from.size()) {
        while (length > 0 && (static_cast<unsigned char>(from[length]) & 0xC0) == 0x80) length--;
    }
    std::memcpy(to, from.data(), length);
    to[length] = '\0';
}

template <size_t N>
void CopyText(char (&to)[N], const std::string &from) {
    CopyText(to, int(N), from);
}

inline Outcome Failure(const std::string &reason, Result status = Result::Failed) {
    Outcome outcome;
    outcome.Status = status;
    outcome.Reason = reason;
    return outcome;
}

// Fills `to`, when given, from the outcome, and returns its result.
inline hslabs_result Fill(hslabs_outcome *to, const Outcome &from) {
    if (to) {
        *to = hslabs_outcome{};
        to->result = static_cast<hslabs_result>(from.Status);
        to->hydrogen_fp3 = from.HydrogenFP3;
        to->ships = from.Ships;
        to->visits_target = from.VisitsTarget ? 1 : 0;
        to->target_star = from.TargetStar;
        CopyText(to->reason, from.Reason);
        CopyText(to->reason_id, from.ReasonId.value_or(""));
        to->credits = from.Credits;
        to->crystals = from.Crystals;
        to->seconds = from.Seconds;
        to->shipments = from.Shipments;
        to->scanner = from.Scanner;
        CopyText(to->command, from.Command);
    }
    return static_cast<hslabs_result>(from.Status);
}

}  // namespace hslabs::capi
