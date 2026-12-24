/* Links an account to a state folder from the code the game shows under Link Device, writing <state>/login.info.
 *
 *   link_device <libHs.App.Android.so> <state folder> <code> */
#include "finish.h"
#include <hslabs.h>

#include <stdio.h>

static int run(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "usage: link_device <libHs.App.Android.so> <state folder> <code>\n");
        return 2;
    }
    char error[512];
    if (hslabs_start(argv[1], error, sizeof error) != 0) {
        fprintf(stderr, "the runtime did not start: %s\n", error);
        return 1;
    }
    if (hslabs_link_device(argv[2], argv[3], NULL, NULL, error, sizeof error) != 0) {
        fprintf(stderr, "not linked: %s\n", error);
        return 1;
    }
    printf("linked\n");
    return 0;
}

int main(int argc, char **argv) { example_finish(run(argc, argv)); }
