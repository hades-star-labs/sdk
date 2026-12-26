// Logs in and forecasts what a scan would reveal: on a copy of the star, rolls its counter on as the star would before
// the scan ends, finishes the scan there and prints the sector it reveals. Nothing is sent: a forecast's orders and
// rolls stay in the copy.
//
//   forecast_scan <libHs.App.Android.so> <state folder> <scanner> <q> <r> [rolls]
#include "finish.h"
#include "login.hpp"

#include <hslabs/sim.hpp>

#include <cstdlib>

static int Run(int argc, char **argv) {
    if (argc != 6 && argc != 7) {
        std::cerr << "usage: forecast_scan <libHs.App.Android.so> <state folder> <scanner> <q> <r> [rolls]\n";
        return 2;
    }
    int scanner = std::atoi(argv[3]), q = std::atoi(argv[4]), r = std::atoi(argv[5]);
    int rolls = argc == 7 ? std::atoi(argv[6]) : 0;
    try {
        std::unique_ptr<hslabs::Client> client = ExampleLogIn(argv[1], argv[2]);
        if (!client) return 1;
        int counter = client->Counter().value_or(0);

        std::unique_ptr<hslabs::Client> ahead = hslabs::sim::Forecast(*client);  // the star now, as a copy
        // Whether the scan is one the game would start now, on the copy.
        hslabs::Outcome plan = ahead->ScanSectorWith(scanner, q, r, /*send=*/false);
        if (!plan) {
            std::cerr << "the game would not scan it: " << plan.Reason << "\n";
            return 1;
        }
        hslabs::sim::RollCounter(*ahead, rolls);
        hslabs::Outcome revealed = hslabs::sim::RevealSector(*ahead, scanner, q, r);
        if (revealed.Status != hslabs::Result::Ok) {
            std::cerr << "not revealed: " << revealed.Reason << "\n";
            return 1;
        }
        std::optional<hslabs::views::StarView> star = ahead->ReadStar();
        for (const hslabs::views::SectorView &sector : star->Sectors) {
            if (sector.Q != q || sector.R != r || !sector.Data) continue;
            std::cout << "counter " << counter << " + " << rolls << " rolls: " << sector.Data->Name << ",";
            for (const std::string &planet : sector.Data->PlanetTypes) std::cout << " " << planet;
            std::cout << ", " << sector.Data->Bases << " Cerberus bases"
                      << (sector.Data->BlueStarAnomaly ? ", the Blue Star anomaly" : "") << "\n";
        }
        ahead.reset();  // a forecast goes before its client
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}

int main(int argc, char **argv) { example_finish(Run(argc, argv)); }
