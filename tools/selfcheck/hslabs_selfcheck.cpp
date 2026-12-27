// hslabs-selfcheck --library <libHs.App.Android.so> [--state <folder>]
// Checks a copy of the game's library and the name index made from it against everything the library uses
// (selfcheck.hpp), one line a check, and exits 0 when every check passes, 1 when one fails and 2 when the runtime does
// not start.
//
// hslabs-selfcheck --library <libHs.App.Android.so> --attach <index file>
// Checks the mode of a program inside the game's own process (game::Attach): loads the library without starting its
// runtime, as the game's process has it loaded, then attaches with the index made from <index file> (the library
// itself, or `<apk>!/<entry>` for it inside an APK) and puts a hook in, and only then starts the runtime, as the game's
// own code does in the app, to check the names that need its class tables.
#include <hslabs/unstable/crypto.hpp>
#include <hslabs/unstable/game.hpp>
#include <hslabs/selfcheck.hpp>

#include <cstdio>
#include <dlfcn.h>
#include <exception>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <unistd.h>

namespace {

namespace game = hslabs::unstable::game;

const game::ClassName Md5Helper{"Logic", "Logic", "MD5Helper"};
const game::MethodName Calculate32BitHash{Md5Helper, "Calculate32BitHash", 1};
int32_t (*originalHash)(game::String *) = nullptr;
int32_t HashHook(game::String *text) { return originalHash(text); }

int AttachCheck(const std::string &library, const std::string &indexFile) {
    int failed = 0;
    auto line = [&](bool ok, const std::string &what, const std::string &detail = "") {
        std::cout << (ok ? "ok   " : "FAIL ") << what << (detail.empty() ? "" : ": " + detail) << "\n";
        failed += ok ? 0 : 1;
    };
    if (!dlopen(library.c_str(), RTLD_NOW | RTLD_LOCAL)) {
        line(false, "the library loads", dlerror());
        return 2;
    }
    std::string name = library.substr(library.rfind('/') + 1);
    try {
        game::LoadedLibrary loaded = game::FindLoadedLibrary(name);
        line(loaded.Path == library && loaded.LoadBias != 0, "the loaded library is found", loaded.Path);
        game::Attach(indexFile, loaded.LoadBias);
        game::IndexSummary index = game::Index();
        line(index.Entries['T'] > 0 && index.Entries['M'] > 0, "the name index made from " + indexFile,
             std::to_string(index.Entries['T']) + " types, " + std::to_string(index.Entries['M']) + " methods");
        std::vector<std::string> missing = game::MissingNames();
        for (const std::string &each : missing) std::cout << "missing " << each << "\n";
        line(missing.empty(), "every name the library uses is in the build",
             missing.empty() ? "" : std::to_string(missing.size()) + " missing");
        std::vector<std::string> waiting = game::WaitingNames();
        line(true, "names waiting for the runtime's class tables", std::to_string(waiting.size()));
        game::Hook(Calculate32BitHash, HashHook, originalHash);
        line(originalHash != nullptr, "a hook goes in, with the runtime not started");
        bool again = false;
        try {
            game::Attach(indexFile, loaded.LoadBias);
        } catch (const game::LayerError &) {
            again = true;
        }
        line(again, "a second attach is refused");
        {
            game::Entered first;  // the runtime starts, as the game's own code starts it in the app
        }
        missing = game::MissingNames();
        for (const std::string &each : missing) std::cout << "missing " << each << "\n";
        for (const std::string &each : game::WaitingNames()) std::cout << "still waiting " << each << "\n";
        line(missing.empty() && game::WaitingNames().empty(), "every name is in the build once the runtime has started",
             missing.empty() ? "" : std::to_string(missing.size()) + " missing");
    } catch (const std::exception &error) {
        line(false, "attaching", error.what());
    }
    std::cout << (failed ? "a check failed" : "every check passed") << std::endl;
    std::fflush(nullptr);
    _exit(failed ? 1 : 0);
}

}  // namespace

int main(int argc, char **argv) {
    std::map<std::string, std::string> options;
    for (int i = 1; i + 1 < argc; i += 2) options[argv[i]] = argv[i + 1];
    if (!options.count("--library") || argc % 2 == 0) {
        std::cerr
            << "usage: hslabs-selfcheck --library <libHs.App.Android.so> [--state <folder> | --attach <index file>]"
            << std::endl;
        return 2;
    }
    if (options.count("--attach")) return AttachCheck(options["--library"], options["--attach"]);
    try {
        hslabs::unstable::game::SetProgramName("hslabs-selfcheck");
        hslabs::unstable::game::Start(options["--library"]);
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
