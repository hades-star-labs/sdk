# How the SDK works

This page explains the ideas the rest of the documentation relies on. Read it once before writing a program; it is
short.

## Your copy of the game does the work

The SDK ships nothing of the game. It loads the game's own Android library from your copy of the game and runs the
game's own client code: the code that connects, logs in, keeps a star in step with the server and checks every order
before it is sent. The SDK adds the glue a program needs to drive that client without the game's screens.

Because the game's code does the work, an order the SDK sends is one the game itself would send, built and checked the
same way. Nothing reaches the server that the game's UI could not have sent.

The library is built for Android on arm64, so the SDK and your program run in an Android userland. This repository's
Docker image provides one; you need an arm64 machine to run it at full speed.

## The name index

The game's library has no list of its classes and methods that a program can look up by name. At start the SDK reads
your copy of the library and makes its name index, in under a second: every class, method and field the SDK needs,
with its address and layout in that build, each found from the library's own metadata and code, never from an address
written down. A new game build needs nothing more than its library; `make selfcheck` tells you whether the SDK works
with it.
When a build moves something the indexer looks for, `Start` fails and says what it did not find; the self-check's
second line shows what the index holds.

## The state folder

A client keeps everything it needs between runs in one folder you choose:

| In the folder | What it is |
|---|---|
| `csv/` | the game's data tables, from your copy of the game; the server sends newer ones at login |
| `login.info` | the account the client logs in with, written when you link a device or make a new account |
| `spare/` | the login of a spare account: a new player account the SDK makes on the game's server at the first link, to submit the Link Device code from (see below) |

`login.info` and `spare/login.info` are the keys to their accounts. Keep them private, as you would a password.

### How linking works

The game links a device only for a player who is already logged in, so the SDK links as a logged-in player would:

1. **The spare account.** At the first link the SDK starts a new game, as the game's standalone build does: the server
   makes a new player account with one of the game's default names, and its login is saved in `spare/login.info`. Later
   links log in to that spare instead of making another.
2. **The code.** Once the spare's star has loaded, the SDK submits your Link Device code, as the game's Link Device
   dialog does.
3. **Your account.** The server answers with the account the code belongs to: its id and password. The SDK saves them
   in `login.info` and leaves.

From then on the client logs in to your account from `login.info`. The spare stays as a player of its own on the
server; it plays no further part except in a later link. Linking also saves any newer data tables the server sends into
`csv/`. A folder that already holds an account refuses to link another: remove its `login.info` first.

### A new account

`CreateAccount` (`hslabs_create_account` in C) makes a new player account in place of linking one, as the game does
when you start a new game: the server makes the player, with one of the game's default names, and its login goes in
`login.info`. It is a real player on the server. A folder that already holds an account refuses to make another.

### An account bound to Steam

`SignInWithSteamTicket` (`hslabs_sign_in_with_steam_ticket` in C) signs in to the account bound to a Steam account, as
the game's Steam build does: it sends a login ticket Steam gave Hades Star for that account, and the client saves the
account it logs in to in `login.info`. The ticket comes from Steam's own library on a computer signed in to that Steam
account (`ISteamUser::GetAuthSessionTicket`, as the game asks for one, up to 1024 bytes); the SDK takes the ticket's
bytes and never asks Steam itself. A ticket holds only while the program that asked for it keeps it open, so sign in
before that program ends. It never makes an account: a Steam account with none is refused. A folder that already holds
an account refuses to sign in to another.

### A login given in the environment

A program can be given its account's login in place of `login.info`, as one line, `<account id>:<password>`:

| Variable | What it holds |
|---|---|
| `HSLABS_ACCOUNT` | the login itself |
| `HSLABS_ACCOUNT_FILE` | the path of a file holding it, such as a Docker secret (`/run/secrets/<name>`) |

`HSLABS_ACCOUNT` wins when both are set. An empty value or file gives no login, so `login.info` is used. The SDK saves a
given login in a folder of the process's own, under `$TMPDIR` (or `/tmp`), and logs in from there; the state folder is
left as it is. A value that is not a login stops the client opening, with a message that leaves the value out.

For example, a login could look like this (the values here are made up):

    5629499534213120:3f2b8c1e-9d4a-4e6b-a1c7-58e0d2f4b9a3

With Docker Compose, a secret keeps the login out of the container's environment and out of `docker inspect`:

```yaml
services:
  bot:
    environment:
      HSLABS_ACCOUNT_FILE: /run/secrets/account
    secrets: [account]
secrets:
  account:
    file: ./account    # readable by its owner only
```

### Your login as text

`ExportAccount` (`hslabs_export_account` in C) reads the account in a state folder's `login.info` and gives its login
as that line, so a folder linked once can be given to a program as a secret. It reads the folder only and never goes
online. `examples/export_account` prints it:

    build/export_account game/libHs.App.Android.so game > account
    chmod 600 account

The line is the account's password: keep it out of logs, and readable by its owner only.

### Keeping the startup key out of what you publish

The client's startup encryption is the AES key and IV every connection uses until the server's session key. The SDK
never gives them out. Instead, `HoldsStartupKey` (`hslabs_holds_startup_key`) tells whether some data holds either one,
raw, in hex or in base64, so a check can scan files before they are published. `StartupKeyFingerprint`
(`hslabs_startup_key_fingerprint`) gives the first 12 hex digits of SHA-256 over the key then the IV, to tell
whether two builds share a key.

## One thread, one frame at a time

The game's client runs on a single thread, one frame at a time, and the SDK keeps it that way:

1. **Start** the runtime once, on the thread that will be the client's thread for the rest of the process: `Start`
   with the game's files, or the first `Open` with the game's folder in `HSLABS_GAME`.
2. **Step** the client about every frame (60 times a second works well). Each step handles at most one message from
   the server and moves the star forward to the server's latest checkpoint.
3. **Act and read between steps**, on the same thread, as the game's UI handles a tap between frames.

Calling the SDK from another thread is not supported. If your program does slow work, do it on a thread of your own
and act on the result in a later step.

### Ending the process

The game's runtime is never torn down: it stays loaded, and its threads may still run, until the process ends. End
the process with `_exit` once the clients are closed and your output is flushed, never by returning from `main` or
calling `exit`: those run the destructors of the library's statics while the game's threads still use them, and the
process can crash on its way out. Every example ends this way (`examples/finish.h`). A Go program ends as it always
does: Go's exit runs no C++ destructors.

## Ids

The SDK talks about the game's things by the ids the game gives them:

| Id | Type | What it names |
|---|---|---|
| object id | `int` | a ship, planet, moon, station or other object, within the star the client is in |
| shipment id | `int` | a shipment or artifact, in a hold or offered at a planet |
| player id | `int64_t` | a player; ships and objects carry their owner's |
| star id | `int64_t` | a star system, for visiting it |

Read ids from the views, then pass them to the actions. Object ids belong to one star: after visiting another star,
read its view again.

## Actions: plan first, then send

Each action is one of the game's buttons. Every action takes a `send` flag:

- `send` false: the game's own checks run and nothing is sent. The result is **Planned** when the game would take the
  order, or **Refused** with the game's reason.
- `send` true: the same checks, then the order goes out through the client, as a tap in the UI would send it. The
  result is **Sent**.

Planning first is cheap and safe, so a program can try an order, show why it would be refused, and send it only when it
is ready.

## Outcomes

Every action returns an outcome:

| Result | Meaning | What to do |
|---|---|---|
| Planned | the game takes it; nothing was sent | send it when ready |
| Sent | sent to the server | step on; the star shows the result once the server runs it |
| Refused | the game would not send it | read `Reason`, the game's own words, and `ReasonId`, its text id |
| NotSent | the checks passed but the client held it back | step on and try again later |
| NotFound | no such ship or object in this star | read the view again; the id may be from another star |
| NoStar | not logged in, or between stars | wait until the connection says it is in a star |
| Failed | an error inside the library | read `Reason`; report it if it repeats |

An outcome also carries what the order costs, in the currency it costs: hydrogen in thousandths (`HydrogenFP3`: 1500
is 1.5 hydrogen), `Credits` or `Crystals`; for a jump, how many ships go and to which star.

## Views

A view is a snapshot of what the client knows, copied out at one tick: the star with its ships and objects, or the
player with their credits and hydrogen. It holds plain data, so it stays valid while the star moves on; read a new one
when you need the present. Each module in a view says whether its button can be pressed now and, when not, the game's
reason.

## One login per account

An account plays in one place at a time. When the SDK logs in, the game on your phone is logged out, and when the phone
logs in again, the SDK's connection ends. The connection state says so (`Lost`, with `LostFinal` set when connecting
again would only take the account back). Decide in your program who has the account, and do not fight over it.

## Two tiers

The SDK has a **stable** tier, kept compatible across releases: everything above, and the local simulation, replays, records of
fights and time away, and rebuilt stars the guides describe. The **unstable** tier is for programs that need more: the
game's internals, events raised from inside the game's logic, and the raw message bytes. The unstable tier is opt-in and
may change with any release or game build. See [The unstable tier](unstable.md).