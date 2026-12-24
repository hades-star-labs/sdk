/* Prints the account in <state>/login.info as `<account id>:<password>`, for HSLABS_ACCOUNT or the file
 * HSLABS_ACCOUNT_FILE names. Offline: it reads the folder only. The login goes to standard output alone: keep it as
 * you would a password.
 *
 *   export_account <libHs.App.Android.so> <state folder> */
#include "finish.h"
#include <hslabs.h>

#include <stdio.h>

static int run(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: export_account <libHs.App.Android.so> <state folder>\n");
        return 2;
    }
    char error[512], login[128];
    if (hslabs_start(argv[1], error, sizeof error) != 0) {
        fprintf(stderr, "the runtime did not start: %s\n", error);
        return 1;
    }
    if (hslabs_export_account(argv[2], login, sizeof login, error, sizeof error) != 0) {
        fprintf(stderr, "no login: %s\n", error);
        return 1;
    }
    printf("%s\n", login);
    return 0;
}

int main(int argc, char **argv) { example_finish(run(argc, argv)); }
