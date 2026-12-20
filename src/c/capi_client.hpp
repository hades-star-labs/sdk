// The C API's client (hslabs.h's hslabs_client), inside the library. A client the C API opens owns its callbacks,
// account store and ticker; one a C++ program made is wrapped with WrapClient and owns nothing. The star and player
// are read from the client at each call.
#pragma once

#include <hslabs/client/callbacks.hpp>
#include <hslabs/client/client.hpp>
#include <hslabs/unstable/game.hpp>
#include <hslabs.h>

#include <memory>

struct hslabs_client {
    hslabs::game::Ref App;
    hslabs::Callbacks *Callbacks = nullptr;  // the connection's state, when the client's callbacks are known
    // Owned by a client the C API opened:
    std::unique_ptr<hslabs::Callbacks> OwnCallbacks;
    hslabs::game::Handle Handle;    // the client, kept alive
    hslabs::game::Handle Accounts;  // its account store
    std::unique_ptr<hslabs::client::Ticker> Ticker;
    // LogicCallbacks.Instance and ClientApplication.Instance before it opened, put back when it closes.
    hslabs::game::Handle PreviousCallbacks, PreviousApp;
    hslabs::Callbacks *PreviousInUse = nullptr;  // the program's own Callbacks then, used again
    bool Connected = false;
};

namespace hslabs::capi {

// A handle for a client a C++ program made, to be released with ReleaseClient. `callbacks`: the client's, for the
// connection's state (hslabs_connection_state), or null.
hslabs_client *WrapClient(game::Object *app, Callbacks *callbacks = nullptr);
void ReleaseClient(hslabs_client *client);

// For a C++ program that started the runtime itself (game::Start, crypto::Install, outcomes::Install): the C API's
// clients then open on it, and hslabs_start refuses.
void UseStartedRuntime();

}  // namespace hslabs::capi
