# Troubleshooting

## Setting up

**`make selfcheck` cannot find the library.** `GAME` must be a folder holding
`libHs.App.Android.so` (and `csv/` for the self-check). See [Getting started](getting-started.md) for where they come
from in the game's package.

**`make selfcheck` reports failures.** The game was probably updated and something the SDK relies on moved. If the
runtime does not start with "could not index", the SDK's indexer does not know the build; otherwise a name it uses is
gone or changed. Either way the SDK needs an update for that build; `COMPATIBILITY.md` lists the builds checked.

**Everything runs slowly.** The game's library is built for arm64. On another kind of machine Docker emulates the
processor, which works but is much slower.

## Starting and connecting

**The program crashes as it ends.** It returned from `main` or called `exit` while the game's threads still run. End it
with `_exit` after flushing its output ([ending the process](concepts.md)).

**"the runtime has started already".** `Start` (`hslabs_start`) runs once per process. Start once at the beginning,
and open and close clients after it as you need.

**"the runtime has not started".** Call `Start` (`hslabs_start`) first, or set `HSLABS_GAME` to the folder holding
the game's `libHs.App.Android.so`, and opening a client starts it.

**"a client is open already".** Only one client can be open at a time. Close the first before opening another.

**`Connect` returns NotFound.** The state folder holds no account and none is given in the environment. Link one
first (`LinkDevice`, or `examples/link_device`), make one (`CreateAccount`), or give one in `HSLABS_ACCOUNT` or
`HSLABS_ACCOUNT_FILE`.

**"does not hold `<account id>:<password>`".** `HSLABS_ACCOUNT`, or the file `HSLABS_ACCOUNT_FILE` names, holds
something other than a login. Write it as one line: the account id, a colon, then the password as a GUID.

**Every action returns NoStar.** The client is not logged in or not in a star yet. Keep stepping until the connection
shows `LoggedIn`, a `Star` and no `InTransition`; logging in takes a few seconds and can take up to two minutes.

**The connection is lost soon after logging in.** Look at `LostText`. Usually the account was logged in somewhere
else, such as the game on your phone: one login per account. When `LostFinal` is set, connecting again would not help,
or would take the account back from whoever is playing it.

**`ReloadRequested` is set.** The server sent newer data tables. Close the client and open a new one.

## Acting

**An action is Refused.** That is the game's own answer. `Reason` holds the game's words and `ReasonId` its text id
(such as `TID_...`): not enough hydrogen, a module cooling down, a ship that is not yours. Read the view again: the
state may have moved on.

**An action is NotFound.** The id is not in the star the client is in now. Object ids belong to one star; after a
visit, read the new star's view.

**A sent order changes nothing.** Keep stepping. The server runs an order at a tick it chooses, and the client applies
it when the server says so. The next view shows the result.

**NotSent.** The game's checks passed, but the client held the order back. Step on and try again.

## Recordings and forecasts

**A rebuilt star fails to load, or its checksums never match.** The star is set up on the game's data tables, which
opening a client loads. Open a client that never connects, on the tables the recording was made with, before loading:
the server changes tables without a game update, and a star rebuilt on other tables drifts from the client's.

**`ExportRecordedMessage` fails.** It needs a client open too, for the same tables.

**A forecast's order comes back Refused when the real one would be taken.** A forecast's player stays as it was
made: what the server adds as the star plays on does not reach it, and orders sent and not yet run are not in the
copy. Make the forecast after the server has run them, or set what the order needs with `sim` ([Local
simulation](sim.md)).

**A `sim` call comes back Refused.** Every `sim` call but opening a forecast refuses a client that is not one: open a
forecast and change that.

**A forecast stops working after its client closes.** A forecast lasts only while the client it was made from does:
close each forecast first.

## Logs

The SDK and the game's client write to standard output. To take the lines yourself, set a log sink
(`hslabs_set_log`). Lines marked as from the client are the game's own.
