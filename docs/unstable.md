# The unstable tier

The unstable tier is for programs that need more than a player's buttons and views: recording sessions, replaying them,
or predicting what a star will do. It reaches into the game's internals, so it changes whenever the game or the SDK
needs it to. **Nothing in it is promised across releases or game builds.**

Nothing in the unstable tier sends orders. Orders still leave only through the stable actions.

## Opting in

Link the unstable target instead of the stable one:

```cmake
target_link_libraries(app PRIVATE hslabs::sdk_unstable)
```

It defines `HSLABS_UNSTABLE`, which the unstable headers require: without it, including one stops the build with a
message saying what it means. The headers are under `<hslabs/unstable/...>` and their names in `hslabs::unstable::`.
They are not in the reference; each header documents itself.

## Events

`<hslabs/unstable/events.hpp>` tells your program what happens in a star at the moment the game's own logic does it,
rather than by comparing one view with the next.

| Listener | Called when |
|---|---|
| `events::OnShipArrived` | a ship enters a star: jumped in, built, spawned (a drone, a carrier's or a spawner's ships) or placed by the star |
| `events::OnShipLeft` | a ship leaves a star: destroyed in combat, expired, jumped away, disbanded or removed by the star |
| `events::OnOrderRun` | the star comes to an order due in its tick: it runs it, or skips it as no longer possible |

```cpp
#include <hslabs/unstable/events.hpp>

namespace events = hslabs::unstable::events;

events::OnShipLeft([](const events::ShipLeft &ship) {
    if (ship.How == events::Departure::Destroyed && ship.Owner == 0)
        std::cout << ship.Type << " destroyed, credited to player " << ship.LastDamager << "\n";
});
```

What to know:

- Listeners run **during the star's tick**, on the thread ticking it, in the game's order. Record and read there; do
  not act. An action, visit or send made inside a listener is refused (`events::Dispatching()` says whether you are
  inside one).
- Each event names its star. Events come from **every** star the process ticks, including copies of a star your own
  program ticks offline, so check `Star` when you care about one.
- A ship's credit (`LastDamager`) is the player the game credits with destroying it. When the damage that finished it
  named no player, as an Immolation's does, the credit is 0, as it is in the game.
- The ships a star already holds when it opens are not arrivals.
- Orders include the server's own, such as `AddLogEntry`, the star's log.
- Setting an empty listener stops the calls.

## Message taps

`<hslabs/unstable/taps.hpp>` gives every message's plain bytes, sent and received, as the client encrypts and decrypts
them: for recording a session to replay later.

```cpp
#include <hslabs/unstable/taps.hpp>

namespace taps = hslabs::unstable::taps;

auto previous = taps::OnMessage([](const taps::Message &message) {
    // message.FromServer, message.Type, message.Plain (the type, then the body), message.WireBytes
});
```

Messages that carry a login (the login itself, the handshake, a new account and the device link) come with their type
and size only, and `Withheld` set: their bytes never reach a program. Sent messages reach the taps only after the send
gate let them through. `OnMessage` returns the listener it replaced.

The bytes are in the game build's own format: decode them with the game's own message classes, through the runtime.

## Forecasts

`<hslabs/unstable/forecast.hpp>` plays a star on ahead of the server: a copy of the star, given orders as the server
would take them, ticked by the game's own logic. Nothing that runs on a copy reaches the client's star or the server.

```cpp
#include <hslabs/unstable/forecast.hpp>

namespace forecast = hslabs::unstable::forecast;

game::Handle copy(forecast::Copy(system));               // the star now, with its server-only fields
auto plan = actions::PlanUpgradeBuilding(player, copy.Get(), building);
if (plan) forecast::Schedule(copy.Get(), player, plan.Command.Get());   // none when taken, else the game's text id
forecast::Tick(copy.Get(), 20 * 60);                      // a minute of the star's clock
// read the copy with the views, as the star itself
```

The stable `sim` module ([Local simulation](sim.md)) is this, with every action and view of a client working on the
copy, and a copy of the player (`forecast::CopyPlayer`) in place of the client's. Under it, `forecast::Scheduling`,
while it lives on a thread, sends the client's orders on that thread into the copy, as the copy's player's, and keeps
the client's records of orders in flight out of it. `RollCounter`, `RevealSector` and `PlayTimeAway` play the copy on;
the changes the server alone makes (credits, hydrogen, shipments, artifacts) are here too, for copies only.

The actions plan on a copy as on the star. The orders sent and not yet run by the server are not in the copy.

## Rebuilt stars' objects

`<hslabs/unstable/rebuilt_star.hpp>` gives a rebuilt star's `LogicSolarSystem` (`rebuilt::System`, for the C++
`RebuiltStar` or the C API's handle) for a program that reads more of it than the views give, and `rebuilt::Unpack`,
a message's bytes read into the game's message.

## Fights

`<hslabs/unstable/fights.hpp>` follows what happens to a star's ships in a fight, and the hit points and hydrogen each
player deals, takes and gathers, from the events above. The stable `Client::RecordFights` and
`RebuiltStar::RecordDepartures` are built on it.

## Replays

`<hslabs/unstable/replay_recorder.hpp>` samples a star as it ticks into the replay format of the game's C# capture
tool: the hex map and static objects once, then a frame of the ships and rockets every few ticks, with an event log.
The stable `Client::RecordReplay` and `RebuiltStar::RecordReplay` are built on it.

## Exports of recorded messages

`<hslabs/unstable/message_export.hpp>` describes a recorded star or player message as the capture tool exports it
beside a recording, as JSON values a program can read or change before writing. The stable `ExportRecordedMessage` is
built on it.

## The other headers

| Header | What it gives |
|---|---|
| `actions/*.hpp` | each stable action's planning, as the game's UI code makes the order, for a program that schedules it itself |
| `views/star_views.hpp` | the views' readers, from a star and player of the runtime's own |
| `client/*.hpp` | the headless client: its callbacks, messages, records of orders in flight, held orders and members |
| `game_names.hpp`, `game_objects.hpp` | the game's classes, fields and methods the library shares, and small reads on them |
| `crypto.hpp`, `callbacks_glue.hpp` | how the runtime's cryptography and the game's callbacks are made to run with no device |

## The runtime

`<hslabs/unstable/game.hpp>` is the SDK's access to the game's runtime: classes, methods and fields by name (through
the name index), objects, lists and strings, calls into the game's code, and hooks on its methods. The views and
actions are built on it. Use it to read what the views do not cover, or to load and tick a star offline. Read the
header before using it: the runtime has rules about threads and garbage collection that it explains.

### Inside the game's own process

A program can also run inside the game's app, as a library the game's library loads (a mod), rather than loading the
game itself. There the game loads its library and starts its runtime, so the program attaches instead of starting:

```cmake
target_link_libraries(mod PRIVATE hslabs::in_process)   # the runtime layer alone, its symbols hidden
```

```cpp
#include <hslabs/unstable/game.hpp>

namespace game = hslabs::unstable::game;

// In an initialiser of a library the game's library needs (DT_NEEDED): it runs before the game's runtime starts.
__attribute__((constructor)) void Load() {
    game::AttachToLoaded();   // finds libHs.App.Android.so, even inside its APK, and makes the name index from it
    game::Hook(PageStart, StartHook, originalStart);
}
```

- `game::Attach(file, loadBias)` makes the name index from the library's file, a path or `<apk>!/<entry>` as Android
  names a library it maps from inside its APK, and takes where the loader put it. `game::AttachToLoaded()` finds both
  for the loaded game library (`game::FindLoadedLibrary`).
- Attach runs before the game's runtime starts, so that it can set the collector to scan stacks conservatively, as the
  layer needs; hooks go in at once. Calls into the game belong in hooks the game calls, which run in managed mode.
- Until the runtime has started, it has not filled in its classes' tables, so a field named on a class that does not
  declare it cannot be looked for on the parents yet: `game::WaitingNames()` lists those, and `game::MissingNames()`
  checks them once it can. Name a field on the class that declares it, and it resolves at once.
- `hslabs-selfcheck --library <so> --attach <file>` (`make selfcheck-attach`) checks this mode on your copy of the
  library: it loads the library without its runtime, attaches, hooks, then starts the runtime and checks the names.
