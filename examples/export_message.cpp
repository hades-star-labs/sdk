// Exports a kept star or player message as the game's C# capture tool does beside a recording: a star's save data and
// a description of its sectors, planets, buildings, ships and bases, or the player's record, as JSON. Nothing
// connects.
//
//   export_message <libHs.App.Android.so> <state folder> <message file> <out prefix>
#include "finish.h"
#include <hslabs/hslabs.hpp>
#include <hslabs/rebuilt_star.hpp>

#include <fstream>
#include <iostream>
#include <iterator>

static int Run(int argc, char **argv) {
    if (argc != 5) {
        std::cerr << "usage: export_message <libHs.App.Android.so> <state folder> <message file> <out prefix>\n";
        return 2;
    }
    try {
        hslabs::Client::Start(argv[1]);
        std::unique_ptr<hslabs::Client> tables = hslabs::Client::Open(argv[2]);  // never connects: the data tables

        std::ifstream in(argv[3], std::ios::binary);
        std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
        std::optional<hslabs::RecordedExport> exported = hslabs::ExportRecordedMessage(bytes);
        if (!exported) {
            std::cerr << "neither a star's data nor the player's record: " << hslabs::ReadRecordedMessage(bytes).Name
                      << "\n";
            return 1;
        }
        std::string prefix = argv[4];
        std::ofstream(prefix + ".json") << exported->Json;
        if (exported->Star) {
            std::ofstream save(prefix + ".fb", std::ios::binary);
            save.write(reinterpret_cast<const char *>(exported->SaveData.data()),
                       static_cast<std::streamsize>(exported->SaveData.size()));
        }
        std::cout << "wrote " << prefix << ".json" << (exported->Star ? " and .fb" : "") << "\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}

int main(int argc, char **argv) { example_finish(Run(argc, argv)); }
