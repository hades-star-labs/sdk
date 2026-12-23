// The C API's client over the stable one (hslabs.hpp): starting the runtime, opening a client on a state folder,
// connecting, the frame step, the connection's state, visiting a star, leaving and linking a device.
#include "capi_client.hpp"
#include "capi_outcome.hpp"

#include "../api/client_impl.hpp"

#include <hslabs/common/log.hpp>

#include <atomic>
#include <exception>
#include <string>

namespace hslabs::capi {

hslabs_client *WrapClient(unstable::game::Object *app, unstable::Callbacks *callbacks) {
    return new hslabs_client{Client::Impl::Wrap(app, callbacks)};
}

void ReleaseClient(hslabs_client *client) { delete client; }

void UseStartedRuntime() { detail::UseStartedRuntime(); }

}  // namespace hslabs::capi

namespace {

// The C program's log sink and its context (hslabs_set_log).
std::atomic<void (*)(const char *, int, void *)> logSink{nullptr};
std::atomic<void *> logContext{nullptr};

void ToLogSink(const char *line, bool fromClient) {
    if (auto sink = logSink.load()) sink(line, fromClient ? 1 : 0, logContext.load());
}

}  // namespace

using hslabs::capi::CopyText;
using hslabs::capi::Fill;

extern "C" {

void hslabs_set_log(void (*sink)(const char *line, int from_client, void *context), void *context) {
    logContext = context;
    logSink = sink;
    hslabs::log::SetSink(sink ? ToLogSink : nullptr);
}

void hslabs_set_send_gate(int (*gate)(const hslabs_message *message, void *context), void *context) {
    if (!gate) {
        hslabs::SetSendGate(nullptr);
        return;
    }
    hslabs::SetSendGate([gate, context](const hslabs::OutgoingMessage &message) {
        hslabs_message plain{message.Type, message.Name.c_str(), message.Command.c_str(), message.Target};
        return gate(&plain, context) != 0;
    });
}

void hslabs_set_message_listener(void (*listener)(const hslabs_connection_message *message, void *context),
                                 void *context) {
    if (!listener) {
        hslabs::SetMessageListener(nullptr);
        return;
    }
    hslabs::SetMessageListener([listener, context](const hslabs::ConnectionMessage &message) {
        hslabs_connection_message plain{
            message.FromServer ? 1 : 0, message.Type,      message.Name.c_str(),    message.Bytes.data(),
            int(message.Bytes.size()),  message.WireBytes, message.Withheld ? 1 : 0};
        listener(&plain, context);
    });
}

int hslabs_start(const char *library, char *error, int error_size) {
    try {
        if (!library) throw std::runtime_error("no library");
        hslabs::Client::Start(library);
        return 0;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

hslabs_result hslabs_open_client(const char *state, int report_android, hslabs_client **out, hslabs_outcome *outcome) {
    if (out) *out = nullptr;
    hslabs::Outcome result;
    try {
        if (!state) throw std::runtime_error("no state folder");
        auto *handle = new hslabs_client{hslabs::Client::Open(state, report_android != 0)};
        if (out) {
            *out = handle;
        } else {
            delete handle;
        }
        result.Status = hslabs::Result::Ok;
    } catch (const std::exception &failure) {
        result.Status = hslabs::Result::Failed;
        result.Reason = failure.what();
    }
    return Fill(outcome, result);
}

void hslabs_close_client(hslabs_client *handle) { delete handle; }

int hslabs_has_account(hslabs_client *handle) { return handle && handle->Self->HasAccount() ? 1 : 0; }

hslabs_result hslabs_connect(hslabs_client *handle, hslabs_outcome *outcome) {
    if (!handle) return Fill(outcome, hslabs::capi::Failure("no client"));
    return Fill(outcome, handle->Self->Connect());
}

void hslabs_step(hslabs_client *handle) {
    if (handle) handle->Self->Step();
}

int hslabs_connection_state(hslabs_client *handle, hslabs_connection *connection) {
    if (!handle || !connection) return -1;
    try {
        hslabs::Connection state = handle->Self->State();
        *connection = hslabs_connection{};
        connection->connected = state.Connected ? 1 : 0;
        connection->logged_in = state.LoggedIn ? 1 : 0;
        connection->stars_loaded = state.StarsLoaded;
        connection->in_transition = state.InTransition ? 1 : 0;
        connection->star = state.Star;
        connection->quantum_star = state.QuantumStar;
        connection->lost = state.Lost ? 1 : 0;
        connection->lost_reason = state.LostReason;
        connection->lost_final = state.LostFinal ? 1 : 0;
        connection->maintenance = state.Maintenance ? 1 : 0;
        connection->reload_requested = state.ReloadRequested ? 1 : 0;
        CopyText(connection->lost_text, state.LostText);
        return 0;
    } catch (const std::exception &) {
        return -1;
    }
}

hslabs_result hslabs_visit_star(hslabs_client *handle, int64_t star, int send, hslabs_outcome *outcome) {
    if (!handle) return Fill(outcome, hslabs::capi::Failure("no client", hslabs::Result::NoStar));
    return Fill(outcome, handle->Self->VisitStar(star, send != 0));
}

int hslabs_link_device(const char *state, const char *code, int (*stop)(void *context), void *context, char *error,
                       int error_size) {
    try {
        if (!state || !code) throw std::runtime_error("the state folder and the code are both needed");
        std::function<bool()> asked;
        if (stop) asked = [stop, context] { return stop(context) != 0; };
        hslabs::Client::LinkDevice(state, code, asked);
        return 0;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

int hslabs_create_account(const char *state, int (*stop)(void *context), void *context, char *error, int error_size) {
    try {
        if (!state) throw std::runtime_error("the state folder is needed");
        std::function<bool()> asked;
        if (stop) asked = [stop, context] { return stop(context) != 0; };
        hslabs::Client::CreateAccount(state, asked);
        return 0;
    } catch (const std::exception &failure) {
        CopyText(error, error_size, failure.what());
        return -1;
    }
}

}  // extern "C"
