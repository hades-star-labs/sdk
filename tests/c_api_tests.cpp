// The C API's answers that need no game: missing arguments and a missing client, refused without the runtime.
#include <doctest.h>

#include <hslabs.h>

#include <cstring>
#include <string>

TEST_CASE("The C API refuses a start without the library") {
    char error[128] = "";
    CHECK(hslabs_start(nullptr, error, sizeof error) == -1);
    CHECK(std::string(error) == "no library");
}

TEST_CASE("The C API answers an action, a view and the connection without a client") {
    hslabs_outcome outcome;
    std::memset(&outcome, 0, sizeof outcome);
    CHECK(hslabs_move_ship(nullptr, 1, 2, 0, 0, &outcome) == HSLABS_NO_STAR);
    CHECK(outcome.result == HSLABS_NO_STAR);
    CHECK(std::string(outcome.reason) == "no client");
    CHECK(hslabs_move_ship(nullptr, 1, 2, 0, 0, nullptr) == HSLABS_NO_STAR);
    hslabs_close_client(nullptr);
}

TEST_CASE("The C API's designs and view getters answer without a client or a view") {
    hslabs_designs_view *designs = reinterpret_cast<hslabs_designs_view *>(1);
    CHECK(hslabs_read_designs(nullptr, &designs) == HSLABS_NO_STAR);
    CHECK(designs == nullptr);
    CHECK(hslabs_designs_count(nullptr) == 0);
    hslabs_design design{};
    CHECK(hslabs_designs_design(nullptr, 0, &design) == -1);
    hslabs_design_module module{};
    CHECK(hslabs_designs_module(nullptr, 0, 0, &module) == -1);
    hslabs_free_designs(nullptr);
    int worn = 0;
    CHECK(hslabs_star_ship_wears(nullptr, 0, 0, &worn) == -1);
    hslabs_research_slot slot{};
    CHECK(hslabs_star_object_research(nullptr, 0, 0, &slot) == -1);
    char type[64] = "unchanged";
    CHECK(hslabs_star_sector_planet_type(nullptr, 0, 0, type, sizeof type) == -1);
    CHECK(std::string(type) == "unchanged");
    int id = 7;
    CHECK(hslabs_star_sector_body(nullptr, 0, 0, &id) == -1);
    CHECK(hslabs_star_sector_field(nullptr, 0, 0, &id) == -1);
    CHECK(hslabs_star_sector_building(nullptr, 0, 0, &id) == -1);
    int64_t player = 0;
    CHECK(hslabs_star_player_with_access(nullptr, 0, &player) == -1);
    hslabs_player_info info;
    CHECK(hslabs_star_player(nullptr, 0, &info) == -1);
    hslabs_quantum_gate gate;
    CHECK(hslabs_star_quantum_gate(nullptr, 0, &gate) == -1);
    hslabs_log_entry entry;
    CHECK(hslabs_star_log_entry(nullptr, 0, &entry) == -1);
    CHECK(id == 7);
}

TEST_CASE("The C API refuses to open a client without a state folder") {
    hslabs_client *client = reinterpret_cast<hslabs_client *>(1);
    hslabs_outcome outcome;
    std::memset(&outcome, 0, sizeof outcome);
    CHECK(hslabs_open_client(nullptr, 0, &client, &outcome) == HSLABS_FAILED);
    CHECK(client == nullptr);
    CHECK(std::string(outcome.reason) == "no state folder");
}
