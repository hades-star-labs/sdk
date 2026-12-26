// The stable client's state (hslabs.hpp's Client::Impl), inside the library. A client Open made owns its callbacks,
// account store and ticker, and hands the game's front end back when destroyed; one wrapped round a client a program
// made itself (Wrap) owns nothing. The star and player are read from the client at each call.
#pragma once

#include <hslabs/hslabs.hpp>
#include <hslabs/unstable/client/callbacks.hpp>
#include <hslabs/unstable/client/client.hpp>
#include <hslabs/rebuilt_star.hpp>
#include <hslabs/unstable/fights.hpp>
#include <hslabs/unstable/game.hpp>

#include <functional>
#include <map>
#include <memory>

namespace hslabs {

namespace detail {
struct ReplayRecording;
struct FastForwardRecording;
}  // namespace detail

struct Client::Impl {
    unstable::game::Ref App;
    unstable::Callbacks *Callbacks = nullptr;  // the connection's state, when the client's callbacks are known
    // Owned by a client Open made:
    std::unique_ptr<unstable::Callbacks> OwnCallbacks;
    unstable::game::Handle Handle;    // the client, kept alive
    unstable::game::Handle Accounts;  // its account store
    std::unique_ptr<unstable::client::Ticker> Ticker;
    // LogicCallbacks.Instance and ClientApplication.Instance before it opened, put back when it is destroyed.
    unstable::game::Handle PreviousCallbacks, PreviousApp;
    unstable::Callbacks *PreviousInUse = nullptr;  // the program's own Callbacks then, used again
    bool Connected = false;
    bool Replayed = false;  // it was handed a recording's messages (Replay), and stays offline
    // A forecast's copies of the star and the player (sim::Forecast), which its actions and views work on in place of
    // the client's; none for a client.
    unstable::game::Handle Copy, PlayerCopy;
    // A forecast's shipments set aside (sim::SetShipmentAside), by id, out of the star until landed again.
    mutable std::map<int, unstable::game::Handle> Aside;
    // The fights followed (RecordFights): the tracker of the star's ships while on.
    std::unique_ptr<unstable::fights::Tracker> Fights;
    std::unique_ptr<unstable::fights::Departures> Departures;
    // The replay recorded (RecordReplay) while on.
    std::shared_ptr<detail::ReplayRecording> Replay;
    // The fast-forwards recorded (RecordFastForwards) while on.
    std::shared_ptr<detail::FastForwardRecording> FastForwards;

    // A Client round a client a program made itself, owning nothing. `callbacks`: the client's, for State, or null.
    static std::unique_ptr<Client> Wrap(unstable::game::Object *app, unstable::Callbacks *callbacks);
};

namespace detail {

// For a program that started the runtime itself (game::Start, crypto::Install, outcomes::Install): clients then open
// on it, and Start refuses.
void UseStartedRuntime();
// The fast-forward of `system` that `run` makes on this thread, recorded as the client's own are but read for the
// star's owner by id, with no arrival time (RebuiltStar::LoadRecordingFastForward); none when run makes none.
std::optional<FastForward> RecordFastForward(unstable::game::Object *system, const std::function<void()> &run);
// Each ship of a star as a rebuild follows it, by object id (RebuiltStar::Ships, Client::ReadShipStates).
std::vector<RebuiltStar::Ship> ShipStates(unstable::game::Object *system);

}  // namespace detail

}  // namespace hslabs
