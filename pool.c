#include "pool.h"
#include "queue.h"
#include "stats.h"
#include "support.h"
#include <pthread.h>
#include <stdlib.h>

/* Add a thread entry function with this signature:
 *     static void *worker_main(void *argument)
 * It should take requests, time and serve them, and record the results. */

void pool_start(int worker_count) {
    (void)worker_count;
    /* TODO: create the workers and retain their thread handles. */
    abort();
}

void pool_join(void) {
    /* TODO: join every worker. */
    abort();
}
