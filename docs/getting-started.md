# Getting started

Everything builds and runs in Docker, on an arm64 host: the game's
library is built for Android arm64 and needs bionic, so the SDK and programs using it run in an Android userland.

## 1. The game's files

The SDK ships nothing of the game. From your own copy of the game (the Android app, as installed on your device, or
its package), put in one folder:

- `libHs.App.Android.so`, the game's library: `lib/arm64-v8a/libHs.App.Android.so` in the app's arm64 package (the
  base APK, or its `split_config.arm64_v8a.apk`);
- `csv/`, the game's data tables: `assets/LogicData/csv/*.csv` in the base APK. A client also takes the tables the
  server sends at login, so an older set works.

For example, with the APKs in the current folder:

    unzip -j split_config.arm64_v8a.apk lib/arm64-v8a/libHs.App.Android.so -d game
    unzip -j base.apk 'assets/LogicData/csv/*.csv' -d game/csv

## 2. The index

    make index GAME=<folder>

writes `<folder>/names.tsv`, the names, addresses and layouts the SDK reads the library by.

## 3. Check the build

    make selfcheck GAME=<folder>

checks every name and part the SDK uses against that build, one line a check: the names, the cryptography, the
connection's delegates and a client on the data tables. It exits 0 when every check passes. `COMPATIBILITY.md` lists
the builds checked so far.

## 4. Link an account

A client logs in with an account in its state folder (`<state>/login.info`). In the game, open Link Device to get a
code, then:

    build/link_device <libHs.App.Android.so> <names.tsv> <state folder> <code>

run in the build image. The state folder also holds the data tables (`<state>/csv`): the game folder works as one.

One login per account: logging in takes the account from wherever else it plays, the game on your device included.

## 5. A first program

`examples/print_star.c` logs in and prints the star the client opens; `examples/move_ship.c` plans a move, and sends
it with `--send`. Both are built by `make build`. A program:

1. calls `hslabs_start` once, on the thread that is the client's from then on;
2. opens a client on its state folder (`hslabs_open_client`) and connects (`hslabs_connect`);
3. calls `hslabs_step` about every frame, acting between steps on the same thread, as the game's UI does;
4. reads views (`hslabs_read_star`) and makes actions (`hslabs_move_ship` and the rest), each with `send` 0 to make
   the game's checks only, or 1 to send as the UI would;
5. closes the client, which leaves.

In C++ the same is `hslabs::Client` (`<hslabs/hslabs.hpp>`): `examples/star_summary.cpp`. The reference (`make
docs`, into `build/docs`) documents every type and function.
