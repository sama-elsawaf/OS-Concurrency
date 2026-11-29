/* Connect the modules here. See README.md for the function contracts. */
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "support.h"
#include "request.h"
#include "queue.h"
#include "pool.h"
#include "stats.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    /* TODO: read and validate settings (see baseline.c for parsing).
     * Initialize the queue, statistics, and server before starting workers.
     * Accept requests, build request_t records, and add them to the queue.
     * At the request limit, close the queue, join workers, print statistics,
     * and close the server. */
    fputs("Complete your server implementation before running it.\n", stderr);
    return EXIT_FAILURE;
}
