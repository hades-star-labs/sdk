# hslabs SDK

A C++ library for writing programs that play Hades' Star as its own client does: connect and log in, read the state the
server sends, and send orders as the game's UI does, each through the client's own checks. A C API (`hslabs.h`) beside
the C++ one is the interface for bindings in other languages.

**Status: in development, before its first release.** The API changes without notice until then. Checked against
game build 66253 (`COMPATIBILITY.md`).

## What it is

- **Actions**: one per operation a player does in the game's UI (move a ship, jump, activate a module, load and unload),
  each passing the same checks the game's client makes before it sends, and returning the game's outcome.
- **Views**: read-only state the client builds from what the server sends: stars, ships, players, the corporation.
- **Events**: messages and connection changes as they arrive.

An unstable tier, behind its own headers, CMake target and opt-in, gives access to the game's internals for programs
that record, replay or predict. It carries no promise across releases and cannot send.

## Getting started

Everything builds and runs in Docker on an arm64 host (`make build`, `make index`, `make selfcheck`); nothing runs on
the host itself. `docs/getting-started.md` goes from your copy of the game to a first program, and `examples/` holds
small programs: in C, link an account, print the star and move a ship; in C++, sum up the star.

```
make build                      the library, hslabs-selfcheck and the examples, into build/
make index GAME=<folder>        the symbol index of your copy of the game's library
make selfcheck GAME=<folder>    checks that build against everything the SDK uses
make docs                       the reference, from the headers, into build/docs
```

In CMake: `add_subdirectory(sdk)` (or FetchContent, or `find_package(hslabs)` after an install), then
`target_link_libraries(app PRIVATE hslabs::sdk)`; `hslabs::sdk_unstable` adds the unstable tier.

## Layout

| Folder | What it holds |
|---|---|
| `include/hslabs.h` | the C API, for C and for bindings in other languages |
| `include/hslabs/` | the C++ API: `hslabs.hpp` (the client, its actions and views, by the game's ids), `views.hpp`, `common/`; `unstable/` the game's internals, with no promise across releases (`HSLABS_UNSTABLE`, target `hslabs::sdk_unstable`) |
| `src/` | their code; `runtime/` loads the game's library and runs its NativeAOT runtime |
| `tools/name-index/` | makes the symbol index from the user's library |
| `tools/selfcheck/` | `hslabs-selfcheck` |
| `examples/` | small programs, built by `make build` |
| `docs/` | the guides, and the reference's configuration |

## What it is not

- **Nothing of the game ships here.** No game library, symbol index, data tables, decompiled code, keys or art. The SDK
  runs against the user's own copy of the game, taken from their own device; a guide will say how.
- **Not affiliated with or endorsed by** the game's developer or publisher. The game's name is used only to say what
  the SDK works with.

## Use at your own risk

This is a research project. Using a third-party client may break the game's terms of service, and an account may be
banned. You are responsible for how you use it. The software comes with no warranty (see LICENSE).

## Licence

MIT. See [LICENSE](LICENSE). `third_party/and64inlinehook` is And64InlineHook (MIT, its own `LICENSE`).
