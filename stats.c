#include "stats.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

/* Request counts and timings. */

void stats_init(void) {
    /* TODO: initialize the statistics. */
    abort();
}

void stats_record(double queue_seconds, double service_seconds, int success) {
    (void)queue_seconds;
    (void)service_seconds;
    (void)success;
    /* TODO: record the transfer result and durations. */
    abort();
}

void stats_print(void) {
    /* TODO: calculate the means and print the required CSV. */
    abort();
}
