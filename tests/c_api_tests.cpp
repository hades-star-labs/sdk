// The C API's answers that need no game: missing arguments and a missing client, refused without the runtime.
#include <doctest.h>

#include <hslabs.h>

#include <cstring>
#include <string>

TEST_CASE("The C API refuses a start without the library") {
    char error[128] = "";
    CHECK(hslabs_start(nullptr, nullptr, error, sizeof error) == -1);
    CHECK(std::string(error) == "no library");
    CHECK(hslabs_start(nullptr, "names.tsv", error, sizeof error) == -1);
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

TEST_CASE("The C API refuses to open a client without a state folder") {
    hslabs_client *client = reinterpret_cast<hslabs_client *>(1);
    hslabs_outcome outcome;
    std::memset(&outcome, 0, sizeof outcome);
    CHECK(hslabs_open_client(nullptr, 0, &client, &outcome) == HSLABS_FAILED);
    CHECK(client == nullptr);
    CHECK(std::string(outcome.reason) == "no state folder");
}
