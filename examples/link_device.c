/* Links an account to a state folder from the code the game shows under Link Device, writing <state>/login.info.
 *
 *   link_device <libHs.App.Android.so> <names.tsv> <state folder> <code> */
#include <hslabs.h>

#include <stdio.h>

int main(int argc, char **argv) {
    if (argc != 5) {
        fprintf(stderr, "usage: link_device <libHs.App.Android.so> <names.tsv> <state folder> <code>\n");
        return 2;
    }
    char error[512];
    if (hslabs_start(argv[1], argv[2], error, sizeof error) != 0) {
        fprintf(stderr, "the runtime did not start: %s\n", error);
        return 1;
    }
    if (hslabs_link_device(argv[3], argv[4], NULL, NULL, error, sizeof error) != 0) {
        fprintf(stderr, "not linked: %s\n", error);
        return 1;
    }
    printf("linked\n");
    return 0;
}
