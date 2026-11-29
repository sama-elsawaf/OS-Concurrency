#ifndef COURSE_STATS_H
#define COURSE_STATS_H

/* Initialize counts and duration totals before workers start. */
void stats_init(void);

/* Record one completed transfer attempt, including a failed attempt.
 * Times are durations in seconds; success is serve_request()'s result. */
void stats_record(double queue_seconds, double service_seconds, int success);

/* Print the required CSV header and row after pool_join().
 * Both means include all completed attempts; use zero when none completed. */
void stats_print(void);

#endif
