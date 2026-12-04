
#include "queue.h"
#include "support.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <signal.h>

#define TOTAL 1000

/* Shared variables */
static pthread_mutex_t test_lock = PTHREAD_MUTEX_INITIALIZER;

static int added = 0;
static int taken = 0;

static request_t taken_request;

static int seen[TOTAL];
static int total_taken = 0;


/* Create a request */
request_t make_request(int id, long long size) {

    request_t request;

    request.request_id = id;
    request.file_size = size;
    request.queued_at = 0;

    return request;
}


/* Check the order of requests */
int check_order(int *actual, int *expected, int size) {

    int correct = 1;

    for (int i = 0; i < size; i++) {

        if (actual[i] != expected[i]) {
            correct = 0;
        }
    }

    return correct;
}


/* TEST 1: FIFO ordering */
int test_fifo_order(void) {

    int actual[4];
    int expected[] = {1, 2, 3, 4};

    queue_init(4, 0);

    queue_add(make_request(1, 100));
    queue_add(make_request(2, 10));
    queue_add(make_request(3, 50));
    queue_add(make_request(4, 10));

    queue_close();

    for (int i = 0; i < 4; i++) {

        request_t request;
        queue_take(&request);

        actual[i] = request.request_id;
    }

    return check_order(actual, expected, 4);
}


/* TEST 2: SFF ordering and equal-size ties */
int test_sff_order(void) {

    int actual[4];
    int expected[] = {2, 4, 3, 1};

    queue_init(4, 1);

    queue_add(make_request(1, 100));
    queue_add(make_request(2, 10));
    queue_add(make_request(3, 50));
    queue_add(make_request(4, 10));

    queue_close();

    for (int i = 0; i < 4; i++) {

        request_t request;
        queue_take(&request);

        actual[i] = request.request_id;
    }

    return check_order(actual, expected, 4);
}


/* Helper thread for full_blocks */
void *add_thread(void *arg) {

    (void)arg;

    queue_add(make_request(2, 20));

    pthread_mutex_lock(&test_lock);
    added = 1;
    pthread_mutex_unlock(&test_lock);

    return NULL;
}


/* TEST 3: Full queue blocks and capacity one */
int test_full_blocks(void) {

    pthread_t thread;

    int first_check;
    int second_check;

    added = 0;

    queue_init(1, 0);

    queue_add(make_request(1, 10));

    pthread_create(&thread, NULL, add_thread, NULL);

    sleep(1);

    pthread_mutex_lock(&test_lock);
    first_check = added;
    pthread_mutex_unlock(&test_lock);

    request_t request;
    queue_take(&request);

    sleep(1);

    pthread_mutex_lock(&test_lock);
    second_check = added;
    pthread_mutex_unlock(&test_lock);

    pthread_join(thread, NULL);

    queue_take(&request);
    queue_close();

    return first_check == 0 &&
           second_check == 1 &&
           request.request_id == 2;
}


/* Helper thread for empty_blocks */
void *take_thread(void *arg) {

    (void)arg;

    queue_take(&taken_request);

    pthread_mutex_lock(&test_lock);
    taken = 1;
    pthread_mutex_unlock(&test_lock);

    return NULL;
}


/* TEST 4: Empty queue blocks */
int test_empty_blocks(void) {

    pthread_t thread;

    int first_check;
    int second_check;

    taken = 0;

    queue_init(2, 0);

    pthread_create(&thread, NULL, take_thread, NULL);

    sleep(1);

    pthread_mutex_lock(&test_lock);
    first_check = taken;
    pthread_mutex_unlock(&test_lock);

    queue_add(make_request(7, 100));

    sleep(1);

    pthread_mutex_lock(&test_lock);
    second_check = taken;
    pthread_mutex_unlock(&test_lock);

    pthread_join(thread, NULL);

    queue_close();

    return first_check == 0 &&
           second_check == 1 &&
           taken_request.request_id == 7;
}


/* Worker for shutdown and stress tests */
void *worker_thread(void *arg) {

    (void)arg;

    request_t request;

    while (queue_take(&request)) {

        if (request.request_id >= 0 &&
            request.request_id < TOTAL) {

            pthread_mutex_lock(&test_lock);

            seen[request.request_id]++;
            total_taken++;

            pthread_mutex_unlock(&test_lock);
        }
    }

    return NULL;
}


/* TEST 5: Close wakes idle workers */
int test_close_idle_workers(void) {

    pthread_t workers[4];

    queue_init(4, 0);

    for (int i = 0; i < 4; i++) {
        pthread_create(&workers[i], NULL, worker_thread, NULL);
    }

    sleep(1);

    queue_close();

    for (int i = 0; i < 4; i++) {
        pthread_join(workers[i], NULL);
    }

    return 1;
}


/* TEST 6: Close drains remaining requests */
int test_close_drains(void) {

    queue_init(3, 0);

    queue_add(make_request(1, 10));
    queue_add(make_request(2, 20));
    queue_add(make_request(3, 30));

    queue_close();

    for (int i = 1; i <= 3; i++) {

        request_t request;

        if (queue_take(&request) != 1 ||
            request.request_id != i) {

            return 0;
        }
    }

    request_t request;

    return queue_take(&request) == 0;
}


/* TEST 7: Capacity one stress test */
int test_capacity_one_stress(void) {

    pthread_t workers[4];

    memset(seen, 0, sizeof(seen));
    total_taken = 0;

    queue_init(1, 0);

    for (int i = 0; i < 4; i++) {
        pthread_create(&workers[i], NULL, worker_thread, NULL);
    }

    for (int i = 0; i < TOTAL; i++) {
        queue_add(make_request(i, i + 1));
    }

    queue_close();

    for (int i = 0; i < 4; i++) {
        pthread_join(workers[i], NULL);
    }

    /* Check every request was taken exactly once */
    for (int i = 0; i < TOTAL; i++) {

        if (seen[i] != 1) {
            return 0;
        }
    }

    return total_taken == TOTAL;
}


/* Main function */
int main(int argc, char *argv[]) {

    if (argc != 2) {
        fprintf(stderr, "Usage: ./test_queue test_name\n");
        return 1;
    }

    alarm(5);

    int result = 0;

    if (strcmp(argv[1], "fifo_order") == 0)
        result = test_fifo_order();

    else if (strcmp(argv[1], "sff_order") == 0)
        result = test_sff_order();

    else if (strcmp(argv[1], "full_blocks") == 0)
        result = test_full_blocks();

    else if (strcmp(argv[1], "empty_blocks") == 0)
        result = test_empty_blocks();

    else if (strcmp(argv[1], "close_idle_workers") == 0)
        result = test_close_idle_workers();

    else if (strcmp(argv[1], "close_drains") == 0)
        result = test_close_drains();

    else if (strcmp(argv[1], "capacity_one_stress") == 0)
        result = test_capacity_one_stress();

    else {
        fprintf(stderr, "Unknown test: %s\n", argv[1]);
        return 1;
    }

    alarm(0);

    if (result) {
        printf("PASS %s\n", argv[1]);
        return 0;
    }

    printf("FAIL %s\n", argv[1]);
    return 1;
}
