# hslabs SDK

A C++ library for writing programs that play Hades' Star as its own client does: connect and log in, read the state the
server sends, and send orders as the game's UI does, each through the client's own checks. A C API (`hslabs.h`) beside
the C++ one is the interface for bindings in other languages.

**Status: in development. Nothing here is usable yet.**

## What it is

- **Actions**: one per operation a player does in the game's UI (move a ship, jump, activate a module, load and unload),
  each passing the same checks the game's client makes before it sends, and returning the game's outcome.
- **Views**: read-only state the client builds from what the server sends: stars, ships, players, the corporation.
- **Events**: messages and connection changes as they arrive.

An unstable tier, behind its own headers, CMake target and opt-in, gives access to the game's internals for programs
that record, replay or predict. It carries no promise across releases and cannot send.

## What it is not

- **Nothing of the game ships here.** No game library, symbol index, data tables, decompiled code, keys or art. The SDK
  runs against the user's own copy of the game, taken from their own device; a guide will say how.
- **Not affiliated with or endorsed by** the game's developer or publisher. The game's name is used only to say what
  the SDK works with.

## Use at your own risk

This is a research project. Using a third-party client may break the game's terms of service, and an account may be
banned. You are responsible for how you use it. The software comes with no warranty (see LICENSE).

## Licence

MIT. See [LICENSE](LICENSE).
