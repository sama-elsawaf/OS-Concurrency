/* Supplied HTTP, file, and clock functions. Keep unchanged. */
#ifndef COURSE_SUPPORT_H
#define COURSE_SUPPORT_H
#define MAX_WAITING 16
#define MAX_WORKERS 8
#define MAX_REQUESTS 1000000

void server_start(const char *directory, int port);
void server_stop(void); /* Call after workers have finished. */
/* Returns an ID for a prepared regular-file GET. Other requests are answered
 * internally and do not count towards the -n request limit. */
int accept_request(void);
long long request_size(int request_id);
/* Sends/closes/retires ID exactly once; 1 = complete send, 0 = send failure. */
int serve_request(int request_id);
/* Log the selected ID and remaining queue count. TRACE=1 enables output. */
void record_selection(int request_id, int waiting_after);
/* Monotonic seconds: use differences for durations, not calendar timestamps. */
double now_seconds(void);
#endif
