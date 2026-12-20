// The C API's client: starting the runtime, opening a client on a state folder, connecting, the frame step, the
// connection's state, visiting a star, leaving and linking a device (hslabs.h).
#include "capi_client.hpp"
#include <hslabs/client/client.hpp>
#include <hslabs/unstable/crypto.hpp>
#include <hslabs/unstable/game_names.hpp>
#include <hslabs.h>
#include <hslabs/client/outcomes.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <exception>
#include <string>
#include <thread>

namespace {

namespace game = hslabs::game;
namespace names = hslabs::names;
namespace client = hslabs::client;
namespace outcomes = hslabs::outcomes;
using hslabs::Callbacks;

const game::FieldName ModeManagerField{names::ClientApplication, "m_modeManager"};
const game::FieldName InTransition{names::ClientApplication, "m_inTransition"};
const game::ClassName ModeManager{"client_lib", "client_lib", "ModeManager"};
const game::MethodName VisitSystem{ModeManager, "visitSystem", 1};

// The one client the C API has open.
hslabs_client *opened = nullptr;
bool started = false;

void CopyText(char *to, int size, const std::string &from) {
    if (!to || size <= 0) return;
    size_t length = std::min(from.size(), size_t(size - 1));
    std::memcpy(to, from.data(), length);
    to[length] = '\0';
}

template <size_t N>
void CopyText(char (&to)[N], const std::string &from) {
    CopyText(to, int(N), from);
}

hslabs_result Finish(hslabs_outcome *outcome, hslabs_result result, const std::string &reason = "") {
    if (outcome) {
        *outcome = hslabs_outcome{};
        outcome->result = result;
        CopyText(outcome->reason, reason);
    }
    return result;
}

// Hands LogicCallbacks.Instance and ClientApplication.Instance back to whatever held them before the client opened.
void Restore(hslabs_client *handle) {
    handle->OwnCallbacks.reset();
    if (handle->PreviousInUse) handle->PreviousInUse->Use();
    names::CallbacksInstance.Write(nullptr, handle->PreviousCallbacks.Get());
    names::ApplicationInstance.Write(nullptr, handle->PreviousApp.Get());
}

}  // namespace

namespace hslabs::capi {

void UseStartedRuntime() { started = true; }

}  // namespace hslabs::capi

extern "C" {

int hslabs_start(const char *library, const char *index, char *error, int error_size) {
    try {
        if (started) throw std::runtime_error("the runtime has started already");
        if (!library || !index) throw std::runtime_error("the library and its index are both needed");
        game::Start(library, index);
        // The client's thread works with the game's objects from here on, in managed mode for good.
        static game::Entered *life = new game::Entered();  // held for the process's life
        (void)life;
        hslabs::crypto::Install();
        outcomes::Install();
        started = true;
        return 0;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

hslabs_result hslabs_open_client(const char *state, int report_android, hslabs_client **out, hslabs_outcome *outcome) {
    if (out) *out = nullptr;
    try {
        if (!started) return Finish(outcome, HSLABS_FAILED, "the runtime has not started (hslabs_start)");
        if (opened) return Finish(outcome, HSLABS_FAILED, "a client is open already: one at a time");
        if (!state) return Finish(outcome, HSLABS_FAILED, "no state folder");
        auto *handle = new hslabs_client;
        handle->PreviousCallbacks = game::Handle(names::CallbacksInstance.Read<game::Object *>(nullptr));
        handle->PreviousInUse = Callbacks::InUse();
        handle->PreviousApp = game::Handle(names::ApplicationInstance.Read<game::Object *>(nullptr));
        // LogicCallbacks.Instance is set before the client is made: its constructor calls OnStartup.
        handle->OwnCallbacks = std::make_unique<Callbacks>(std::string(state) + "/csv");
        handle->Callbacks = handle->OwnCallbacks.get();
        handle->Callbacks->Use();
        if (report_android) {
            client::AppPlatform.Write(nullptr, game::Call([] { return client::PlatformAndroid.As<uint8_t>()(); }));
        }
        handle->Handle = game::Handle(client::NewApp(state));
        handle->App = game::Ref(handle->Handle.Get());
        handle->Accounts = game::Handle(client::NewAccounts(state));
        client::CurrentAccountProvider.Write(nullptr, handle->Accounts.Get());
        handle->Ticker = std::make_unique<client::Ticker>(handle->Handle.Get());
        opened = handle;
        if (out) *out = handle;
        return Finish(outcome, HSLABS_OK);
    } catch (const std::exception &failure) {
        return Finish(outcome, HSLABS_FAILED, failure.what());
    }
}

void hslabs_close_client(hslabs_client *handle) {
    if (!handle) return;
    try {
        if (handle->Connected && handle->Callbacks) {
            // The game never says goodbye once the server has ended the login, nor before it reloads its tables.
            if (handle->Callbacks->LostReason() || handle->Callbacks->ReloadRequested()) {
                client::ShutDown(handle->Handle.Get());
            } else {
                client::Leave(handle->Handle.Get());
            }
        }
    } catch (const std::exception &) {  // NOLINT(bugprone-empty-catch): closing goes on
    }
    Restore(handle);
    if (opened == handle) opened = nullptr;
    delete handle;
}

int hslabs_has_account(hslabs_client *handle) {
    try {
        return handle && handle->Accounts.Get() && client::HasAccount(handle->Accounts.Get()) ? 1 : 0;
    } catch (const std::exception &) {
        return 0;
    }
}

hslabs_result hslabs_connect(hslabs_client *handle, hslabs_outcome *outcome) {
    try {
        if (!handle || !handle->OwnCallbacks) {
            return Finish(outcome, HSLABS_FAILED, "only a client opened with hslabs_open_client connects");
        }
        if (handle->Connected) return Finish(outcome, HSLABS_REFUSED, "the client is connected already");
        if (!hslabs_has_account(handle)) {
            return Finish(outcome, HSLABS_NOT_FOUND, "the state folder holds no account: link one first");
        }
        handle->Callbacks->Reset();
        client::ConnectAndLogIn(handle->Handle.Get(), handle->Accounts.Get(), *handle->Callbacks);
        handle->Connected = true;
        return Finish(outcome, HSLABS_SENT);
    } catch (const std::exception &failure) {
        return Finish(outcome, HSLABS_FAILED, failure.what());
    }
}

void hslabs_step(hslabs_client *handle) {
    if (handle && handle->Ticker) handle->Ticker->Step();
}

int hslabs_connection_state(hslabs_client *handle, hslabs_connection *connection) {
    if (!handle || !handle->Callbacks || !connection) return -1;
    try {
        *connection = hslabs_connection{};
        Callbacks &callbacks = *handle->Callbacks;
        connection->connected = handle->Connected ? 1 : 0;
        connection->logged_in = callbacks.LoggedIn() ? 1 : 0;
        connection->stars_loaded = callbacks.StarsLoaded();
        game::Object *app = handle->App.Get();
        connection->in_transition = app && InTransition.Read<bool>(app) ? 1 : 0;
        game::Object *star = app ? names::CurrentSolarSystem.Read<game::Object *>(app) : nullptr;
        connection->star = star ? names::SolarSystemId.Read<int64_t>(star) : 0;
        connection->quantum_star = callbacks.QuantumStarId();
        std::optional<int> lost = callbacks.LostReason();
        connection->lost = lost ? 1 : 0;
        connection->lost_reason = lost.value_or(0);
        connection->lost_final = lost && client::IsFinal(lost) ? 1 : 0;
        connection->maintenance = client::IsMaintenance(lost) ? 1 : 0;
        connection->reload_requested = callbacks.ReloadRequested() ? 1 : 0;
        if (lost) CopyText(connection->lost_text, client::Describe(lost));
        return 0;
    } catch (const std::exception &) {
        return -1;
    }
}

hslabs_result hslabs_visit_star(hslabs_client *handle, int64_t star, int send, hslabs_outcome *outcome) {
    try {
        game::Object *app = handle ? handle->App.Get() : nullptr;
        if (!app) return Finish(outcome, HSLABS_NO_STAR, "no client");
        if (handle->Callbacks && !handle->Callbacks->LoggedIn()) {
            return Finish(outcome, HSLABS_REFUSED, "the client is not logged in");
        }
        game::Object *modes = ModeManagerField.Read<game::Object *>(app);
        if (!modes) return Finish(outcome, HSLABS_REFUSED, "the client has no star map yet");
        if (InTransition.Read<bool>(app)) return Finish(outcome, HSLABS_REFUSED, "the client is on its way to a star");
        game::Object *current = names::CurrentSolarSystem.Read<game::Object *>(app);
        if (current && names::SolarSystemId.Read<int64_t>(current) == star) {
            return Finish(outcome, HSLABS_REFUSED, "the client is in that star already");
        }
        if (!send) return Finish(outcome, HSLABS_PLANNED);
        if (handle->Callbacks) handle->Callbacks->SetVisitRefused(false);
        game::Invoke([&] { VisitSystem.As<void>()[modes](star); });
        return Finish(outcome, HSLABS_SENT);
    } catch (const std::exception &failure) {
        return Finish(outcome, HSLABS_FAILED, failure.what());
    }
}

int hslabs_link_device(const char *state, const char *code, int (*stop)(void *context), void *context, char *error,
                       int error_size) {
    try {
        if (!started) throw std::runtime_error("the runtime has not started (hslabs_start)");
        if (opened) throw std::runtime_error("a client is open: close it first");
        if (!state || !code) throw std::runtime_error("the state folder and the code are both needed");
        game::Handle previous(names::CallbacksInstance.Read<game::Object *>(nullptr));
        Callbacks *previousInUse = Callbacks::InUse();
        Callbacks callbacks(std::string(state) + "/csv");
        callbacks.Use();
        std::atomic<bool> stopping{false}, done{false};
        // The caller's stop is asked on a thread of its own, as client::Link polls a flag.
        std::thread asker([&] {
            while (!done) {
                if (stop && stop(context)) stopping = true;
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
        });
        int result = 1;
        try {
            result = client::Link(state, code, callbacks, stopping);
        } catch (...) {
            done = true;
            asker.join();
            throw;
        }
        done = true;
        asker.join();
        if (previousInUse) previousInUse->Use();
        names::CallbacksInstance.Write(nullptr, previous.Get());
        if (result != 0) {
            CopyText(error, error_size,
                     stopping ? "stopped" : callbacks.LinkRefusal().value_or("the link did not complete"));
        }
        return result;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

}  // extern "C"
