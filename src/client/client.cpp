#include <hslabs/unstable/client/client.hpp>
#include <hslabs/unstable/events.hpp>
#include <hslabs/unstable/forecast.hpp>

#include <hslabs/unstable/callbacks_glue.hpp>
#include <hslabs/common/account.hpp>
#include <hslabs/common/dotnet_format.hpp>
#include <hslabs/unstable/game_names.hpp>

#include <array>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <mutex>
#include <random>
#include <sys/stat.h>
#include <unistd.h>
#include <stdexcept>

namespace hslabs::unstable::client {

namespace fs = std::filesystem;
using namespace std::chrono_literals;

constexpr Seconds LinkWait = 60s;
constexpr Seconds LinkStarWait = 20s;

const game::ClassName AccountProvider{"client_lib", "client_lib", "AccountInfoProvider"};
const game::MethodName HasAccountInfo{AccountProvider, "hasAccountInfo", 1};
const game::ClassName FolderAccounts{"client_lib", "client_lib", "CustomFolderAccountInfoProvider"};
const game::MethodName NewFolderAccounts{FolderAccounts, ".ctor", 1};
const game::MethodName GetAccountId{FolderAccounts, "getAccountId", 1};
const game::MethodName GetPassword{FolderAccounts, "getPassword", 1};
const game::MethodName SaveAccountInfo{FolderAccounts, "saveAccountInfo", 3};
const game::MethodName NewApplication{names::ClientApplication, ".ctor", 2};
const game::FieldName CurrentAccountProvider{names::ClientApplication, "CurrentAccountInfoProvider"};
const game::FieldName AppPlatform{names::ClientApplication, "AppPlatform"};
const game::FieldName AppLocale{names::ClientApplication, "AppLocale"};
const game::MethodName ConnectToServer{names::ClientApplication, "ConnectToGameServer", 2};
const game::MethodName SendMessageToServer{names::ClientApplication, "SendMessageToServer", 1};
const game::MethodName Update{names::ClientApplication, "Update", 1};
const game::MethodName Shutdown{names::ClientApplication, "Shutdown", 0};
const game::FieldName PendingAccount{names::ClientApplication, "PendingAccount"};
const game::FieldName PendingAccountName{names::ClientApplication, "PendingAccountName"};
const game::FieldName ApplicationModeManager{names::ClientApplication, "m_modeManager"};
const game::FieldName InTransition{names::ClientApplication, "m_inTransition"};
const game::ClassName ModeManager{"client_lib", "client_lib", "ModeManager"};
const game::MethodName VisitSystem{ModeManager, "visitSystem", 1};
const game::MethodName CancelTransition{ModeManager, "CancelTransition", 0};
const game::ClassName Account{"Logic", "Logic", "LogicAccount"};
const game::FieldName AccountId{Account, "m_Id"};
const game::FieldName AccountPassword{Account, "m_password"};
const game::ClassName Platform{"Logic", "Logic", "LogicPlatform"};
const game::MethodName PlatformAndroid{Platform, "get_Android", 0};
const game::FieldName LoginId{messages::RequestLogin.Class(), "Id"};
const game::FieldName LoginLocale{messages::RequestLogin.Class(), "locale"};
const game::FieldName LoginPassword{messages::RequestLogin.Class(), "Password"};
const game::FieldName LoginPlatform{messages::RequestLogin.Class(), "Platform"};
const game::FieldName NewAccountName{messages::RequestNewAccount.Class(), "requestedName"};
const game::FieldName NewAccountLocale{messages::RequestNewAccount.Class(), "locale"};
const game::FieldName NewAccountPlatform{messages::RequestNewAccount.Class(), "Platform"};
const game::FieldName LinkCode{messages::LinkToDeviceWithCode.Class(), "Code"};
const game::FieldName SocialSteamTicket{messages::TryLoginWithSocialInfo.Class(), "SteamTicket"};
const game::FieldName SocialLocale{messages::TryLoginWithSocialInfo.Class(), "locale"};
const game::ClassName CsvHashes{"Logic", "Logic", "CsvHashes"};
const game::MethodName OverallMd5{CsvHashes, "get_OverallMD5", 0};
const game::ClassName DataTables{"Logic", "Logic", "LogicDataTables"};
const game::FieldName DataTablesInstance{DataTables, "Instance"};
const game::FieldName DefaultNames{DataTables, "m_lstPlayerDefaultNamesData"};
const game::ClassName LogicData{"Logic", "Logic", "LogicData"};
const game::MethodName DataName{LogicData, "get_Name", 0};
const game::ClassName ResultCodes{messages::LoginResult.Class(), "ResultCodes"};
const game::FieldName UnknownAccount{ResultCodes, "LoginFailed_UnknownAccount"};
const game::FieldName VersionTooOld{ResultCodes, "LoginFailed_VersionTooOld"};
const game::FieldName InternalServerError{ResultCodes, "LoginFailed_InternalServerError"};
const game::FieldName AccountBanned{ResultCodes, "LoginFailed_AccountBanned"};
const game::FieldName CsvMismatch{ResultCodes, "LoginFailed_CsvMismatch"};
const game::FieldName ServerMaintenance{ResultCodes, "LoginFailed_ServerMaintenance"};
const game::FieldName VersionTooNew{ResultCodes, "LoginFailed_VersionTooNew"};
const game::ClassName StringClass{"mscorlib", "System", "String"};
const game::MethodName Substring{StringClass, "Substring", {"System.Int32", "System.Int32"}};

// System.Guid's 16 bytes, as the runtime keeps one in a field or passes one by value.
struct GuidValue {
    std::array<uint8_t, 16> bytes;
};

GuidValue ToGuid(const std::string &text) {
    std::optional<dotnet::Guid> guid = dotnet::ParseGuid(text);
    if (!guid) throw std::invalid_argument("an account's password is not a GUID");
    return {guid->bytes};
}

// What the client calls once it has connected or its social login has failed, on its connection thread. Set for one
// connection at a time, and holding no game object.
std::mutex connectionLock;
std::function<void()> onSocialLoginFailed;
std::function<void(int)> onConnected;

template <typename F>
void Guarded(const char *what, F &&code) {
    try {
        code();
    } catch (const std::exception &error) {
        log::Line(std::string("LOCAL: ") + what + " failed: " + error.what());
    }
}

game::Object *NewApp(const std::string &state) {
    game::Object *app = names::ClientApplication.Get().CreateNewInstance();
    game::Invoke([&] { NewApplication.As<void>()[app](false, game::NewString(state)); });
    return app;
}

game::Object *NewAccounts(const std::string &folder) {
    game::Object *accounts = FolderAccounts.Get().CreateNewInstance();
    game::Invoke([&] { NewFolderAccounts.As<void>()[accounts](game::NewString(folder)); });
    return accounts;
}

bool HasAccount(game::Object *accounts) {
    return game::Call([&] { return HasAccountInfo.As<bool>()[accounts](0); });
}

std::string AccountFolder(const std::string &state) {
    static std::mutex lock;
    static std::optional<std::string> folder;
    std::lock_guard guard(lock);
    std::optional<account::Login> login = account::Given();
    if (!login) return state;
    if (folder) return *folder;
    const char *temporary = std::getenv("TMPDIR");
    fs::path made =
        fs::path(temporary && *temporary ? temporary : "/tmp") / ("hslabs-account-" + std::to_string(getpid()));
    fs::create_directories(made);
    fs::permissions(made, fs::perms::owner_all, fs::perm_options::replace);
    game::Handle accounts(NewAccounts(made.string()));
    // hasAccountInfo also reads login.info, which saveAccountInfo needs to have done before it can write it.
    if (!HasAccount(accounts.Get())) {
        GuidValue password = ToGuid(login->Password);
        game::Invoke([&] { SaveAccountInfo.As<void>()[accounts.Get()](0, login->Id, password); });
    }
    folder = made.string();
    return *folder;
}

game::Object *OpenAccount(const std::string &state) { return NewAccounts(AccountFolder(state)); }

bool AccountGiven(const std::string &state) {
    return account::Given().has_value() || fs::exists(fs::path(state) / "login.info");
}

std::string Password(game::Object *accounts) {
    return game::Text(game::Call([&] { return GetPassword.As<game::String *>()[accounts](0); }));
}

void Send(game::Object *app, game::Object *message) {
    game::Invoke([&] { SendMessageToServer.As<void>()[app](message); });
}

game::Object *NewMessage(const messages::MessageClass &type) {
    game::Object *message = type.Class().Get().CreateNewObjectParameters();
    if (!message) throw std::runtime_error("could not make a " + type.Class().Describe());
    return message;
}

game::Object *LoginRequest(game::Object *accounts, int serverIndex) {
    game::Object *request = NewMessage(messages::RequestLogin);
    LoginId.Write(request, game::Call([&] { return GetAccountId.As<int64_t>()[accounts](serverIndex); }));
    game::String *password = game::Call([&] { return GetPassword.As<game::String *>()[accounts](serverIndex); });
    LoginPassword.Write(request, ToGuid(game::Text(password)));
    LoginLocale.Write(request, AppLocale.Read<game::String *>(nullptr));
    LoginPlatform.Write(request, AppPlatform.Read<uint8_t>(nullptr));
    return request;
}

// Connects; `connected` sends the first message once the connection is up.
void Connect(game::Object *app, Callbacks &callbacks, std::function<void(int)> connected) {
    ConnectToGameServer(
        app, [&callbacks] { callbacks.OnServerConnectionLost(SocialLoginFailed); }, std::move(connected));
}

// Connects, then logs in as the game's standalone build does once connected
// (LoginFlow_NonSteamStandalone.OnConnectionToServerSucceeded).
void ConnectAndLogIn(game::Object *app, game::Object *accounts, Callbacks &callbacks) {
    Connect(app, callbacks, [app, accounts](int serverIndex) { Send(app, LoginRequest(accounts, serverIndex)); });
}

// The game's goodbye when it closes itself after inactivity (Game.UpdateInactivityTimer), then the connection
// thread's end. The game never says goodbye once the server has ended the login (Game.OnLostConnection sets
// m_connectionLost), so callers skip Leave when the callbacks hold a LostReason.
void ShutDown(game::Object *app) {
    game::Invoke([&] { Shutdown.As<void>()[app](); });
    EndConnection();
}

void Leave(game::Object *app) {
    Send(app, NewMessage(messages::ClientRequestsDisconnect));
    ::hslabs::unstable::game::Sleep(500ms);
    ShutDown(app);
}

bool SendCommand(game::Object *app, game::Object *command) {
    static const game::MethodName SendClientCommand{names::ClientApplication, "SendClientCommand", 2};
    // Orders are sent in the program's step, as the UI's input is handled, never from an event's listener.
    if (events::Dispatching()) {
        log::Line("LOCAL: an order was sent from an event's listener: not sent");
        return false;
    }
    if (const forecast::Scheduling *scheduling = forecast::Scheduling::Active()) {
        std::optional<std::string> refusal = forecast::Schedule(scheduling->Copy(), scheduling->Player(), command);
        scheduling->Refused(refusal);
        return !refusal;
    }
    return game::Run<bool>(SendClientCommand, app, command, false);
}

struct Codes {
    int unknownAccount, versionTooOld, internalServerError, accountBanned, csvMismatch, serverMaintenance,
        versionTooNew;
};

const Codes &ResultCode() {
    static const Codes codes{
        UnknownAccount.Constant<int>(), VersionTooOld.Constant<int>(), InternalServerError.Constant<int>(),
        AccountBanned.Constant<int>(),  CsvMismatch.Constant<int>(),   ServerMaintenance.Constant<int>(),
        VersionTooNew.Constant<int>(),
    };
    return codes;
}

// A login refusal no retry cures: an account the server does not know, a client version it will not take, a ban.
bool IsRefusal(std::optional<int> reason) {
    const Codes &c = ResultCode();
    return reason && (*reason == c.unknownAccount || *reason == c.versionTooOld || *reason == c.accountBanned ||
                      *reason == c.versionTooNew);
}

void ConnectToGameServer(game::Object *app, std::function<void()> socialLoginFailed,
                         std::function<void(int)> connected) {
    {
        ::hslabs::unstable::game::LockGuard guard(connectionLock);
        onSocialLoginFailed = std::move(socialLoginFailed);
        onConnected = std::move(connected);
    }
    callbacks_glue::ConnectionDelegates delegates = callbacks_glue::NewConnectionDelegates();
    game::Invoke([&] { ConnectToServer.As<void>()[app](delegates.socialLoginFailed, delegates.connected); });
}

void EndConnection() {
    ::hslabs::unstable::game::LockGuard guard(connectionLock);
    onSocialLoginFailed = nullptr;
    onConnected = nullptr;
}

bool IsMaintenance(std::optional<int> reason) {
    return reason && (*reason == ResultCode().serverMaintenance || *reason == 107);
}

bool IsFinal(std::optional<int> reason) {
    return IsRefusal(reason) || (reason && (*reason == 103 || *reason == SocialLoginFailed));
}

std::string Describe(std::optional<int> reason) {
    if (!reason) return "no reason given";
    int r = *reason;
    const Codes &c = ResultCode();
    if (r == SocialLoginFailed) return "social login failed";
    if (r == -2 || r == -1) return "no connection to the server";
    if (r == c.unknownAccount) return "the server knows no such account";
    if (r == c.versionTooOld) return "the client is older than the server";
    if (r == c.internalServerError) return "server error";
    if (r == c.accountBanned) return "the account is banned";
    if (r == c.csvMismatch) return "the data tables differ from the server's";
    if (r == c.serverMaintenance || r == 107) return "server maintenance";
    if (r == c.versionTooNew) return "the client is newer than the server";
    if (r == 102) return "disconnected for inactivity";
    if (r == 103) return "the account logged in on another device";
    if (r == 104) return "out of sync with the server";
    if (r == 109) return "the server is under heavy load";
    if (r == 110) return "the server ends every login after 6 hours";
    if (r >= 100) return "disconnected by the server, reason " + std::to_string(r - 100);
    return "code " + std::to_string(r);
}

// A name from the game's list of default player names, cut as LoginFlow_NonSteamStandalone.StartNewGame cuts it.
std::string DefaultName() {
    game::Object *tables = DataTablesInstance.Read<game::Object *>(nullptr);
    auto list = DefaultNames.Read<game::List<game::Object *> *>(tables);
    if (!list || list->size <= 0) throw std::runtime_error("the data tables hold no default player names");
    std::random_device seed;
    std::uniform_int_distribution<int> pick(0, list->size - 1);
    game::Object *entry = list->items->m_Items[pick(seed)];
    game::String *name = game::Call([&] { return DataName.As<game::String *>()[entry](); });
    if (name && name->length >= 16) {
        name = game::Call([&] { return Substring.As<game::String *>()[name](0, 15); });
    }
    return game::Text(name);
}

// Asks the server for a new account, as the standalone build starts a new game (LoginFlow_NonSteamStandalone.
// StartNewGame); the client saves its login with its account store once logged in (ClientApplication.OnLoggedIn).
void AskForNewAccount(game::Object *app) {
    game::Object *request = NewMessage(messages::RequestNewAccount);
    NewAccountLocale.Write(request, AppLocale.Read<game::String *>(nullptr));
    NewAccountPlatform.Write(request, AppPlatform.Read<uint8_t>(nullptr));
    NewAccountName.Write(request, game::NewString(DefaultName()));
    Send(app, request);
}

int Link(const std::string &state, const std::string &code, Callbacks &callbacks, const std::atomic<bool> &stop) {
    std::string loginFile = state + "/login.info";
    // As the game's link dialog reads a code (LinkDeviceDialog.OnSubmitCodeClicked).
    std::string cleaned;
    for (char c : code) {
        if (c != ' ') cleaned += (char)std::tolower((unsigned char)c);
    }
    // The game links a client with no account only with a Steam login ticket (LoginFlow_Steam.
    // RetrieveExistingGameWithCode); without one the server answers GenericServerError. So the client links as a
    // logged-in client does (LinkDeviceDialog.OnSubmitCodeClicked), from a spare account of its own. The spare is made
    // once, as the standalone build starts a new game (LoginFlow_NonSteamStandalone.StartNewGame), and its login is
    // kept in <state>/spare for later attempts.
    std::string spareFolder = state + "/spare";
    fs::create_directories(spareFolder);
    // A first attempt can end with the server sending newer data tables, after which the client starts again.
    for (int attempt = 1; attempt <= 3 && !stop; attempt++) {
        callbacks.Reset();
        game::Handle app(NewApp(state));
        game::Handle accounts(NewAccounts(state));
        game::Handle spare(NewAccounts(spareFolder));
        // hasAccountInfo also reads login.info, which saveAccountInfo needs to have done before it can write it.
        if (HasAccount(accounts.Get())) {
            log::Line(loginFile + " already holds an account; remove it to link another");
            return 1;
        }
        bool spareExists = HasAccount(spare.Get());
        // ClientApplication.OnLoggedIn saves the account it logs in to with this provider.
        CurrentAccountProvider.Write(nullptr, spare.Get());
        log::Line(spareExists ? "logging in to the spare account" : "making the spare account");
        game::Object *appObject = app.Get(), *spareObject = spare.Get();
        Connect(app.Get(), callbacks, [appObject, spareObject, spareExists](int serverIndex) {
            if (spareExists) {
                Send(appObject, LoginRequest(spareObject, serverIndex));
                return;
            }
            AskForNewAccount(appObject);
        });
        Ticker ticker(app.Get());
        std::optional<std::string> failure;
        bool linked = false, codeSent = false;
        std::optional<Seconds> loggedInAt;
        while (!linked && !failure && !callbacks.ReloadRequested() && !stop) {
            ticker.Step();
            if (callbacks.LoggedIn() && !loggedInAt) loggedInAt = ticker.Elapsed();
            // A code sent as soon as the login result arrives is answered MustLoginBeforeAccountLink; the game's link
            // dialog is reached from a loaded star, so the code waits for the account's star to load.
            if (!codeSent && loggedInAt &&
                (callbacks.StarsLoaded() > 0 || ticker.Elapsed() - *loggedInAt > LinkStarWait)) {
                game::Object *request = NewMessage(messages::LinkToDeviceWithCode);
                LinkCode.Write(request, game::NewString(cleaned));
                Send(app.Get(), request);
                codeSent = true;
            }
            // The server answers with the account the code belongs to (LogicMessageFoundOtherBoundAccount). The game
            // saves it once the player agrees to switch (ClientApplication.SwitchToPendingAccount); here it goes to
            // login.info, and the spare's login stays in its own folder.
            if (game::Object *found = PendingAccount.Read<game::Object *>(app.Get())) {
                int64_t id = AccountId.Read<int64_t>(found);
                GuidValue password = AccountPassword.Read<GuidValue>(found);
                game::Invoke([&] { SaveAccountInfo.As<void>()[accounts.Get()](0, id, password); });
                std::string name = game::Text(PendingAccountName.Read<game::String *>(app.Get()));
                PendingAccount.Write<game::Object *>(app.Get(), nullptr);
                log::Line("the code belongs to " + name);
                linked = true;
            } else if (auto refusal = callbacks.LinkRefusal()) {
                failure = "the server refused: " + *refusal;
            } else if (auto reason = callbacks.LostReason()) {
                failure = "the connection ended: " + Describe(reason);
            } else if (ticker.Elapsed() > LinkWait) {
                failure = "no answer from the server within " + std::to_string((int)LinkWait.count()) + " s";
            }
            ::hslabs::unstable::game::Sleep(5ms);
        }
        if (!callbacks.LostReason()) {
            Leave(app.Get());
        } else {
            ShutDown(app.Get());
        }
        if (linked) {
            log::Line("linked: " + loginFile + " holds the account");
            return 0;
        }
        if (failure) {
            log::Line(*failure);
            return 1;
        }
        if (callbacks.ReloadRequested()) log::Line("trying again with the server's data tables");
    }
    return 1;
}

int CreateAccount(const std::string &state, Callbacks &callbacks, const std::atomic<bool> &stop) {
    std::string loginFile = state + "/login.info";
    // A first attempt can end with the server sending newer data tables, after which the client starts again; by
    // then the login may be saved, and the next attempt logs in with it.
    for (int attempt = 1; attempt <= 3 && !stop; attempt++) {
        callbacks.Reset();
        game::Handle app(NewApp(state));
        game::Handle accounts(NewAccounts(state));
        bool exists = HasAccount(accounts.Get());
        if (exists && attempt == 1) {
            log::Line(loginFile + " already holds an account; remove it to make another");
            return 1;
        }
        // ClientApplication.OnLoggedIn saves the account it logs in to with this provider.
        CurrentAccountProvider.Write(nullptr, accounts.Get());
        log::Line(exists ? "logging in to the new account" : "making a new account");
        game::Object *appObject = app.Get(), *accountsObject = accounts.Get();
        Connect(app.Get(), callbacks, [appObject, accountsObject, exists](int serverIndex) {
            if (exists) {
                Send(appObject, LoginRequest(accountsObject, serverIndex));
            } else {
                AskForNewAccount(appObject);
            }
        });
        Ticker ticker(app.Get());
        std::optional<std::string> failure;
        bool made = false;
        std::optional<Seconds> loggedInAt;
        while (!made && !failure && !callbacks.ReloadRequested() && !stop) {
            ticker.Step();
            if (callbacks.LoggedIn() && !loggedInAt) loggedInAt = ticker.Elapsed();
            // As a new game does, the client stays until the new star has loaded.
            if (loggedInAt && (callbacks.StarsLoaded() > 0 || ticker.Elapsed() - *loggedInAt > LinkStarWait)) {
                made = true;
            } else if (auto reason = callbacks.LostReason()) {
                failure = "the connection ended: " + Describe(reason);
            } else if (ticker.Elapsed() > LinkWait) {
                failure = "no answer from the server within " + std::to_string((int)LinkWait.count()) + " s";
            }
            ::hslabs::unstable::game::Sleep(5ms);
        }
        if (!callbacks.LostReason()) {
            Leave(app.Get());
        } else {
            ShutDown(app.Get());
        }
        if (made && HasAccount(accounts.Get())) {
            log::Line("made a new account: " + loginFile + " holds it");
            return 0;
        }
        if (made) failure = "logged in, but the client saved no login";
        if (failure) {
            log::Line(*failure);
            return 1;
        }
        if (callbacks.ReloadRequested()) log::Line("trying again with the server's data tables");
    }
    return 1;
}

// The login message of the game's Steam build: the Steam login ticket and the locale, the only fields it sets
// (LoginFlow_Steam.WaitForSteamAuthentication).
game::Object *SteamLoginRequest(const std::vector<uint8_t> &ticket) {
    game::Object *request = NewMessage(messages::TryLoginWithSocialInfo);
    SocialSteamTicket.Write(request, game::NewBytes(ticket));
    SocialLocale.Write(request, AppLocale.Read<game::String *>(nullptr));
    return request;
}

int SignInWithSteamTicket(const std::string &state, const std::vector<uint8_t> &ticket, Callbacks &callbacks,
                          const std::atomic<bool> &stop) {
    std::string loginFile = state + "/login.info";
    if (ticket.empty() || ticket.size() > SteamTicketLimit) {
        log::Line("a Steam login ticket holds 1 to " + std::to_string(SteamTicketLimit) + " bytes");
        return 1;
    }
    // A first attempt can end with the server sending newer data tables, after which the client starts again and
    // sends the ticket again, as the game's Steam build does on each start.
    for (int attempt = 1; attempt <= 3 && !stop; attempt++) {
        callbacks.Reset();
        game::Handle app(NewApp(state));
        game::Handle accounts(NewAccounts(state));
        // hasAccountInfo also reads login.info, which saveAccountInfo needs to have done before it can write it.
        if (HasAccount(accounts.Get())) {
            if (attempt > 1) {
                log::Line("signed in: " + loginFile + " holds the account");
                return 0;
            }
            log::Line(loginFile + " already holds an account; remove it to sign in to another");
            return 1;
        }
        // ClientApplication.OnLoggedIn saves the account it logs in to with this provider.
        CurrentAccountProvider.Write(nullptr, accounts.Get());
        log::Line("signing in with the Steam login ticket");
        game::Object *appObject = app.Get();
        Connect(app.Get(), callbacks, [appObject, &ticket](int) { Send(appObject, SteamLoginRequest(ticket)); });
        Ticker ticker(app.Get());
        std::optional<std::string> failure;
        bool signedIn = false;
        std::optional<Seconds> loggedInAt;
        while (!signedIn && !failure && !callbacks.ReloadRequested() && !stop) {
            ticker.Step();
            if (callbacks.LoggedIn() && !loggedInAt) loggedInAt = ticker.Elapsed();
            // As the game does after a login, the client stays until the account's star has loaded.
            if (loggedInAt && (callbacks.StarsLoaded() > 0 || ticker.Elapsed() - *loggedInAt > LinkStarWait)) {
                signedIn = true;
            } else if (auto refusal = callbacks.LinkRefusal()) {
                failure = "the server refused: " + *refusal;
            } else if (auto reason = callbacks.LostReason()) {
                failure = reason == ResultCode().unknownAccount
                              ? "the server knows no account bound to this Steam account"
                              : "the connection ended: " + Describe(reason);
            } else if (ticker.Elapsed() > LinkWait) {
                failure = "no answer from the server within " + std::to_string((int)LinkWait.count()) + " s";
            }
            ::hslabs::unstable::game::Sleep(5ms);
        }
        if (!callbacks.LostReason()) {
            Leave(app.Get());
        } else {
            ShutDown(app.Get());
        }
        if (signedIn && HasAccount(accounts.Get())) {
            log::Line("signed in: " + loginFile + " holds the account");
            return 0;
        }
        if (signedIn) failure = "logged in, but the client saved no login";
        if (failure) {
            log::Line(*failure);
            return 1;
        }
        if (callbacks.ReloadRequested()) log::Line("trying again with the server's data tables");
    }
    return 1;
}

std::optional<account::Login> ReadAccount(const std::string &state) {
    // The account store logs what it reads through the client's application: with none made yet, an application of
    // this call's own, which never connects, is made for it and shut down after.
    // The application loads the data tables, so a folder without them, or without a login, is answered first.
    if (!fs::exists(fs::path(state) / "login.info")) {
        log::Line(state + "/login.info holds no account the client can read");
        return std::nullopt;
    }
    game::Handle own;
    if (!names::ApplicationInstance.Read<game::Object *>(nullptr)) {
        if (!fs::exists(fs::path(state) / "csv")) {
            log::Line("reading " + state + "/login.info needs the game's data tables in " + state + "/csv");
            return std::nullopt;
        }
        own = game::Handle(NewApp(state));
    }
    struct ShutDownOwn {
        game::Handle &app;
        ~ShutDownOwn() {
            if (app.Get()) ShutDown(app.Get());
        }
    } shutDown{own};
    game::Handle accounts(NewAccounts(state));
    if (!HasAccount(accounts.Get())) {
        log::Line(state + "/login.info holds no account the client can read");
        return std::nullopt;
    }
    account::Login login;
    login.Id = game::Call([&] { return GetAccountId.As<int64_t>()[accounts.Get()](0); });
    login.Password = Password(accounts.Get());
    if (!account::Parse(account::Format(login))) {
        log::Line(state + "/login.info holds an account this library cannot write as text");
        return std::nullopt;
    }
    return login;
}

int ExportAccount(const std::string &state, const std::string &file) {
    std::optional<account::Login> read = ReadAccount(state);
    if (!read) return 1;
    const account::Login &login = *read;
    // To standard output only, never the log, which may be kept or sent on.
    if (file.empty()) {
        std::cout << account::Format(login) << std::endl;
        return std::cout ? 0 : 1;
    }
    // Made readable by its owner before the login goes in.
    {
        std::ofstream create(file, std::ios::trunc);
        if (!create) {
            log::Line("cannot write " + file);
            return 1;
        }
    }
    ::chmod(file.c_str(), S_IRUSR | S_IWUSR);
    std::ofstream out(file, std::ios::trunc);
    out << account::Format(login) << "\n";
    if (!out.flush()) {
        log::Line("cannot write " + file);
        return 1;
    }
    log::Line("wrote the account in " + state + "/login.info to " + file);
    return 0;
}

}  // namespace hslabs::unstable::client

// What the client calls once it has connected or its social login has failed, on its connection thread.
namespace hslabs::unstable::callbacks_glue {

void SocialLoginFailed() {
    std::function<void()> handler;
    {
        ::hslabs::unstable::game::LockGuard guard(client::connectionLock);
        handler = client::onSocialLoginFailed;
    }
    if (handler) client::Guarded("the social login callback", handler);
}

void Connected(int serverIndex) {
    std::function<void(int)> handler;
    {
        ::hslabs::unstable::game::LockGuard guard(client::connectionLock);
        handler = client::onConnected;
    }
    if (handler) client::Guarded("the login after connecting", [&] { handler(serverIndex); });
}

}  // namespace hslabs::unstable::callbacks_glue
