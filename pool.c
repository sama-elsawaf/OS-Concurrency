#include "pool.h"
#include "queue.h"
#include "stats.h"
#include "support.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

/* Fixed pool of worker threads. Workers are created once and reused:
 * each loops on queue_take() until the queue is closed and empty. */

static pthread_t workers[MAX_WORKERS];
static int started = 0;

static void *worker_main(void *argument) {
    (void)argument;
    request_t request;
    while (queue_take(&request)) {
        double start = now_seconds();
        int success = serve_request(request.request_id);
        double end = now_seconds();
        stats_record(start - request.queued_at, end - start, success);
    }
    return NULL;
}

void pool_start(int worker_count) {
    if (worker_count < 1 || worker_count > MAX_WORKERS || started) {
        fprintf(stderr, "pool_start: invalid call\n");
        exit(EXIT_FAILURE);
    }
    for (int i = 0; i < worker_count; ++i) {
        if (pthread_create(&workers[i], NULL, worker_main, NULL) != 0) {
            fprintf(stderr, "pool_start: cannot create worker %d\n", i);
            exit(EXIT_FAILURE);
        }
        started++;
    }
}

void pool_join(void) {
    for (int i = 0; i < started; ++i) {
        if (pthread_join(workers[i], NULL) != 0) {
            fprintf(stderr, "pool_join: cannot join worker %d\n", i);
            exit(EXIT_FAILURE);
        }
    }
    started = 0;
}