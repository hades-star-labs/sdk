# Using the C++ API

The C++ API is one header, `<hslabs/hslabs.hpp>`, and one class, `hslabs::Client`. This page walks through a program
from start to finish. [How the SDK works](concepts.md) explains the ideas it relies on.

## Building against the SDK

In CMake, add the SDK and link its target:

```cmake
add_subdirectory(sdk)                     # or FetchContent, or find_package(hslabs) after an install
add_executable(app app.cpp)
target_link_libraries(app PRIVATE hslabs::sdk)
```

The program must be built for Android arm64, like the game's library: build it in this repository's image
(`docker/build`), as `make build` builds the examples. `hslabs::shared` links `libhslabs.so` instead: the
[C guide](c-guide.md) says how to run with it.

## Start the runtime

```cpp
#include <hslabs/hslabs.hpp>

hslabs::Client::Start("game/libHs.App.Android.so");
```

`Start` loads your copy of the game's library, makes its name index, and starts the game's runtime. Call it once,
first, on the thread you will use for everything else. It throws `std::runtime_error` with the reason when it cannot
start: a missing file, or a build where the SDK's indexer does not find what it looks for (the message says what).

`Start` is optional: without it, `Open` (or `LinkDevice`, `CreateAccount`) starts the runtime on its own thread from
the folder `HSLABS_GAME` names, which holds `libHs.App.Android.so`.

## Link an account (once)

A client needs an account in its state folder. Open Link Device in the game on your phone, note the code, then:

```cpp
hslabs::Client::LinkDevice("state", "ABC123");
```

This writes `state/login.info`; the first link also makes a spare account on the server, kept in `state/spare/`
([how linking works](concepts.md)). It blocks until the account is linked or refused, and throws with the reason when it
is not linked. Pass a function as the third argument to stop it early: it is asked now and then, and stops the link by
returning true. Link with no client open.

To make a new account instead, a new player on the server:

```cpp
hslabs::Client::CreateAccount("state");
```

It writes `state/login.info` in the same way, refuses a folder that holds an account already, and takes a stop function
too. A login can also be given in `HSLABS_ACCOUNT` or `HSLABS_ACCOUNT_FILE` in place of `login.info`
([a login given in the environment](concepts.md)).

## Open and connect

```cpp
std::unique_ptr<hslabs::Client> client = hslabs::Client::Open("state");
if (!client->HasAccount()) { /* link one first */ }

hslabs::Outcome connecting = client->Connect();
if (connecting.Status != hslabs::Result::Sent) {
    std::cerr << "not connecting: " << connecting.Reason << "\n";
}
```

Only one client can be open at a time. Destroying it leaves the game and puts the game's front end back as it was.

## Step every frame

The login, and everything after it, happens in `Step`:

```cpp
using namespace std::chrono_literals;

for (;;) {
    client->Step();
    hslabs::Connection state = client->State();
    if (state.Lost) {
        std::cerr << "connection lost: " << state.LostText << "\n";
        break;              // close the client; connect again later unless state.LostFinal
    }
    if (state.ReloadRequested) break;  // new data tables: close the client and open it again
    if (state.LoggedIn && state.Star != 0 && !state.InTransition) {
        DecideAndAct(*client);         // your program's turn
    }
    std::this_thread::sleep_for(16ms);
}
```

Logging in and loading the first star usually takes a few seconds and can take up to two minutes. Act only when the
connection is logged in, in a star, and not between stars.

## Read the star

```cpp
std::optional<hslabs::views::StarView> star = client->ReadStar();
std::optional<hslabs::views::PlayerView> me = client->ReadPlayer();
if (!star || !me) return;  // not in a star

for (const hslabs::views::ShipView &ship : star->Ships) {
    if (ship.Owner != me->Id) continue;
    std::cout << ship.Type << " " << ship.Id << " hull " << ship.HP << "/" << ship.MaxHP << "\n";
    for (const hslabs::views::ModuleView &module : ship.Modules) {
        std::cout << "  " << module.Type << (module.Ready ? " ready" : " not ready: " + module.NotReady) << "\n";
    }
}
```

A view is a copy: keep it as long as you like, and read a new one when you need the present. `star->Subtick` says
which tick it shows. See [Views](views.md) for what each view holds.

## Routes, the map and prices

Besides the views, a client answers questions the game's own screens ask, each for the star it is in now:

| Call | Gives |
|---|---|
| `MovePath(ship, destination)` | the warp lane hubs a move would fly through, as the client's lane search gives them |
| `Leg(from, to)` | the leg between two objects' docks: through the lanes, the jumps between linked hubs free, else straight |
| `SectorAt(point)` | the sector a point falls in, as its (q, r) |
| `DroneSectors(q, r)` | the sectors a shipment drone can reach from one, by direct lanes Cerberus does not hold |
| `DesignHold(ship, design)` | the shipment slots the ship would have in one of the player's saved designs |
| `QuoteBuilding(type)` | what buying a building of a type costs here now, as the buy command works it out |
| `CrystalsForSeconds(seconds)` | what speeding up that long costs in crystals, as the speed-up buttons price it |
| `ReadTables()` | the game's tables a plan reads, which need no star ([Views](views.md)) |
| `TablesChecksum()` | the data tables' checksum the client sends the server, which names the set it runs |
| `IsForecast()` | whether the client is a forecast |

Each gives none when the client is in no star or there is no such thing. The free function
`hslabs::CrystalsForSeconds(seconds)` prices the same with no client, from the tables a client loaded earlier in the
process: for a program that prices between logins.

## Act

```cpp
// Plan: the game's checks only.
hslabs::Outcome plan = client->MoveShip(ship.Id, planet.Id, /*departLater=*/false, /*send=*/false);
if (plan.Status == hslabs::Result::Refused) {
    std::cout << "the game says no: " << plan.Reason << "\n";
} else if (plan) {
    std::cout << "costs " << plan.HydrogenFP3 / 1000.0 << " hydrogen\n";
    client->MoveShip(ship.Id, planet.Id, false, /*send=*/true);  // and send it
}
```

An outcome converts to true when it is Planned or Sent. Actions never throw; an error inside the library comes back as
`Result::Failed` with its reason. An outcome also says what the order costs, in the currency it costs:
`HydrogenFP3`, `Credits` or `Crystals`. [Actions](actions.md) lists every action and the button it matches;
`examples/plan_upkeep.cpp` plans repairs and building upgrades and prints their costs.

After sending, keep stepping: the order runs when the server schedules it, and the next view shows the result.

## Jumps that take you along

`Jump(ship, follow, all, send)` matches the jump dialog. With `follow`, the player goes to the star jumped to, and the
outcome says so (`VisitsTarget`, `TargetStar`); the program then visits that star itself:

```cpp
hslabs::Outcome jump = client->Jump(ship.Id, /*follow=*/true, /*all=*/false, true);
if (jump && jump.VisitsTarget) client->VisitStar(jump.TargetStar, true);
```

## Visit another star

`VisitStar(star, send)` does what picking a star on the map does: the client leaves the star it is in and opens the
other. Step until `State()` shows the new star and `InTransition` is false, then read it.
If the server will not open it, `State()` shows `VisitRefused`; a visit that has not arrived after a while is given up
with `StopVisit()`, as the game does, and the client stays where it was.

## Ask the server

The game's screens ask the server for some things the client does not keep up to date by itself:

| Call | Screen | Then read |
| --- | --- | --- |
| `AskForStarStatus(send)` | the White Star screen | `State().QuantumStar`, `State().WhiteStars`, `State().StatusReceived` |
| `AskForHeldOrders(star, send)` | the time machine | `HeldOrders()`: the corporation's orders held for the star's later ticks |
| `AskForMembers(corporation, send)` | the corporation screen | `MemberLevels()`: each member's Red Star level |

## Record a fight

`RecordFights(true)` follows the fights in the stars the client ticks: `TakeFightEvents()`, called about every quarter
second, gives the Cerberus ships destroyed with the player credited, players' ships lost, jumped in and refreshed with
the hydrogen it cost; `TakeFightTallies()` gives the hit points each player dealt to Cerberus ships and bases and took
from them, and the hydrogen they mined, uploaded and delivered. Ships in the star at the first step are taken as
present. `TakeDepartures()` gives each ship that left the star with how the game says it left (destroyed, expired,
jumped away, disbanded or removed) and the player it credits. `ReadShipStates()` reads each ship as a rebuild follows
it, and `PlayerCorporation(player)` the corporation the star lists a player in; `ReadPlayer().Corporation` is the
account's own.

## Record a replay

`RecordReplay(true, keepSeconds)` records a replay of the client's star, sampled at each tick as the game's own code
ticks it and started again whenever the client changes star. `ReadReplay()` gives it as JSON in the replay format of
the game's C# capture tool (the hex map and objects, a frame every five ticks with each ship and rocket, the rockets'
ends), with the star it is of and its clock; frames older than `keepSeconds` are dropped as it is read. The recorder
itself is `unstable::replay::Recorder` (`<hslabs/unstable/replay_recorder.hpp>`), for a star a program ticks itself.
`ReadReplayNow()` gives one frame of the star as it is now, with no recording: on a forecast, the copy, such as a
scan's reveal played on it.

## Record the time away

The server sends a player's own star as it was saved, and the client's own code plays it on to now as it arrives
(`LogicSolarSystem.FastForwardSystem`). `RecordFastForwards(true)` records each such fast-forward; `TakeFastForward()`
gives the oldest not yet taken: the star, when it arrived, the seconds and steps fast-forwarded, and the star as a view
at the save, after a step at most every five minutes of the star's time, and at the arrival, each with the seconds
into the fast-forward it is at. A star that nobody was away from (no seconds to play) is not recorded.

## Look ahead with a forecast

`Forecast()` gives a client on a copy of the star the client is in now, played on by the star's own logic. Its
actions and views work on the copy: an order goes into the copy as the server would take it and never to the server,
and one the server would refuse comes back `Refused` with the game's reason. `Tick` plays the copy on, `RollCounter`
rolls its counter, and `RevealSector` finishes a scan now, revealing a sector from the counter's value then.

```cpp
auto ahead = client->Forecast();                         // the star now, as a copy
ahead->MoveShip(ship, planet, false, /*send=*/true);     // Sent: scheduled into the copy
ahead->Tick(20 * 60, [&](int ticks) {                    // a minute of the star's clock
    return ahead->ReadStar()->Counter < wanted;          // false stops it there
});
```

A forecast holds the star, not the player: the player's credits, hydrogen and crystals stay as they are now, since on
the client only the server spends them, and the orders sent and not yet run by the server are not in the copy. It
does not connect or visit. Make, tick and read it on the client's thread, and let it go before the client.

## Replay a recorded login

`Replay(bytes)` hands a client that never connected a message a recording kept, as its connection would hand it what
it receives. The login and star data a session recorded put it in that star, to read, plan on and forecast from,
offline. A client that replayed a message stays offline: `Connect` refuses it.

```cpp
auto client = hslabs::Client::Open("state");
client->Replay(login);                                   // the recorded login, then the star's data
client->Replay(starData);
auto ahead = client->Forecast();                         // that star, played on
```

## Narrow what may be sent

`hslabs::SetSendGate` sees every message before it goes out and can refuse it. Use it to make sure a program cannot
send more than you intend, for example only moves:

```cpp
hslabs::SetSendGate([](const hslabs::OutgoingMessage &message) {
    if (message.Command.empty()) return true;               // not an order: keep-alives, the login, visits
    return message.Command == "SetStaticObjectWaypoint" || message.Command == "FleetDepartNow";
});
```

The gate can only refuse, never add. It runs on the connection's thread, so keep it quick and do not call the client
from it. A refused order is logged.

## Record a session

`hslabs::SetMessageListener` is called with every message the client sends and receives: its type, its class, its bytes
as the client encrypts or decrypts them, and its size on the wire. A sent message reaches the listener only once the
send gate let it through. Messages that carry a login (the login, the handshake, a new account, a device link) come with
their type and size and no bytes. The bytes are in the game build's own format, which this API does not keep stable: a
program stores them as they are. The listener runs on the connection's threads, so keep it quick.

## Rebuild a star from its messages

A program that keeps what the message listener gives can play a star again from it, offline: `hslabs::RebuiltStar`
sets up a star from its snapshot message as the client does on arriving, schedules the orders the server confirmed,
and ticks it on the game's own logic. Nothing reaches a server. The star is set up on the game's data tables, which
opening a client loads: open one that never connects, on the tables the recording was made with, before loading.

```cpp
hslabs::RecordedMessage read = hslabs::ReadRecordedMessage(bytes);  // what a kept message is
if (read.Kind == hslabs::RecordedMessage::Kinds::StarData) {
    auto star = hslabs::RebuiltStar::Load(bytes);
    star->Schedule(ordersMessage);              // a ScheduledOrders message for the star
    for (const auto &order : star->Due()) { /* the orders the next tick runs, and whether the star takes them */ }
    star->Tick();
    int sum = star->Checksum();                 // compare with a ClientTurn message's
}
```

`ExportRecordedMessage` describes a kept star or player message as the game's C# capture tool exports it beside a
recording: a star's save data and its sectors, planets, buildings, ships and bases, or the player's level, economy and
research, as JSON. The export itself is `unstable::message_export` (`<hslabs/unstable/message_export.hpp>`).

`Ships()` gives what a rebuild follows each tick, cheaply; `Read()` the star in full; `PlayerName` the name a player
goes by in the star. `RebuiltStar::TicksPerSecond()` converts ticks to the star's seconds. `PlayerCorporation` gives a
player's corporation as the star knows it, and with `RecordDepartures(true)` `TakeDepartures()` gives the ships that
left and how, as the game told it while they left. `ReadHeldOrders` reads a recorded answer of held orders, to say
what a corporation holds for the star's later ticks before `ScheduleHeld` schedules them.

`LoadRecordingFastForward` loads a star as `Load` does and records the fast-forward of its time away as the load makes
it, the same record `TakeFastForward` gives of a client's own star, read for the star's owner and with no arrival time
(the recording gives it): `FastForwardOnLoad()` returns it. A rebuild that plays a star on can keep its replay, in the
capture tool's replay format: `RecordReplay` begins it, `SampleReplay` takes a frame each tick, `NoteReplayOrder` and
`NoteReplayLoss` mark the orders and the ships lost, and `EndReplay` gives it.

## The log

The SDK and the game's client write log lines to standard output. To take them yourself, use the C API's
`hslabs_set_log` from C++ too: it is the same library.

## Errors

| Call | On failure |
|---|---|
| `Start`, `Open`, `LinkDevice`, `CreateAccount` | throw `std::runtime_error` with the reason |
| `ReadStar`, `ReadPlayer` | return none when not in a star; throw on an error inside the library |
| actions, `Connect`, `VisitStar` | never throw; the outcome says what happened |

## Ending

Close the clients, flush your output and end the process with `_exit`, not by returning from `main`: the runtime is
never torn down, and the destructors that run on a return can crash while the game's threads still run
([ending the process](concepts.md)).

The full example is `examples/star_summary.cpp`.
