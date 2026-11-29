#ifndef COURSE_REQUEST_H
#define COURSE_REQUEST_H

typedef struct request {
    int request_id;       /* ID returned by accept_request(). */
    long long file_size;  /* Bytes returned by request_size(). */
    double queued_at;     /* Set by queue_add() when space becomes available. */
} request_t;

#endif
