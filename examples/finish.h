/* How the examples end: the game's threads may still run, so the process ends without tearing the runtime down, as
 * every program on the SDK should. Returning from main, or exit(), runs the C++ destructors of the library's statics
 * while those threads use them. */
#ifndef EXAMPLES_FINISH_H
#define EXAMPLES_FINISH_H

#include <stdio.h>
#include <unistd.h>

static void example_finish(int code) {
    fflush(NULL);
    _exit(code);
}

#endif
