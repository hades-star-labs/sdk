// Logs in with the C++ API and sums up the star the client opens: its ships by owner, and the player's own with their
// modules ready now.
//
//   star_summary <libHs.App.Android.so> <state folder>
#include "finish.h"
#include <hslabs/hslabs.hpp>

#include <chrono>
#include <iostream>
#include <map>
#include <thread>

static int Run(int argc, char **argv) {
    if (argc != 3) {
        std::cerr << "usage: star_summary <libHs.App.Android.so> <state folder>\n";
        return 2;
    }
    try {
        hslabs::Client::Start(argv[1]);
        std::unique_ptr<hslabs::Client> client = hslabs::Client::Open(argv[2]);
        hslabs::Outcome connecting = client->Connect();
        if (!connecting) {
            std::cerr << "not connecting: " << connecting.Reason << "\n";
            return 1;
        }
        // The login and the first star go on in the steps: one a frame, about two minutes at most.
        for (int frame = 0; frame < 120 * 60; frame++) {
            client->Step();
            hslabs::Connection state = client->State();
            if (state.Lost) {
                std::cerr << "connection lost: " << state.LostText << "\n";
                return 1;
            }
            if (state.LoggedIn && state.Star != 0 && !state.InTransition) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
        std::optional<hslabs::views::StarView> star = client->ReadStar();
        std::optional<hslabs::views::PlayerView> player = client->ReadPlayer();
        if (!star || !player) {
            std::cerr << "no star after two minutes\n";
            return 1;
        }
        std::map<int64_t, int> owners;
        for (const auto &ship : star->Ships) owners[ship.Owner]++;
        std::cout << "star " << star->Id << " at tick " << star->Subtick << ": " << star->Ships.size() << " ships of "
                  << owners.size() << " owners\n";
        for (const auto &ship : star->Ships) {
            if (ship.Owner != player->Id) continue;
            std::cout << "  " << ship.Type << " " << ship.Id << ":";
            for (const auto &module : ship.Modules) {
                if (module.Ready) std::cout << " " << module.Type;
            }
            std::cout << "\n";
        }
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}

int main(int argc, char **argv) { example_finish(Run(argc, argv)); }
