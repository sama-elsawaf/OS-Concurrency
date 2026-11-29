/* Supplied sequential baseline. You may reuse its argument-parsing pattern. */
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "support.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int number(const char *text, int minimum, int maximum) {
    char *end;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno || !*text || *end || value < minimum || value > maximum) {
        fprintf(stderr, "Invalid setting: %s\n", text);
        exit(EXIT_FAILURE);
    }
    return (int)value;
}

int main(int argc, char **argv) {
    const char *directory = "www";
    int port = 8003, limit = 0, option;
    while ((option = getopt(argc, argv, "d:p:n:")) != -1) {
        switch (option) {
            case 'd': directory = optarg; break;
            case 'p': port = number(optarg, 1, 65535); break;
            case 'n': limit = number(optarg, 0, MAX_REQUESTS); break;
            default: return EXIT_FAILURE;
        }
    }
    if (optind != argc) return EXIT_FAILURE;
    server_start(directory, port);
    fprintf(stderr, "LISTEN port=%d mode=sequential limit=%d\n", port, limit);
    for (int count = 0; limit == 0 || count < limit; ++count)
        (void)serve_request(accept_request());
    server_stop();
    return EXIT_SUCCESS;
}
