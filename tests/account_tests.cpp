// An account's login as one line of text, and the environment that gives one.
#include <doctest.h>

#include <hslabs/common/account.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace account = hslabs::account;

TEST_CASE("an account's login reads from its text and back") {
    auto login = account::Parse(" 5629499534213120:3f2b8c1e-9d4a-4e6b-a1c7-58e0d2f4b9a3\n");
    REQUIRE(login);
    CHECK(login->Id == 5629499534213120);
    CHECK(login->Password == "3f2b8c1e-9d4a-4e6b-a1c7-58e0d2f4b9a3");  // a made-up login  gitleaks:allow
    CHECK(account::Format(*login) == "5629499534213120:3f2b8c1e-9d4a-4e6b-a1c7-58e0d2f4b9a3");
}

TEST_CASE("text that is not an account's login reads as none") {
    CHECK_FALSE(account::Parse(""));
    CHECK_FALSE(account::Parse("5629499534213120"));
    CHECK_FALSE(account::Parse(":3f2b8c1e-9d4a-4e6b-a1c7-58e0d2f4b9a3"));
    CHECK_FALSE(account::Parse("-5:3f2b8c1e-9d4a-4e6b-a1c7-58e0d2f4b9a3"));
    CHECK_FALSE(account::Parse("56294x:3f2b8c1e-9d4a-4e6b-a1c7-58e0d2f4b9a3"));
    CHECK_FALSE(account::Parse("99999999999999999999:3f2b8c1e-9d4a-4e6b-a1c7-58e0d2f4b9a3"));
    CHECK_FALSE(account::Parse("5629499534213120:not-a-guid"));
    CHECK_FALSE(account::Parse("5629499534213120:3f2b8c1e9d4a4e6ba1c758e0d2f4b9a3"));
}

TEST_CASE("the environment gives a login in HSLABS_ACCOUNT, or in the file HSLABS_ACCOUNT_FILE names") {
    unsetenv("HSLABS_ACCOUNT");
    unsetenv("HSLABS_ACCOUNT_FILE");
    CHECK_FALSE(account::Given());

    setenv("HSLABS_ACCOUNT", "5629499534213120:3f2b8c1e-9d4a-4e6b-a1c7-58e0d2f4b9a3", 1);
    REQUIRE(account::Given());
    CHECK(account::Given()->Id == 5629499534213120);
    setenv("HSLABS_ACCOUNT", "not a login", 1);
    CHECK_THROWS_AS(account::Given(), std::runtime_error);
    unsetenv("HSLABS_ACCOUNT");

    auto file = std::filesystem::temp_directory_path() / "hslabs-account-test";
    setenv("HSLABS_ACCOUNT_FILE", file.c_str(), 1);
    std::ofstream(file) << "";
    CHECK_FALSE(account::Given());  // an empty secret: login.info is used
    std::ofstream(file) << "42:3f2b8c1e-9d4a-4e6b-a1c7-58e0d2f4b9a3\n";
    REQUIRE(account::Given());
    CHECK(account::Given()->Id == 42);
    std::filesystem::remove(file);
    CHECK_THROWS_AS(account::Given(), std::runtime_error);
    unsetenv("HSLABS_ACCOUNT_FILE");
}
