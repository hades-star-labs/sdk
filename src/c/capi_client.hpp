// The C API's client (hslabs.h's hslabs_client), inside the library: the stable client (hslabs.hpp) it wraps.
#pragma once

#include <hslabs.h>
#include <hslabs/hslabs.hpp>
#include <hslabs/unstable/client/callbacks.hpp>
#include <hslabs/unstable/game.hpp>

#include <deque>
#include <memory>
#include <utility>

struct hslabs_client {
    explicit hslabs_client(std::unique_ptr<hslabs::Client> self) : Self(std::move(self)) {}
    std::unique_ptr<hslabs::Client> Self;
    // Fight events and tallies taken from the client and not yet read: a read takes as many as it has room for.
    std::deque<hslabs::FightEvent> FightEvents;
    std::deque<hslabs::FightTally> FightTallies;
    std::deque<hslabs::ShipDeparture> Departures;
};

// A replay (hslabs_read_replay, hslabs_rebuilt_star_end_replay).
struct hslabs_replay {
    hslabs::Replay Replay;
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
