#include "queue.h"
#include "support.h"
#include "compat_sem.h"
#include <pthread.h>
#include <stdlib.h>

/* Queue operations are described in queue.h. */

void queue_init(int capacity, int use_sff) {
    (void)capacity;
    (void)use_sff;
    /* TODO: initialize storage, policy, and synchronization. */
    abort();
}

void queue_add(request_t request) {
    (void)request;
    /* TODO: wait for space and admit the request with its entry time. */
    abort();
}

int queue_take(request_t *out) {
    (void)out;
    /* TODO: wait for work or closure; remove the next request if present. */
    abort();
}

void queue_close(void) {
    /* TODO: end arrivals and allow all workers to finish. */
    abort();
}
