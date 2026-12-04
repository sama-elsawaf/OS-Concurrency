#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "support.h"
#include "request.h"
#include "queue.h"
#include "pool.h"
#include "stats.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

/* Ctrl+C handling, in the style of the IPC lab (stubborn.c, timer.c).
 * The handler only counts presses and uses write(), which is safe here.
 * First press: stop accepting and shut down cleanly (drain, join, stats).
 * Second press: quit immediately. */
static volatile sig_atomic_t presses = 0;

static void on_sigint(int signum) {
    (void)signum;
    presses++;
    if (presses >= 2) {
        (void)!write(STDERR_FILENO, "Second Ctrl+C: exiting now.\n", 28);
        _exit(130);
    }
    (void)!write(STDERR_FILENO, "Ctrl+C: finishing after the next request "
                 "(press again to quit now).\n", 67);
}

static void usage(void) {
    fprintf(stderr, "Usage: wserver [-d dir] [-p port] [-t workers] "
                    "[-b capacity] [-s FIFO|SFF] [-n requests]\n");
}

int main(int argc, char **argv) {
    const char *directory = "www";
    int port = 8003, workers = 2, capacity = 8, use_sff = 0, limit = 0;
    int option;

    /* Validate every setting before the server starts. */
    while ((option = getopt(argc, argv, "d:p:t:b:s:n:")) != -1) {
        switch (option) {
            case 'd': directory = optarg; break;
            case 'p': port = number(optarg, 1, 65535); break;
            case 't': workers = number(optarg, 1, MAX_WORKERS); break;
            case 'b': capacity = number(optarg, 1, MAX_WAITING); break;
            case 's':
                if (strcmp(optarg, "FIFO") == 0) use_sff = 0;
                else if (strcmp(optarg, "SFF") == 0) use_sff = 1;
                else {
                    fprintf(stderr, "Invalid policy: %s (use FIFO or SFF)\n", optarg);
                    return EXIT_FAILURE;
                }
                break;
            case 'n': limit = number(optarg, 0, MAX_REQUESTS); break;
            default: usage(); return EXIT_FAILURE;
        }
    }
    if (optind != argc) { usage(); return EXIT_FAILURE; }

    /* Queue and statistics first, then the server, then the workers. */
    queue_init(capacity, use_sff);
    stats_init();
    server_start(directory, port);
    signal(SIGINT, on_sigint);
    pool_start(workers);
    fprintf(stderr, "LISTEN port=%d mode=concurrent workers=%d capacity=%d "
                    "policy=%s limit=%d\n", port, workers, capacity,
            use_sff ? "SFF" : "FIFO", limit);

    /* Accept loop: only valid file requests count towards the limit. */
    /* accept_request() blocks, so after Ctrl+C the loop ends once the
     * request already being waited for has been accepted and queued
     * (it is still served: no accepted request is discarded). */
    for (int count = 0; (limit == 0 || count < limit) && presses == 0; ++count) {
        request_t request;
        request.request_id = accept_request();
        request.file_size = request_size(request.request_id);
        request.queued_at = 0;          /* set by queue_add() on admission */
        queue_add(request);             /* waits here if the queue is full */
    }

    /* Shutdown order: stop arrivals, let workers drain and exit, then
     * report statistics and close the server. */
    queue_close();
    pool_join();
    stats_print();
    server_stop();
    return EXIT_SUCCESS;
}