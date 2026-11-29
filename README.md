# Concurrent web server final project

The starter contains a working sequential web server and the beginnings of your
concurrent version. The networking and file handling are supplied, so your work
centres on the request queue, worker threads, synchronization, and statistics.

## Try the sequential server

Use a Unix machine, such as Linux or macOS, with a C compiler, make, curl, and
Python 3. From the starter folder, run:

```sh
make
bash make_fixtures.sh
./wserver-sequential -d ./www -p 8003
```

This creates the test files and starts the server. In another terminal on the
same machine, request the small file:

```sh
curl -i http://localhost:8003/small.txt
```

You should receive `200 OK` and the file contents. A request for a missing file
should return `404`. Stop the server with Ctrl+C when you are finished.

## Where to work

The student files divide the program into the following parts:

| File | Role |
| --- | --- |
| `main.c` | Reads settings and connects the server, queue, and workers. |
| `request.h` | Defines the record for a waiting request. |
| `queue.c`, `queue.h` | Hold waiting requests and coordinate access to them. |
| `pool.c`, `pool.h` | Create workers, serve requests, and join workers. |
| `stats.c`, `stats.h` | Collect counts and timings and print the final CSV. |
| `benchmark.sh` | Repeats a performance test and keeps its results together. |

The function bodies are unfinished. Each contains an `abort()` call to replace
as you implement it. The `(void)` lines suppress warnings about parameters that
are not used yet and can be removed once those parameters are in use.

The headers provide a suggested structure, which you may adapt for your own
implementation. Keep `baseline.c`, `support.c`, `support.h`, `compat_sem.h`, and
the supplied tools unchanged. The argument parsing in `baseline.c` can be reused
in your server.

## How the modules fit together

### Requests and the queue

The accepting thread obtains a request ID and file size from the support code
and stores them in a `request_t` record. Its fields are:

| Field | Meaning |
| --- | --- |
| `int request_id` | ID returned by `accept_request()`. |
| `long long file_size` | Size in bytes returned by `request_size()`. |
| `double queued_at` | Time of entry into the queue, set by `queue_add()`. |

The queue interface is declared in `queue.h`:

```c
void queue_init(int capacity, int use_sff);
void queue_add(request_t request);
int queue_take(request_t *out);
void queue_close(void);
```

`queue_init()` prepares an empty queue of the chosen capacity before the workers
start. Pass `0` for FIFO or `1` for SFF as `use_sff`. The accepting thread calls
`queue_add()` to store a copy of each request. If the queue is full, this call
waits for space and sets `queued_at` when the request is admitted.

Workers call `queue_take()` when they are ready for another request. It waits
for work, removes the next record, and copies it into `*out`, returning `1`.
Under FIFO, it selects the oldest waiting request.
Under SFF, it selects the smallest file, keeping arrival order for equal sizes.
For A (100 bytes), B (10), C (50), and D (10) already waiting in that order, FIFO
selects A, B, C, D, while SFF selects B, D, C, A.

After its final addition, the accepting thread calls `queue_close()`. The workers
continue until the queue is empty, at which point `queue_take()` returns `0`.
Workers already waiting on an empty queue must also be able to wake and exit.

### Workers and statistics

The worker and statistics functions are declared in `pool.h` and `stats.h`:

```c
void pool_start(int worker_count);
void pool_join(void);

void stats_init(void);
void stats_record(double queue_seconds, double service_seconds, int success);
void stats_print(void);
```

`pool_start()` creates the workers once. The thread entry function in `pool.c`
can use the signature
`static void *worker_main(void *argument)`. Each worker takes a request, serves
it, records its timings and result, and returns for more work until
`queue_take()` returns `0`.

Queue time runs from admission to the start of service, excluding any earlier
wait for a free slot. Service time covers the `serve_request()` call. Workers
pass both durations and the result of that call to `stats_record()`.

In `main.c`, initialise the queue, statistics, and server before starting the
workers. At the request limit, close the queue and call `pool_join()`. Once every
worker has finished, `stats_print()` should print this header and one CSV row
before the server closes:

```text
completed,failed,mean_queue_seconds,mean_service_seconds
```

The completed count includes failed transfers, and both means use that count.
Print the means to at least six decimal places, using zero if no attempts
completed. Errors and traces go to stderr so they do not mix with the CSV.

### Supplied support code

The following functions are implemented in `support.c` and declared in
`support.h`:

| Function | Purpose |
| --- | --- |
| `server_start()` | Opens the server with a directory and port. |
| `accept_request()` | Returns an ID for a valid file request. |
| `request_size()` | Returns the file size for that ID. |
| `serve_request()` | Sends the file and closes its resources; returns `1` on success or `0` on failure. |
| `record_selection()` | Logs the selected ID and remaining queue count when `TRACE=1`. |
| `now_seconds()` | Reads a monotonic clock for measuring durations. |
| `server_stop()` | Closes the server after the workers finish. |

The support code answers invalid requests and requests for missing files without
returning them to your accepting thread, so they do not count towards `-n`.
Each valid ID must be queued and served exactly once. It cannot be used after
`serve_request()` has released its resources.

## Build and check your server

Plain `make` builds the sequential version. To build your own server and run the
supplied checks, use:

```sh
make wserver
make check
```

The starter compiles, but it will not serve requests until you have completed
the student functions. The checks use Python 3 and exercise argument validation,
file contents, counts, overlapping transfers, capacity one, and shutdown.

Your executable should accept these options so the tools can run it:

| Option | Default | Allowed values |
| --- | --- | --- |
| `-d` | `www` | Directory containing the files |
| `-p` | `8003` | 1..65535 |
| `-t` | `2` | 1..8 workers |
| `-b` | `8` | 1..16 waiting requests |
| `-s` | `FIFO` | `FIFO` or `SFF` |
| `-n` | `0` | 0 for continuous use; otherwise 1..1000000 valid requests |

Unknown flags, missing values, extra arguments, invalid policies, and invalid
numbers should produce an error before the server starts. For a finite run,
the server must finish all accepted requests and exit on its own. With `-n 0`,
Ctrl+C ends a manual test.

Get FIFO working before adding SFF, and add tests of your own for selection
order, equal-size ties, full and empty queues, and shutdown with idle workers.
For ordering tests, enable `TRACE=1` and log selections in the order they occur.
Follow selection order rather than response order, since concurrent transfers
can finish in a different order. Turn tracing off for performance measurements.

## Run the performance comparisons

Write `benchmark.sh` to repeat a configuration three times and save the results
under the directory given in its third argument:

```sh
bash benchmark.sh WORKERS POLICY NEW_RESULTS_DIRECTORY
```

It should require all three arguments and accept only the five configurations
shown below. Create a new results directory accessible only to its owner,
reporting an error if the directory already exists. For each repetition, call:

```sh
bash tools/run_case.sh WORKERS POLICY NEW_RUN_DIRECTORY
```

The helper creates the run directory, so pass `run-1`, `run-2`, and `run-3`
beneath your results directory. If any call fails, report the failure and stop.
After all three succeed, display the results directory's permissions.

The helper starts the server and manages client processes, timing, and cleanup.
Each run sends 80 requests in batches of up to eight clients, alternating the
small text file and the 2 MiB binary file. It uses port 8003, capacity 8, and
`-n 80`. Its missing-file readiness probe does not consume the request limit.

Build both servers and stop any manual server before running these comparisons.
Use the same machine and test files for all five configurations:

```sh
bash benchmark.sh seq FIFO results/sequential
bash benchmark.sh 2 FIFO results/fifo2
bash benchmark.sh 4 FIFO results/fifo4
bash benchmark.sh 2 SFF results/sff2
bash benchmark.sh 4 SFF results/sff4
```

Each command produces three runs, saving `requests.csv`, `summary.csv`,
`server.log`, `process.txt`, and `server_stats.csv` in each run directory. The
sequential server has no internal statistics, so its `server_stats.csv` is empty.
Check the failure counts even when the helper finishes successfully, then use
the three-run averages for the report and plot.

## Report and submission

Upload the report and one project ZIP to the relevant Canvas assignments. The
ZIP should contain your sources, headers, Makefile, Bash script, supplied README
and tools, and small test outputs. Leave out executables and generated large
files. Organise the 4-5 page report into Design and implementation, Scheduling
policies, Testing and experimental setup, Results and discussion, Future
improvements, Conclusion, Team contributions, and References. The handout
explains what each section should cover; references and appendices are outside
the page limit.

Each group will present its project and demonstrate the server, then answer
questions about the implementation and results.

Adapted from the [OSTEP concurrency web server assignment](https://github.com/remzi-arpacidusseau/ostep-projects/tree/master/concurrency-webserver).
