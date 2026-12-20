#include <hslabs/common/account.hpp>

#include <hslabs/common/dotnet_format.hpp>

#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace hslabs::account {

namespace {

std::string Trimmed(const std::string &text) {
    size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

}  // namespace

std::optional<Login> Parse(const std::string &text) {
    std::string line = Trimmed(text);
    size_t colon = line.find(':');
    if (colon == std::string::npos || colon == 0) return std::nullopt;
    std::string id = line.substr(0, colon), password = line.substr(colon + 1);
    for (char c : id) {
        if (c < '0' || c > '9') return std::nullopt;
    }
    errno = 0;
    char *end = nullptr;
    long long value = std::strtoll(id.c_str(), &end, 10);
    if (errno != 0 || *end != '\0' || value <= 0) return std::nullopt;
    if (password.size() != 36 || !dotnet::ParseGuid(password)) return std::nullopt;
    return Login{value, password};
}

std::string Format(const Login &login) { return std::to_string(login.Id) + ":" + login.Password; }

std::optional<Login> Given() {
    std::string text, from;
    if (const char *value = std::getenv("HSLABS_ACCOUNT"); value && *value) {
        text = value;
        from = "HSLABS_ACCOUNT";
    } else if (const char *file = std::getenv("HSLABS_ACCOUNT_FILE"); file && *file) {
        std::ifstream in(file);
        if (!in) throw std::runtime_error(std::string("cannot read ") + file + " (HSLABS_ACCOUNT_FILE)");
        std::stringstream content;
        content << in.rdbuf();
        text = content.str();
        from = file;
    }
    if (Trimmed(text).empty()) return std::nullopt;
    std::optional<Login> login = Parse(text);
    // The text itself stays out of the message: it holds the password.
    if (!login) throw std::runtime_error(from + " does not hold <account id>:<password>");
    return login;
}

}  // namespace hslabs::account
