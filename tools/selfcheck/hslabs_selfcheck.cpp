// hslabs-selfcheck --library <libHs.App.Android.so> [--index <names.tsv>] [--state <folder>]
// Checks a copy of the game's library and its name index (made from the library unless one is given) against
// everything the library uses (selfcheck.hpp), one
// line a check, and exits 0 when every check passes, 1 when one fails and 2 when the runtime does not start.
#include <hslabs/unstable/crypto.hpp>
#include <hslabs/unstable/game.hpp>
#include <hslabs/selfcheck.hpp>

#include <cstdio>
#include <exception>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <unistd.h>

int main(int argc, char **argv) {
    std::map<std::string, std::string> options;
    for (int i = 1; i + 1 < argc; i += 2) options[argv[i]] = argv[i + 1];
    if (!options.count("--library") || argc % 2 == 0) {
        std::cerr << "usage: hslabs-selfcheck --library <libHs.App.Android.so> [--index <names.tsv>] [--state <folder>]"
                  << std::endl;
        return 2;
    }
    try {
        hslabs::unstable::game::SetProgramName("hslabs-selfcheck");
        hslabs::unstable::game::Start(options["--library"], options["--index"]);
    } catch (const std::exception &error) {
        std::cout << "FAIL the runtime starts: " << error.what() << std::endl;
        return 2;
    }
    hslabs::unstable::game::Entered life;
    try {
        hslabs::unstable::crypto::Install();
    } catch (const std::exception &error) {
        // Without its cryptography the client cannot connect, and the other checks would run the build's own.
        for (const std::string &name : hslabs::unstable::game::MissingNames()) std::cout << "missing " << name << "\n";
        std::cout << "FAIL the cryptography hooks: " << error.what() << "\na check failed" << std::endl;
        std::fflush(nullptr);
        _exit(1);
    }
    std::optional<std::string> state;
    if (options.count("--state")) state = options["--state"];
    hslabs::selfcheck::Report report = hslabs::selfcheck::Run(state);
    for (const std::string &name : report.Missing) std::cout << "missing " << name << "\n";
    for (const auto &line : report.Lines) {
        std::cout << (line.Ok ? "ok   " : "FAIL ") << line.What << (line.Detail.empty() ? "" : ": " + line.Detail)
                  << "\n";
    }
    std::cout << (report.Ok() ? "every check passed" : "a check failed") << std::endl;
    std::fflush(nullptr);
    // Game threads may still run; the process ends without tearing the runtime down.
    _exit(report.Ok() ? 0 : 1);
}
