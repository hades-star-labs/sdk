// Rebuilds the first star a recording arrives in, offline, and checks it against the client: loads the star's snapshot,
// schedules the orders the server confirmed, plays it on tick by tick and compares its checksum with each one the
// client sent. Nothing connects. The recording is a folder of messages, one a file in order, as
// examples/record_messages keeps them.
//
//   rebuild_recording <libHs.App.Android.so> <state folder> <recording folder>
#include "finish.h"
#include <hslabs/hslabs.hpp>
#include <hslabs/rebuilt_star.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>

static std::vector<uint8_t> ReadFile(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

static int Run(int argc, char **argv) {
    if (argc != 4) {
        std::cerr << "usage: rebuild_recording <libHs.App.Android.so> <state folder> <recording folder>\n";
        return 2;
    }
    try {
        hslabs::Client::Start(argv[1]);
        // A client that never connects: it loads the data tables the star is set up on. Use those the recording was
        // made with.
        std::unique_ptr<hslabs::Client> tables = hslabs::Client::Open(argv[2]);

        std::vector<std::filesystem::path> files;
        for (const auto &entry : std::filesystem::directory_iterator(argv[3])) files.push_back(entry.path());
        std::sort(files.begin(), files.end());

        std::vector<uint8_t> snapshot;
        int64_t starId = 0;
        std::vector<std::vector<uint8_t>> orders;
        std::map<int, int> clientChecksums;  // tick: the client's checksum
        for (const auto &path : files) {
            std::vector<uint8_t> bytes = ReadFile(path);
            hslabs::RecordedMessage message = hslabs::ReadRecordedMessage(bytes);
            using Kinds = hslabs::RecordedMessage::Kinds;
            if (message.Kind == Kinds::StarData) {
                if (starId != 0) break;  // the next star: this example rebuilds the first only
                snapshot = bytes;
                starId = message.Star;
            } else if (starId == 0 || message.Star != starId) {
                continue;
            } else if (message.Kind == Kinds::ScheduledOrders) {
                orders.push_back(bytes);
            } else if (message.Kind == Kinds::ClientTurn) {
                clientChecksums[message.Subtick] = message.Checksum;
            }
        }
        if (snapshot.empty()) {
            std::cerr << "no star in the recording\n";
            return 1;
        }

        std::unique_ptr<hslabs::RebuiltStar> star = hslabs::RebuiltStar::Load(snapshot);
        for (const auto &message : orders) star->Schedule(message);  // those for passed ticks are left out
        int end = clientChecksums.empty() ? star->Subtick() : clientChecksums.rbegin()->first;
        int start = star->Subtick(), compared = 0, matched = 0;
        std::cout << "star " << star->Id() << " from tick " << star->Subtick() << " to " << end << "\n";
        while (true) {
            auto client = clientChecksums.find(star->Subtick());
            if (client != clientChecksums.end()) {
                compared++;
                if (star->Checksum() == client->second)
                    matched++;
                else
                    std::cout << "  tick " << star->Subtick() << ": the client's checksum differs\n";
            }
            if (star->Subtick() >= end) break;
            for (const auto &order : star->Due()) {
                if (!order.Runs) std::cout << "  tick " << order.Subtick << ": the star skips " << order.Class << "\n";
            }
            star->Tick();
        }
        std::cout << matched << " of " << compared << " checksums match, over "
                  << (end - start) / hslabs::RebuiltStar::TicksPerSecond() << " s of the star\n";
        return compared == matched ? 0 : 1;
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}

int main(int argc, char **argv) { example_finish(Run(argc, argv)); }
