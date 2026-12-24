/* Logs in and keeps every message the client sends and receives for a while, one file each, for a program to read or
 * rebuild the star from later (examples/rebuild_recording). Messages that carry a login are never given, so never kept.
 *
 *   record_messages <libHs.App.Android.so> <state folder> <out folder> <seconds> */
#include "finish.h"
#include "login.h"

#include <stdlib.h>

typedef struct recording {
    const char *folder;
    int count;
} recording;

/* Runs on the connection's threads: keep it short. The steps run on the main thread, which never touches `count`
 * while the client is open but through here. */
static void keep(const hslabs_connection_message *message, void *context) {
    recording *kept = context;
    if (message->withheld || message->size == 0) return;
    char path[1024];
    snprintf(path, sizeof path, "%s/%05d-%s-%s.bin", kept->folder, kept->count++, message->from_server ? "in" : "out",
             message->name);
    FILE *file = fopen(path, "wb");
    if (!file) return;
    fwrite(message->bytes, 1, (size_t)message->size, file);
    fclose(file);
}

static int run(int argc, char **argv) {
    if (argc != 5) {
        fprintf(stderr, "usage: record_messages <libHs.App.Android.so> <state folder> <out folder> <seconds>\n");
        return 2;
    }
    recording kept = {argv[3], 0};
    /* Set before connecting, so the login's answers and the first star are kept too. */
    hslabs_set_message_listener(keep, &kept);
    hslabs_client *client = example_log_in(argv[1], argv[2]);
    if (!client) return 1;
    for (int frame = 0; frame < atoi(argv[4]) * 60; frame++) {
        hslabs_step(client);
        example_sleep_frame();
    }
    hslabs_close_client(client);
    hslabs_set_message_listener(NULL, NULL);
    printf("kept %d messages in %s\n", kept.count, kept.folder);
    return 0;
}

int main(int argc, char **argv) { example_finish(run(argc, argv)); }
