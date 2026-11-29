#ifndef COURSE_QUEUE_H
#define COURSE_QUEUE_H

#include "request.h"

/* Initialize an empty queue before starting workers.
 * capacity: 1..MAX_WAITING; use_sff: 0 for FIFO, 1 for SFF. */
void queue_init(int capacity, int use_sff);

/* Wait for space, set request.queued_at at admission, and store a copy.
 * Called by the accepting thread; never called after queue_close(). */
void queue_add(request_t request);

/* Wait for work, select and remove a request, and copy it into *out.
 * Return 1 for a request, or 0 once the queue is closed and empty.
 * Called by worker threads. */
int queue_take(request_t *out);

/* Mark the end of arrivals. Let workers drain the queue and wake any
 * waiting workers so they can exit. Called after the final queue_add(). */
void queue_close(void);

#endif
