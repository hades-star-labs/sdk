/* The examples' shared start: starts the runtime, opens a client on a state folder, logs in and waits until the client
 * is in a star. */
#ifndef EXAMPLES_LOGIN_H
#define EXAMPLES_LOGIN_H

#include <hslabs.h>

#include <stdio.h>
#include <time.h>

static void example_sleep_frame(void) {
    struct timespec frame = {0, 16 * 1000 * 1000};
    nanosleep(&frame, NULL);
}

/* Returns the client once it is in a star, or NULL after saying why. */
static hslabs_client *example_log_in(const char *library, const char *index, const char *state) {
    char error[512];
    if (hslabs_start(library, index, error, sizeof error) != 0) {
        fprintf(stderr, "the runtime did not start: %s\n", error);
        return NULL;
    }
    hslabs_outcome outcome;
    hslabs_client *client = NULL;
    if (hslabs_open_client(state, 0, &client, &outcome) != HSLABS_OK) {
        fprintf(stderr, "no client: %s\n", outcome.reason);
        return NULL;
    }
    if (hslabs_connect(client, &outcome) != HSLABS_SENT) {
        fprintf(stderr, "not connecting: %s\n", outcome.reason);
        hslabs_close_client(client);
        return NULL;
    }
    /* The login and the first star go on in the steps: one a frame, about two minutes at most. */
    for (int frame = 0; frame < 120 * 60; frame++) {
        hslabs_step(client);
        hslabs_connection connection;
        hslabs_connection_state(client, &connection);
        if (connection.lost) {
            fprintf(stderr, "connection lost: %s\n", connection.lost_text);
            hslabs_close_client(client);
            return NULL;
        }
        if (connection.logged_in && connection.star != 0 && !connection.in_transition) return client;
        example_sleep_frame();
    }
    fprintf(stderr, "no star after two minutes\n");
    hslabs_close_client(client);
    return NULL;
}

#endif
