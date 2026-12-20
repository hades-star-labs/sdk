#pragma once
// An account's login as one line of text, `<account id>:<password>`, for a program to be given in place of a
// login.info file: in the environment variable HSLABS_ACCOUNT, or in a file named by HSLABS_ACCOUNT_FILE (such as a
// Docker secret, /run/secrets/<name>).

#include <cstdint>
#include <optional>
#include <string>

namespace hslabs::account {

/// An account's login.
struct Login {
    /// The account's id.
    int64_t Id = 0;
    /// The account's password: a GUID's text, as the game keeps one, 8-4-4-4-12 hex digits.
    std::string Password;
};

/// The login in `text`, or nothing when it is not `<account id>:<password>`. Spaces and line ends around it are
/// left out.
std::optional<Login> Parse(const std::string &text);
/// `login` as the text Parse reads.
std::string Format(const Login &login);

/// The login the environment gives: HSLABS_ACCOUNT, or else the file HSLABS_ACCOUNT_FILE names. Nothing when neither
/// is set or the one set is empty, so an empty secret means a login.info is used. Throws std::runtime_error when the
/// one set is not a login or its file cannot be read.
std::optional<Login> Given();

}  // namespace hslabs::account
