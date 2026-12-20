// The C API's client (hslabs.h's hslabs_client), inside the library: the stable client (hslabs.hpp) it wraps.
#pragma once

#include <hslabs.h>
#include <hslabs/hslabs.hpp>
#include <hslabs/unstable/client/callbacks.hpp>
#include <hslabs/unstable/game.hpp>

#include <memory>

struct hslabs_client {
    std::unique_ptr<hslabs::Client> Self;
};

namespace hslabs::capi {

// A handle for a client a C++ program made, to be released with ReleaseClient. `callbacks`: the client's, for the
// connection's state (hslabs_connection_state), or null.
hslabs_client *WrapClient(unstable::game::Object *app, unstable::Callbacks *callbacks = nullptr);
void ReleaseClient(hslabs_client *client);

// For a C++ program that started the runtime itself (game::Start, crypto::Install, outcomes::Install): the C API's
// clients then open on it, and hslabs_start refuses.
void UseStartedRuntime();

}  // namespace hslabs::capi
