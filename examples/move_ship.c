/* Logs in and moves one of the player's ships to an object of the star, as tapping the ship and then the object does.
 * Without --send it makes the game's checks only and sends nothing.
 *
 *   move_ship <libHs.App.Android.so> <state folder> <ship> <object> [--send] */
#include "finish.h"
#include "login.h"

#include <stdlib.h>
#include <string.h>

static int run(int argc, char **argv) {
    if (argc != 5 && !(argc == 6 && strcmp(argv[5], "--send") == 0)) {
        fprintf(stderr, "usage: move_ship <libHs.App.Android.so> <state folder> <ship> <object> [--send]\n");
        return 2;
    }
    int send = argc == 6;
    hslabs_client *client = example_log_in(argv[1], argv[2]);
    if (!client) return 1;

    hslabs_outcome outcome;
    hslabs_result result = hslabs_move_ship(client, atoi(argv[3]), atoi(argv[4]), 0, send, &outcome);
    switch (result) {
        case HSLABS_PLANNED:
            printf("the game takes the move; nothing sent\n");
            break;
        case HSLABS_SENT:
            printf("sent\n");
            break;
        case HSLABS_REFUSED:
            printf("refused: %s %s\n", outcome.reason, outcome.reason_id);
            break;
        default:
            printf("result %d: %s\n", (int)result, outcome.reason);
            break;
    }
    /* A few seconds of steps, so the server's answer to an order sent is handled before leaving. */
    for (int frame = 0; send && frame < 3 * 60; frame++) {
        hslabs_step(client);
        example_sleep_frame();
    }
    hslabs_close_client(client);
    return result == HSLABS_PLANNED || result == HSLABS_SENT ? 0 : 1;
}

int main(int argc, char **argv) { example_finish(run(argc, argv)); }
