# Getting started

This guide takes you from your copy of the game to a program that logs in and reads your star. It takes about fifteen
minutes.

## What you need

- **Docker**, on an **arm64** machine. Everything builds and runs in containers; nothing is installed on the machine
  itself. The game's library is built for Android on arm64, so another kind of machine works only through emulation,
  slowly.
- **The game's Android package**, from your own device: the base APK and its arm64 split
  (`split_config.arm64_v8a.apk`). Tools that back up installed apps, or `adb pull` of the app's APK paths, give you
  these files.
- **An account** you can link: the game on your phone shows a Link Device code.

## 1. Build the SDK

    make build

builds the build image, the library, `hslabs-selfcheck` and the examples into `build/`. `make test` then runs the tests
that need no game.

## 2. Take the game's files

The SDK ships nothing of the game. Put two things from your copy of the game into one folder, here `game/`:

- `libHs.App.Android.so`, the game's library: `lib/arm64-v8a/libHs.App.Android.so` in the arm64 split (or in the base
  APK, if your package has no splits);
- `csv/`, the game's data tables: `assets/LogicData/csv/*.csv` in the base APK.

With the APKs in the current folder:

    unzip -j split_config.arm64_v8a.apk lib/arm64-v8a/libHs.App.Android.so -d game
    unzip -j base.apk 'assets/LogicData/csv/*.csv' -d game/csv

The data tables need not be the newest: the server sends its own at login.

## 3. Check the build

    make selfcheck GAME=game

checks the SDK against your build, one line per check: the names it uses, the game's cryptography, its connection and a
client opened on the data tables. Every line should pass, and it exits 0. If something fails, see
[Troubleshooting](troubleshooting.md).

## 4. Link an account

The client logs in with an account kept in a state folder. The `game/` folder already holds the data tables a state
folder needs, so use it as one. In the game on your phone, open Link Device and note the code, then, in the build
image:

    build/link_device game/libHs.App.Android.so game <code>

This writes `game/login.info`, your account's login. Keep it private: it is the key to the account. The first link
also makes a spare player account on the server, kept in `game/spare/`, to submit the code from
([how linking works](concepts.md)).

To use a new account rather than your own, make one with `Client::CreateAccount` (`hslabs_create_account` in C) in
place of linking: the server makes a new player, its login in `login.info`. A login can also be given in the
environment instead of `login.info` ([a login given in the environment](concepts.md)).

One login per account: when the SDK logs in, the game on your phone is logged out, and the other way round.

## 5. Run a first program

    build/print_star game/libHs.App.Android.so game

logs in, waits for your star, prints its ships and objects, and leaves. `build/star_summary` does the same in C++ and
lists your ships with their modules that are ready. `build/move_ship` plans a move and, with `--send`, sends it.
`build/plan_upkeep` plans repairing your damaged ships and upgrading your buildings, and prints what each would cost
or why the game refuses it, sending nothing.

More examples, each with its usage at the top of its source:

| Program | What it does |
|---|---|
| `forecast_scan` | forecasts what a scan will reveal, on a copy of your star, sending nothing (`sim`) |
| `record_messages` | keeps every message of a session, one file each |
| `rebuild_recording` | rebuilds a kept session's star offline and checks it against the client's checksums |
| `export_message` | exports a kept star or player message as JSON, as the game's capture tool does |

The last two never connect: they open a client only for the data tables, so give them a state folder whose `csv/`
holds the tables the session was kept with.

## Where next

- [How the SDK works](concepts.md): the ideas behind every program, in a few minutes' reading.
- [Using the C++ API](cpp-guide.md) or [Using the C API](c-guide.md): writing your own.
- [Actions](actions.md) and [Views](views.md): what a program can do and see.
