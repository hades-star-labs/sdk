#include <hslabs/selfcheck.hpp>

#include <hslabs/unstable/client/callbacks.hpp>
#include <hslabs/unstable/callbacks_glue.hpp>
#include <hslabs/unstable/client/client.hpp>
#include <hslabs/unstable/crypto.hpp>
#include <hslabs/unstable/game.hpp>
#include <hslabs/unstable/game_names.hpp>

#include <openssl/evp.h>

#include <cctype>
#include <cstdio>
#include <exception>
#include <filesystem>

namespace hslabs::selfcheck {

using namespace hslabs::unstable;

namespace {

namespace fs = std::filesystem;

const game::ClassName Md5Helper{"Logic", "Logic", "MD5Helper"};
const game::MethodName Calculate32BitHash{Md5Helper, "Calculate32BitHash", 1};
const game::ClassName SymmetricalEncryption{"Logic", "Logic", "LogicSymmetricalEncryption"};
const game::MethodName NewEncryption{SymmetricalEncryption, ".ctor", {"System.Byte[]", "System.Byte[]"}};
const game::MethodName Encrypt{SymmetricalEncryption, "Encrypt", 1};
const game::MethodName Decrypt{SymmetricalEncryption, "Decrypt", 1};
const game::ClassName CsvHashes{"Logic", "Logic", "CsvHashes"};
const game::MethodName OverallMd5{CsvHashes, "get_OverallMD5", 0};

std::string Hex(const std::vector<uint8_t> &bytes) {
    std::string text;
    for (uint8_t byte : bytes) {
        char two[3];
        std::snprintf(two, sizeof two, "%02x", byte);
        text += two;
    }
    return text;
}

std::vector<uint8_t> FromHex(const std::string &text) {
    std::vector<uint8_t> bytes;
    for (size_t i = 0; i + 1 < text.size(); i += 2) bytes.push_back((uint8_t)std::stoi(text.substr(i, 2), nullptr, 16));
    return bytes;
}

// Runs one check, a failure being any error it throws.
template <typename Body>
void Check(Report &report, const std::string &what, Body body) {
    Line line;
    line.What = what;
    try {
        auto [ok, detail] = body();
        line.Ok = ok;
        line.Detail = detail;
    } catch (const std::exception &error) {
        line.Detail = error.what();
    }
    report.Lines.push_back(std::move(line));
}

using Result = std::pair<bool, std::string>;

}  // namespace

bool Report::Ok() const {
    for (const Line &line : Lines) {
        if (!line.Ok) return false;
    }
    return true;
}

Report Run(const std::optional<std::string> &state) {
    Report report;
    // The index Start made: every kind of entry found, the runtime's helpers among them.
    game::IndexSummary index = game::Index();
    std::string held;
    bool whole = true;
    for (char kind : std::string("TMDFCHSG")) {
        int count = index.Entries.count(kind) ? index.Entries.at(kind) : 0;
        whole = whole && count > 0;
        held += (held.empty() ? "" : " ") + std::string(1, kind) + " " + std::to_string(count);
    }
    char seconds[32];
    std::snprintf(seconds, sizeof seconds, ", made in %.1f s", index.Seconds);
    report.Missing = game::MissingNames();
    report.Lines.push_back({"every name the library uses is in the build", report.Missing.empty(),
                            report.Missing.empty() ? "" : std::to_string(report.Missing.size()) + " missing"});
    report.Lines.push_back({"the name index made from the library", whole, held + seconds});

    // Test vectors only: the client's own keys are neither read nor printed.
    std::vector<uint8_t> abc = crypto::Md5({'a', 'b', 'c'});
    Check(report, "MD5", [&]() -> Result { return {Hex(abc) == "900150983cd24fb0d6963f7d28e17f72", Hex(abc)}; });
    Check(report, "the game's 32-bit hash through MD5", [&]() -> Result {
        int32_t hash = game::RunStatic<int32_t>(Calculate32BitHash, game::NewString("abc"));
        auto expected = (int32_t)(abc[0] | abc[1] << 8 | abc[2] << 16 | (uint32_t)abc[3] << 24);
        return {hash == expected, std::to_string(hash)};
    });
    std::vector<uint8_t> key = FromHex("2b7e151628aed2a6abf7158809cf4f3c"),
                         iv = FromHex("000102030405060708090a0b0c0d0e0f"),
                         plain = FromHex("6bc1bee22e409f96e93d7e117393172a");
    std::vector<uint8_t> cipher = crypto::Aes(true, key, iv, plain);
    Check(report, "AES-128-CBC (SP 800-38A F.2.1)",
          [&]() -> Result { return {Hex(cipher).substr(0, 32) == "7649abac8119b246cee98e9b12e9197d", ""}; });
    Check(report, "the game's encryption and decryption through AES", [&]() -> Result {
        game::Object *encryption = SymmetricalEncryption.Get().CreateNewInstance();
        game::Run<void>(NewEncryption, encryption, game::NewBytes(key), game::NewBytes(iv));
        std::vector<uint8_t> sealed =
            game::Bytes(game::Run<game::ByteArray *>(Encrypt, encryption, game::NewBytes(plain)));
        std::vector<uint8_t> opened =
            game::Bytes(game::Run<game::ByteArray *>(Decrypt, encryption, game::NewBytes(sealed)));
        return {sealed == cipher && opened == plain, ""};
    });
    Check(report, "RSA key and round trip", [&]() -> Result {
        std::vector<uint8_t> blob = crypto::NewKeyBlob();
        std::vector<uint8_t> session = FromHex("00112233445566778899aabbccddeeff");
        bool ok = blob.size() == 148 && crypto::DecryptWithKey(crypto::EncryptToKey(session)) == session;
        return {ok, std::to_string(blob.size()) + "-byte key blob"};
    });
    Check(report, "the startup key: found raw, in hex and in base64, not when changed", [&]() -> Result {
        crypto::StartupKey startup = crypto::ReadStartupKey();
        std::string fingerprint = crypto::StartupKeyFingerprint(startup);
        auto holds = [&](const std::vector<uint8_t> &bytes) {
            return crypto::HoldsStartupKey(startup, std::string("..") + std::string(bytes.begin(), bytes.end()) + "..");
        };
        std::string hex = Hex(startup.Iv), upper;
        for (char c : Hex(startup.Key)) upper += (char)std::toupper((unsigned char)c);
        std::string base64(4 * ((startup.Key.size() + 2) / 3) + 1, '\0');
        base64.resize(EVP_EncodeBlock(reinterpret_cast<unsigned char *>(base64.data()), startup.Key.data(),
                                      (int)startup.Key.size()));
        std::vector<uint8_t> changed = startup.Key;
        if (!changed.empty()) changed[changed.size() / 2] ^= 0x5a;
        std::vector<uint8_t> unrelated = FromHex("00112233445566778899aabbccddeeff");
        bool ok = startup.Key.size() >= 16 && startup.Iv.size() == 16 && fingerprint.size() == 12 &&
                  holds(startup.Key) && holds(startup.Iv) && holds({hex.begin(), hex.end()}) &&
                  holds({upper.begin(), upper.end()}) && holds({base64.begin(), base64.end()}) && !holds(changed) &&
                  !holds(unrelated);
        // The fingerprint only: never the key or the IV.
        return {ok, "fingerprint " + fingerprint};
    });
    Check(report, "the connection's delegates", [&]() -> Result {
        callbacks_glue::ConnectionDelegates made = callbacks_glue::NewConnectionDelegates();
        return {made.socialLoginFailed && made.connected, ""};
    });

    if (state) {
        Check(report, "the client on the data tables in " + *state + "/csv", [&]() -> Result {
            if (!fs::exists(fs::path(*state) / "csv")) return {false, "no csv folder"};
            // LogicCallbacks.Instance is set before the client is made, and handed back after.
            game::Handle previousInstance(names::CallbacksInstance.Read<game::Object *>(nullptr));
            game::Handle previousApp(names::ApplicationInstance.Read<game::Object *>(nullptr));
            Callbacks *previous = Callbacks::InUse();
            bool made = false;
            std::string checksum;
            {
                Callbacks callbacks(*state + "/csv");
                callbacks.Use();
                game::Handle app(client::NewApp(*state));
                made = app.Get() != nullptr;
                checksum = Hex(
                    game::Bytes(game::Run<game::ByteArray *>(OverallMd5, CsvHashes.Get().CreateNewObjectParameters())));
                if (previous) previous->Use();
            }
            names::CallbacksInstance.Write(nullptr, previousInstance.Get());
            names::ApplicationInstance.Write(nullptr, previousApp.Get());
            return {made && checksum.size() == 32, "tables checksum " + checksum};
        });
    }
    return report;
}

}  // namespace hslabs::selfcheck
