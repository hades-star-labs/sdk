// The unstable tier's opt-in. Its headers give the game's internals: the runtime, the game's classes by name, hooks,
// and the actions and client on the runtime's objects. They follow the game's builds, with no promise across releases.
#pragma once

#ifndef HSLABS_UNSTABLE
#error \
    "hslabs/unstable/ is the SDK's unstable tier: the game's internals, with no promise across releases or game builds. Define HSLABS_UNSTABLE (in CMake, link hslabs::sdk_unstable) to use it."
#endif
