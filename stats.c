#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "stats.h"

static pthread_mutex_t lock;
static int completed = 0;
static int failed = 0;
static double total_queue = 0;
static double total_service = 0;

void stats_init(void) {
    completed = 0;
    failed = 0;
    total_queue = 0;
    total_service = 0;

    if (pthread_mutex_init(&lock, NULL) != 0) {
        fprintf(stderr, "could not set up the stats lock\n");
        exit(1);
    }
}

void stats_record(double queue_seconds, double service_seconds, int success) {
    pthread_mutex_lock(&lock);

    completed++;
    if (!success) {
        failed++;
    }
    total_queue += queue_seconds;
    total_service += service_seconds;

    pthread_mutex_unlock(&lock);
}

void stats_print(void) {
    double mean_queue = 0;
    double mean_service = 0;

    // only divide if something finished, otherwise we'd divide by zero
    if (completed > 0) {
        mean_queue = total_queue / completed;
        mean_service = total_service / completed;
    }

    printf("completed,failed,mean_queue_seconds,mean_service_seconds\n");
    printf("%d,%d,%.6f,%.6f\n", completed, failed, mean_queue, mean_service);

    pthread_mutex_destroy(&lock);
}