# Using the C API

`hslabs.h` offers everything the C++ client does, in C: for C programs, and for bindings in other languages. Its
functions and structures mirror the C++ ones; [How the SDK works](concepts.md) explains the ideas behind both.

## Rules that apply everywhere

- Call every function on the client's thread, the one that started the runtime (`hslabs_start`, or the first
  `hslabs_open_client` without it), except `hslabs_set_log` and `hslabs_set_send_gate`, which may be called from any
  thread.
- `hslabs_start` is optional: without it, opening a client starts the runtime from the game folder the environment's
  `HSLABS_GAME` names (its `libHs.App.Android.so`).
- No C++ exception leaves the library. Errors come back as `HSLABS_FAILED` (or `-1` where a function returns `int`),
  with the reason in the outcome or the error buffer.
- Text is UTF-8, NUL-terminated, and cut to fit its buffer.
- Pass `NULL` for an outcome you do not need.

## Linking

Link `libhslabs.so` (`-lhslabs`, or `hslabs::shared` in CMake) and run with it where the loader finds it: add its
folder to `LD_LIBRARY_PATH`, keeping what the build image sets there, where the game's runtime finds ICU. A program built with CMake in the same tree can take the static library instead (`hslabs::sdk`),
which needs its objects taken whole and the program's symbols exported; the target does both.

## A program

```c
#include <hslabs.h>
#include <stdio.h>
#include <time.h>

int main(void) {
    char error[512];
    if (hslabs_start("game/libHs.App.Android.so", error, sizeof error) != 0) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    hslabs_outcome outcome;
    hslabs_client *client = NULL;
    if (hslabs_open_client("state", 0, &client, &outcome) != HSLABS_OK) {
        fprintf(stderr, "%s\n", outcome.reason);
        return 1;
    }
    if (hslabs_connect(client, &outcome) != HSLABS_SENT) {  /* SENT: connecting */
        fprintf(stderr, "%s\n", outcome.reason);
        hslabs_close_client(client);
        return 1;
    }
    for (;;) {
        hslabs_step(client);
        hslabs_connection state;
        hslabs_connection_state(client, &state);
        if (state.lost) break;
        if (state.logged_in && state.star != 0 && !state.in_transition) break;  /* in a star: act now */
        struct timespec frame = {0, 16000000};
        nanosleep(&frame, NULL);
    }
    /* ... read views and act here, between steps ... */
    hslabs_close_client(client);  /* leaves the game */
    return 0;
}
```

`examples/login.h` is this start, shared by the examples.

## Results

`hslabs_result` holds the same values as the C++ `Result`: `HSLABS_PLANNED` (or `HSLABS_OK` for calls that send
nothing), `HSLABS_SENT`, `HSLABS_REFUSED`, `HSLABS_NOT_SENT`, `HSLABS_NOT_FOUND`, `HSLABS_NO_STAR` and
`HSLABS_FAILED`. An action returns its result and fills in `hslabs_outcome`: the hydrogen cost in thousandths, a
jump's ships and target star, and when refused the game's reason (`reason`) and text id (`reason_id`).

## Views

A star view is a handle: read it, take what you need through the getters, then free it.

```c
hslabs_star_view *view = NULL;
if (hslabs_read_star(client, &view) == HSLABS_OK) {
    hslabs_star star;
    hslabs_star_info(view, &star);
    for (int i = 0; i < star.ship_count; i++) {
        hslabs_ship ship;
        hslabs_star_ship(view, i, &ship);
        printf("%s %d at %d,%d\n", ship.type, ship.id, ship.x, ship.y);
        for (int m = 0; m < ship.module_count; m++) {
            hslabs_module module;
            hslabs_star_ship_module(view, i, m, &module);
            printf("  %s%s\n", module.type, module.ready ? " ready" : "");
        }
    }
    hslabs_free_star(view);
}
```

The getters take an index from 0 to the count the parent gives, and return 0, or -1 for an index out of range. A
view's data is a copy, valid until it is freed. `hslabs_read_player` fills in a plain structure, with nothing to free.

## Actions

Each action takes the client, its arguments, `send` (0 to plan, 1 to send) and an optional outcome:

```c
hslabs_result result = hslabs_move_ship(client, ship_id, planet_id, 0, 0, &outcome);  /* plan */
if (result == HSLABS_PLANNED) hslabs_move_ship(client, ship_id, planet_id, 0, 1, &outcome);  /* send */
else if (result == HSLABS_REFUSED) printf("refused: %s\n", outcome.reason);
```

[Actions](actions.md) lists them all.

## The log

```c
static void to_my_log(const char *line, int from_client, void *context) {
    fprintf((FILE *)context, "%s%s\n", from_client ? "[game] " : "", line);
}

hslabs_set_log(to_my_log, stderr);
```

Lines arrive on whichever thread wrote them, so the sink must be quick and thread-safe. `hslabs_set_log(NULL, NULL)`
sends them to standard output again.

## The send gate

```c
static int only_moves(const hslabs_message *message, void *context) {
    if (message->command[0] == '\0') return 1;  /* not an order */
    return strcmp(message->command, "SetStaticObjectWaypoint") == 0;
}

hslabs_set_send_gate(only_moves, NULL);
```

The gate sees each message before it is sent and refuses it by returning 0. Its strings last only for the call. It
runs on the connection's thread and must not block or call the client.

## The message listener

```c
static void record(const hslabs_connection_message *message, void *context) {
    fprintf(context, "%d %s %d\n", message->from_server, message->name, message->size);
}

hslabs_set_message_listener(record, stdout);
```

The listener is called with every message the client sends and receives, a sent one once the send gate let it
through. Its bytes and name last only for the call. A message that carries a login has `withheld` set and no bytes. It runs on the
connection's threads and must not block.

## Recording a replay

`hslabs_record_replay(client, 1, keep_seconds)` records the client's star at each tick; `hslabs_read_replay` gives an
`hslabs_replay` to read with `hslabs_replay_info` (its star and clock) and `hslabs_replay_json` (the replay, in the
format of the game's C# capture tool), freed with `hslabs_free_replay`. `hslabs_read_replay_now` gives one frame of
the star as it is now, a forecast's copy included, with no recording.

## Recording the time away

`hslabs_record_fast_forwards(client, 1)` records each fast-forward the client makes of its player's own star as it
arrives; `hslabs_take_fast_forward` gives the oldest not yet taken as an `hslabs_fast_forward`, freed with
`hslabs_free_fast_forward`. `hslabs_fast_forward_info` gives its star, arrival, seconds, steps and number of states;
`hslabs_fast_forward_state` gives a state's seconds into it and the star then, an `hslabs_star_view` to read as any
other and free with `hslabs_free_star`.

## Forecasts

`hslabs_open_forecast` gives a client on a copy of the star a client is in now; every action and view takes it as it
takes the client. An order sent to it is scheduled into the copy (`HSLABS_SENT`), never sent to the server, or refused
with the game's reason. `hslabs_tick_forecast` plays the copy on, calling a step after each tick when one is given;
`hslabs_roll_counter` rolls its counter and `hslabs_reveal_sector` finishes a scan now. Close it with
`hslabs_close_client` before the client.

## Replaying a recording

`hslabs_replay_message` hands a client that never connected a message a recording kept, as its connection would: a
recorded login and star data put it in that star, offline. `hslabs_connect` refuses it afterwards.

## Rebuilt stars

`hslabs_read_recorded_message` says what a kept message is; `hslabs_load_rebuilt_star` sets up the star a snapshot
message gives, and `hslabs_rebuilt_star_schedule`, `_due`, `_tick` and `_checksum` play it on as the C++ guide's
`RebuiltStar` does. Lists are read into the handle (`_due`, `_ships`) and then item by item. Free the star with
`hslabs_free_rebuilt_star`. `hslabs_rebuilt_star_player_corporation`, `_record_departures` and `_take_departures` give
its players' corporations and the ships that left it, as the client's calls of those names do, and
`hslabs_read_recorded_held_orders` reads a recorded answer of held orders. `hslabs_export_recorded_message` exports a kept star or
player message as the capture tool does: `hslabs_recorded_export_info`, `_save_data` and `_json` read it, and
`hslabs_free_recorded_export` frees it. `hslabs_load_rebuilt_star_recording_fast_forward` loads a star recording the
fast-forward of its time away, which `hslabs_rebuilt_star_fast_forward` gives as an `hslabs_fast_forward`.
`hslabs_rebuilt_star_record_replay`, `_sample_replay`, `_note_replay_order`, `_note_replay_loss` and `_end_replay`
keep a rebuilt star's replay, given as an `hslabs_replay`.

## Writing bindings

- Every structure is plain data with fixed-size text buffers, safe to mirror in another language's FFI.
- `int64_t` fields hold player and star ids, which do not fit in 32 bits.
- The client handle is opaque; close it exactly once with `hslabs_close_client`.
- Keep calls on one thread. In a language with its own scheduler, give the client a dedicated thread and send it
  work.
