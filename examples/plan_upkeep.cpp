// Logs in with the C++ API and plans, without sending anything, the upkeep of the player's star: repairing each damaged
// ship of theirs at once, and upgrading each building of theirs. Each plan gives what it would cost, or the game's
// reason for refusing it. Pass `send = true` to an action to send it instead.
//
//   plan_upkeep <libHs.App.Android.so> <state folder>
#include "finish.h"
#include <hslabs/hslabs.hpp>

#include <chrono>
#include <iostream>
#include <thread>

namespace {

void Print(const std::string &what, const hslabs::Outcome &plan) {
    std::cout << "  " << what << ": ";
    if (!plan) {
        std::cout << "refused: " << plan.Reason << "\n";
        return;
    }
    std::cout << "would cost";
    if (plan.Credits) std::cout << " " << plan.Credits << " credits";
    if (plan.Crystals) std::cout << " " << plan.Crystals << " crystals";
    if (plan.HydrogenFP3) std::cout << " " << plan.HydrogenFP3 / 1000.0 << " hydrogen";
    if (!plan.Credits && !plan.Crystals && !plan.HydrogenFP3) std::cout << " nothing";
    std::cout << "\n";
}

}  // namespace

static int Run(int argc, char **argv) {
    if (argc != 3) {
        std::cerr << "usage: plan_upkeep <libHs.App.Android.so> <state folder>\n";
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
        std::cout << "credits " << player->Credits << ", hydrogen " << player->HydrogenFP3 / 1000.0 << "\n";
        std::cout << "damaged ships:\n";
        for (const auto &ship : star->Ships) {
            if (ship.Owner != player->Id || ship.Drone || ship.HP >= ship.MaxHP) continue;
            Print(ship.Type + " " + std::to_string(ship.Id) + " repaired now",
                  client->RepairShipNow(ship.Id, /*send=*/false));
        }
        std::cout << "buildings:\n";
        for (const auto &object : star->Objects) {
            if (object.Owner != player->Id || object.Class != "LogicSpaceBuilding") continue;
            Print(object.Type.value_or("?") + " " + std::to_string(object.Id) + " upgraded",
                  client->UpgradeBuilding(object.Id, /*send=*/false));
        }
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}

int main(int argc, char **argv) { example_finish(Run(argc, argv)); }
