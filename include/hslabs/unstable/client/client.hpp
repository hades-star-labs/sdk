// The game's own client, headless: ClientApplication (client_lib) and Logic run with no screen. Making a client and
// its account store, connecting and logging in as the game's standalone build does, linking a device from a code,
// sending messages and commands, leaving, and the ticker that drives the client as the game's front end does each
// frame. What a login may send is up to the program (callbacks_glue::GateSending).
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/client/callbacks.hpp>
#include <hslabs/unstable/game.hpp>
#include <hslabs/common/account.hpp>
#include <hslabs/common/log.hpp>
#include <hslabs/unstable/client/messages.hpp>
#include <hslabs/unstable/client/outcomes.hpp>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace hslabs::unstable::client {

using Clock = std::chrono::steady_clock;
using Seconds = std::chrono::duration<double>;

/// onServerConnectionLost's reason for a failed social login; the game's own codes are listed in Describe.
inline constexpr int SocialLoginFailed = -3;

/// ClientApplication.ConnectToGameServer, with this program's code in place of the game's two callbacks, which the
/// client calls on its connection thread. One connection at a time: EndConnection drops them.
void ConnectToGameServer(game::Object *app, std::function<void()> onSocialLoginFailed,
                         std::function<void(int)> onConnected);
void EndConnection();

/// A login refusal no retry cures: an account the server does not know, a client version it will not take, a ban.
bool IsRefusal(std::optional<int> reason);
/// A reason connecting again would not help, or would take the account from whoever is playing it.
bool IsFinal(std::optional<int> reason);
/// Maintenance, as a login result or a disconnect reason (100 plus 7).
bool IsMaintenance(std::optional<int> reason);
/// Login result codes (LogicMessageLoginResult.ResultCodes), 100 plus a LogicMessageDisconnectForReason reason, and
/// network failures, as the game's connection dialog reads them.
std::string Describe(std::optional<int> reason);

/// A client whose data tables and account files are in the folder `state`.
game::Object *NewApp(const std::string &state);
/// The account store of a folder (its login.info), and whether it holds an account.
game::Object *NewAccounts(const std::string &folder);
bool HasAccount(game::Object *accounts);
/// The folder whose login.info the client logs in with: `state`, or, when the environment gives a login
/// (account::Given: HSLABS_ACCOUNT or HSLABS_ACCOUNT_FILE), a folder of the process's own under $TMPDIR (or /tmp),
/// where the login is saved as the game saves one. Throws std::runtime_error when the given login is not one.
std::string AccountFolder(const std::string &state);
/// The account store a client logs in with (NewAccounts(AccountFolder(state))).
game::Object *OpenAccount(const std::string &state);
/// Whether there is an account to log in with: given in the environment, or in <state>/login.info.
bool AccountGiven(const std::string &state);
/// The account's password as login.info holds it, for a program to keep out of what it records.
std::string Password(game::Object *accounts);
game::Object *NewMessage(const messages::MessageClass &type);
/// ClientApplication.SendMessageToServer.
void Send(game::Object *app, game::Object *message);
/// ClientApplication.SendClientCommand: the client's own checks, then the command to the server.
bool SendCommand(game::Object *app, game::Object *command);
/// The login message for the store's account on a server (LoginFlow_NonSteamStandalone).
game::Object *LoginRequest(game::Object *accounts, int serverIndex);
/// Connects; `connected` sends the first message once the connection is up.
void Connect(game::Object *app, Callbacks &callbacks, std::function<void(int)> connected);
/// Connects, then logs in as the game's standalone build does once connected
/// (LoginFlow_NonSteamStandalone.OnConnectionToServerSucceeded).
void ConnectAndLogIn(game::Object *app, game::Object *accounts, Callbacks &callbacks);
/// The game's goodbye when it closes itself after inactivity (Game.UpdateInactivityTimer), then the connection
/// thread's end. The game never says goodbye once the server has ended the login (Game.OnLostConnection sets
/// m_connectionLost), so callers skip Leave when the callbacks hold a LostReason.
void ShutDown(game::Object *app);
void Leave(game::Object *app);
/// Writes <state>/login.info from a Link Device code the game shows on the account, linking from a spare account kept
/// in <state>/spare. Gives up when `stop` is set. Returns 0 once linked.
int Link(const std::string &state, const std::string &code, Callbacks &callbacks, const std::atomic<bool> &stop);
/// Makes a new account, as the game's standalone build starts a new game, and writes its login to <state>/login.info.
/// The server makes a new player, with a name from the game's list of default names. Refuses when <state>/login.info
/// holds an account already. Gives up when `stop` is set. Returns 0 once made.
int CreateAccount(const std::string &state, Callbacks &callbacks, const std::atomic<bool> &stop);
/// The longest Steam login ticket the game takes: the buffer its Steam client asks Steam to fill
/// (GameSteamClient.Initialize).
inline constexpr size_t SteamTicketLimit = 1024;
/// Signs in to the account bound to a Steam account, as the game's Steam build logs in once connected
/// (LoginFlow_Steam.OnConnectionToServerSucceeded), with a login ticket Steam gave the game for that account, and
/// writes its login to <state>/login.info. Never makes an account. Refuses when <state>/login.info holds an account
/// already. Gives up when `stop` is set. Returns 0 once signed in and saved.
int SignInWithSteamTicket(const std::string &state, const std::vector<uint8_t> &ticket, Callbacks &callbacks,
                          const std::atomic<bool> &stop);
/// The account in <state>/login.info, or nothing when it holds none the client can read or none this library can write
/// as text.
std::optional<account::Login> ReadAccount(const std::string &state);
/// Writes the account in <state>/login.info as `<account id>:<password>` (account::Format), for a program to be given
/// it in HSLABS_ACCOUNT or HSLABS_ACCOUNT_FILE: to `file`, readable by its owner only, or, when `file` is empty, to
/// standard output, never the log. Returns 0 once written.
int ExportAccount(const std::string &state, const std::string &file);

/// The client's account store, its platform setting and the game's value for Android, which the client runs as.
extern const game::FieldName CurrentAccountProvider;
extern const game::FieldName AppPlatform;
extern const game::MethodName PlatformAndroid;
extern const game::MethodName Update;

inline constexpr Seconds StallLimit = std::chrono::seconds(5);

/// Calls ClientApplication.Update as the game's front end does each frame, with the seconds since the last call. Each
/// call handles at most one message from the server, ticks the star up to the server's latest checkpoint and sends the
/// checksum the server asks for each turn. After each, `afterUpdate` (a program's own work on the client's thread),
/// then the commands' outcomes (outcomes::Check).
class Ticker {
public:
    /// A ticker for the client `app`, calling `afterUpdate` after each update.
    explicit Ticker(game::Object *app, std::function<void(game::Object *app)> afterUpdate = {})
        : app_(app), afterUpdate_(std::move(afterUpdate)) {}

    /// The time since the ticker was made.
    Seconds Elapsed() const { return Clock::now() - start_; }

    /// One frame: the update, then `afterUpdate` and the outcomes.
    void Step() {
        auto now = Clock::now();
        Seconds gap = now - last_;
        if (stepped_ && gap > StallLimit) {
            char text[64];
            std::snprintf(text, sizeof text, "%.1f", gap.count());
            log::Line(std::string("LOCAL: the client stalled for ") + text + " s");
        }
        last_ = now;
        stepped_ = true;
        try {
            game::Invoke([&] { Update.As<void>()[app_]((float)gap.count()); });
            if (afterUpdate_) afterUpdate_(app_.Get());
            outcomes::Check();
        } catch (const std::exception &error) {
            if (++errors_ <= 20) log::Line(std::string("error in the client's update: ") + error.what());
        }
    }

private:
    game::Ref app_;
    std::function<void(game::Object *)> afterUpdate_;
    Clock::time_point start_ = Clock::now();
    Clock::time_point last_ = start_;
    bool stepped_ = false;
    int errors_ = 0;
};

}  // namespace hslabs::unstable::client
