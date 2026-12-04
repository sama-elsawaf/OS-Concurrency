#include "queue.h"
#include "support.h"
#include "compat_sem.h"

#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>
#include <stdio.h>

/* Shared queue data */
static request_t requests[MAX_WAITING];
static int count = 0;
static int capacity;
static int use_sff;
static int closed = 0;

/* Synchronization */
static pthread_mutex_t lock;
static sem_t slots;
static sem_t items;


/* Check semaphore operations */
static void check_sem(int result) {
    if (result == -1) {
        perror("Semaphore error");
        exit(EXIT_FAILURE);
    }
}


/* Lock the queue */
static void lock_queue(void) {
    if (pthread_mutex_lock(&lock) != 0) {
        fprintf(stderr, "Mutex lock error\n");
        exit(EXIT_FAILURE);
    }
}


/* Unlock the queue */
static void unlock_queue(void) {
    if (pthread_mutex_unlock(&lock) != 0) {
        fprintf(stderr, "Mutex unlock error\n");
        exit(EXIT_FAILURE);
    }
}


/* Initialize the queue */
void queue_init(int queue_capacity, int sff) {

    capacity = queue_capacity;
    use_sff = sff;
    count = 0;
    closed = 0;

    if (pthread_mutex_init(&lock, NULL) != 0) {
        fprintf(stderr, "Mutex initialization error\n");
        exit(EXIT_FAILURE);
    }

    check_sem(sem_init(&slots, 0, capacity));
    check_sem(sem_init(&items, 0, 0));
}


/* Add a request to the queue */
void queue_add(request_t request) {

    check_sem(sem_wait(&slots));

    lock_queue();

    request.queued_at = now_seconds();

    requests[count] = request;
    count++;

    unlock_queue();

    check_sem(sem_post(&items));
}


/* Take a request from the queue */
int queue_take(request_t *out) {

    check_sem(sem_wait(&items));

    lock_queue();

    /* Queue is closed and empty */
    if (count == 0 && closed) {

        unlock_queue();

        /* Pass shutdown signal to another worker */
        check_sem(sem_post(&items));

        return 0;
    }

    /* Select the request */
    int selected = 0;

    if (use_sff) {

        for (int i = 1; i < count; i++) {

            if (requests[i].file_size <
                requests[selected].file_size) {

                selected = i;
            }
        }
    }

    *out = requests[selected];

    /* Remove the selected request */
    for (int i = selected; i < count - 1; i++) {

        requests[i] = requests[i + 1];
    }

    count--;

    record_selection(out->request_id, count);

    unlock_queue();

    check_sem(sem_post(&slots));

    return 1;
}


/* Close the queue */
void queue_close(void) {

    lock_queue();

    closed = 1;

    unlock_queue();

    check_sem(sem_post(&items));
}
