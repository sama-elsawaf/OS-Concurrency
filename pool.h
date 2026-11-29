#ifndef COURSE_POOL_H
#define COURSE_POOL_H

/* Create worker_count reusable threads (1..MAX_WORKERS).
 * Call after initializing the queue, statistics, and server. */
void pool_start(int worker_count);

/* Join every worker. Call after queue_close(). */
void pool_join(void);

#endif
