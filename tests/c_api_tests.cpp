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
    hslabs_tables_view *tables = reinterpret_cast<hslabs_tables_view *>(1);
    CHECK(hslabs_read_tables(nullptr, &tables) == HSLABS_FAILED);
    CHECK(tables == nullptr);
    hslabs_tables sizes;
    hslabs_tables_info(nullptr, &sizes);
    CHECK(sizes.sector_row_count == 0);
    hslabs_sector_row row;
    CHECK(hslabs_tables_sector_row(nullptr, 0, &row) == -1);
    hslabs_planet_type planet;
    CHECK(hslabs_tables_planet_type(nullptr, 0, &planet) == -1);
    hslabs_building_level level;
    CHECK(hslabs_tables_building_level(nullptr, 0, 0, &level) == -1);
    hslabs_planet_upgrade upgrade;
    CHECK(hslabs_tables_planet_upgrade(nullptr, 0, &upgrade) == -1);
    hslabs_building_quote quote;
    CHECK(hslabs_quote_building(nullptr, "Scanner", &quote) == HSLABS_NO_STAR);
    CHECK(id == 7);
}

TEST_CASE("The C API's rebuilt star answers a null star without touching it") {
    CHECK(hslabs_rebuilt_star_id(nullptr) == 0);
    CHECK(hslabs_rebuilt_star_subtick(nullptr) == 0);
    CHECK(hslabs_rebuilt_star_checksum(nullptr) == 0);
    int last = 7;
    CHECK(hslabs_rebuilt_star_schedule(nullptr, nullptr, 0, &last) == -1);
    CHECK(hslabs_rebuilt_star_schedule_held(nullptr, nullptr, 0, &last) == -1);
    CHECK(last == 7);
    CHECK(hslabs_rebuilt_star_due(nullptr) == 0);
    hslabs_rebuilt_order order;
    CHECK(hslabs_rebuilt_star_due_order(nullptr, 0, &order) == -1);
    CHECK(hslabs_rebuilt_star_tick(nullptr) == HSLABS_FAILED);
    CHECK(hslabs_rebuilt_star_ships(nullptr) == 0);
    hslabs_rebuilt_ship ship;
    CHECK(hslabs_rebuilt_star_ship(nullptr, 0, &ship) == -1);
    char name[16] = "x";
    hslabs_rebuilt_star_player_name(nullptr, 1, name, sizeof name);
    CHECK(std::string(name).empty());
    hslabs_star_view *view = reinterpret_cast<hslabs_star_view *>(1);
    CHECK(hslabs_rebuilt_star_read(nullptr, &view) == HSLABS_FAILED);
    CHECK(view == nullptr);
    CHECK(hslabs_read_recorded_message(nullptr, 0, nullptr) == HSLABS_FAILED);
    hslabs_free_rebuilt_star(nullptr);
}

TEST_CASE("The C API refuses to open a client without a state folder") {
    hslabs_client *client = reinterpret_cast<hslabs_client *>(1);
    hslabs_outcome outcome;
    std::memset(&outcome, 0, sizeof outcome);
    CHECK(hslabs_open_client(nullptr, 0, &client, &outcome) == HSLABS_FAILED);
    CHECK(client == nullptr);
    CHECK(std::string(outcome.reason) == "no state folder");
}

TEST_CASE("The C API refuses a Steam sign-in without a ticket the game could send") {
    char error[128] = "";
    const unsigned char ticket[1025] = {1};
    CHECK(hslabs_sign_in_with_steam_ticket(nullptr, ticket, 8, nullptr, nullptr, error, sizeof error) == -1);
    CHECK(std::string(error) == "the state folder and the ticket are both needed");
    CHECK(hslabs_sign_in_with_steam_ticket("state", nullptr, 8, nullptr, nullptr, error, sizeof error) == -1);
    CHECK(std::string(error) == "the state folder and the ticket are both needed");
    CHECK(hslabs_sign_in_with_steam_ticket("state", ticket, 0, nullptr, nullptr, error, sizeof error) == -1);
    CHECK(std::string(error) == "a Steam login ticket holds 1 to 1024 bytes");
    CHECK(hslabs_sign_in_with_steam_ticket("state", ticket, sizeof ticket, nullptr, nullptr, error, sizeof error) ==
          -1);
    CHECK(std::string(error) == "a Steam login ticket holds 1 to 1024 bytes");
}
