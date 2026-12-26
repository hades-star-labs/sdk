# hslabs SDK

A C++ library for writing programs that play Hades' Star as its own client does: connect and log in, read the state the
server sends, and send orders as the game's UI does, each through the client's own checks. A C API (`hslabs.h`) beside
the C++ one is the interface for bindings in other languages.

**Status: in development, before its first release.** The API changes without notice until then. Checked against
game build 66253 (`COMPATIBILITY.md`).

## What it does

- **Plays as the game's own client does.** The SDK runs the game's own client code from your copy of the game: it
  connects, logs in and keeps each star in step with the server exactly as the game does.
- **Actions**: one for each button that sends something: move ships and set their routes, jump, activate modules and
  link Chain Rays, refit ships, program Miners, scan sectors, load and unload shipments and artifacts, buy, upgrade
  and finish buildings, repair ships, manage research and warp lanes. Each runs the game's own checks first, so you
  can try an order without sending it, see what it would cost, and see the game's reason when it would be refused.
  Each is checked against the game's own UI code, which sends the same order, but for those the actions guide names
  as not yet checked (`docs/actions.md`).
- **Views**: plain snapshots of the star, its ships, their modules, cargo and Miner programs, its sectors, and the
  player, with whether each module's button can be pressed now.
- **Local simulation** (`sim`): forecasts, clients on copies of the star and the player that every action and view
  works on, played on by the star's own logic, their orders never reaching the server; and the changes only the server
  makes (credits, hydrogen, shipments, artifacts, time away), on a copy alone, for plans and tests.
- **Asking the server** as the game's screens do: the corporation's stars, the orders it holds for a White Star's
  later ticks, and its members' Red Star levels.
- **Records**: a replay of the client's star in the capture tool's format, the fast-forward of the time away the
  client makes on arriving, and the ships destroyed, lost and gone, with each player's damage and hydrogen.
- **Recordings, offline**: say what a kept message is, rebuild a star from its messages and play it on as the client
  did, comparing checksums, and export a kept star or player message as the capture tool does.
- **Routes and prices**: the warp lanes a move flies through, the sector at a point, what a building or a speed-up
  costs, and the game's tables a plan reads.
- **A send gate** to narrow what a program may send, a message listener to record what it sends and receives, and a
  log you can take over.
- **An unstable tier**, opt-in, for programs that record, replay or predict: events raised from inside the game's
  logic (ships arriving and leaving, orders run or skipped), every message's bytes, and the game's runtime itself.

```cpp
#include <hslabs/hslabs.hpp>

auto client = hslabs::Client::Open("state");   // starts the runtime from HSLABS_GAME, the game's folder
client->Connect();
while (!InAStar(client->State())) client->Step();   // log in, stepping about every frame

auto star = client->ReadStar();
auto plan = client->MoveShip(ship, planet, false, /*send=*/false);
if (plan) client->MoveShip(ship, planet, false, /*send=*/true);
else std::cout << "the game says no: " << plan.Reason << "\n";
```

## Documentation

| Guide | What it covers |
|---|---|
| [Getting started](docs/getting-started.md) | from your copy of the game to a first program |
| [How the SDK works](docs/concepts.md) | the game's code, the index, the state folder, threads, ids, outcomes |
| [Using the C++ API](docs/cpp-guide.md) | a program from start to finish with `hslabs::Client` |
| [Using the C API](docs/c-guide.md) | the same in C, and notes for bindings in other languages |
| [Actions](docs/actions.md) | every action and the button it matches |
| [Views](docs/views.md) | what the views hold |
| [Local simulation](docs/sim.md) | forecasts, and changing a copy of the star for plans and tests |
| [The unstable tier](docs/unstable.md) | events, message taps, forecasts, fights, replays, exports and the runtime |
| [Troubleshooting](docs/troubleshooting.md) | common problems and what they mean |

`make docs` builds the reference for every type and function into `build/docs`, with these guides.

## Building

Everything builds and runs in Docker on an arm64 host; nothing runs on the host itself. `examples/` holds small
programs: in C, link an account, print the star, move a ship and keep a session's messages; in C++, sum up the star,
plan the upkeep of your star (repairs and building upgrades, with their costs) without sending anything, forecast what a
scan will reveal, rebuild a kept session offline and check it against the client's checksums, and export a kept star or
player message as the capture tool does.

```
make build                      the library, hslabs-selfcheck and the examples, into build/
make test                       the tests that need no game
make selfcheck GAME=<folder>    checks that build against everything the SDK uses
make docs                       the reference, from the headers, into build/docs
```

In CMake: `add_subdirectory(sdk)` (or FetchContent, or `find_package(hslabs)` after an install), then
`target_link_libraries(app PRIVATE hslabs::sdk)`; `hslabs::sdk_unstable` adds the unstable tier. Any other build, C
program or binding in another language links `libhslabs.so` (`-lhslabs`) with `hslabs.h`; the Go binding is
[sdk-go](https://github.com/hades-star-labs/sdk-go).

## Layout

| Folder | What it holds |
|---|---|
| `include/hslabs.h` | the C API, for C and for bindings in other languages |
| `include/hslabs/` | the C++ API: `hslabs.hpp` (the client, its actions and views, by the game's ids), `rebuilt_star.hpp` (recordings, offline), `views.hpp`, `common/`; `unstable/` the game's internals, with no promise across releases (`HSLABS_UNSTABLE`, target `hslabs::sdk_unstable`) |
| `src/` | their code; `runtime/` loads the game's library, makes its name index and runs its NativeAOT runtime |
| `tools/selfcheck/` | `hslabs-selfcheck` |
| `examples/` | small programs, built by `make build` |
| `tests/` | the tests that need no game, run by `make test` |
| `docs/` | the guides, and the reference's configuration |

## What it is not

- **Nothing of the game ships here.** No game library, symbol index, data tables, decompiled code, keys or art. The SDK
  runs against the user's own copy of the game, taken from their own device, as the getting-started guide says.
- **Not affiliated with or endorsed by** the game's developer or publisher. The game's name is used only to say what
  the SDK works with.

## Use at your own risk

This is a research project. Using a third-party client may break the game's terms of service, and an account may be
banned. You are responsible for how you use it. The software comes with no warranty (see LICENSE).

## Licence

MIT. See [LICENSE](LICENSE). `third_party/and64inlinehook` is And64InlineHook (MIT, its own `LICENSE`);
`third_party/doctest` is doctest (MIT, its own `LICENSE.txt`), for the tests; `include/hslabs/unstable/json` is JSON for
Modern C++ v3.12.0 (MIT, its own `LICENSE.MIT`), for the replay recorder.