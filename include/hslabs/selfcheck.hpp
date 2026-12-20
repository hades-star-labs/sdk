// Checks that a user's copy of the game's library and its name index serve the library: every name the library
// declares is found in the build, and the parts a client cannot run without work through the game's own methods: its
// cryptography (MD5, AES, RSA, run here in place of the build's Java), the delegates its connection calls back with,
// and, given a state folder, the client's own constructor on its data tables. Prints no key.
//
// Run after the runtime has started (game::Start) and the cryptography is installed (crypto::Install), on the thread
// that started it.
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace hslabs::selfcheck {

/// One check and how it went.
struct Line {
    std::string What;    ///< what was checked
    bool Ok = false;     ///< it passed
    std::string Detail;  ///< what was found, when it helps
};

/// Every check made, and the names the build lacks.
struct Report {
    std::vector<std::string> Missing;  ///< the names the build lacks, as "class: member"
    std::vector<Line> Lines;           ///< one for each check made, the names' first

    /// Every check passed.
    bool Ok() const;
};

/// `state`: a folder with the data tables in csv/, for the client's constructor; none to leave that check out.
Report Run(const std::optional<std::string> &state);

}  // namespace hslabs::selfcheck
