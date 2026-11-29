#!/bin/bash
set -eu
export LC_ALL=C
umask 077
fail() { printf '%s\n' "$*" >&2; exit 1; }
[ "$#" -eq 3 ] || fail "Use: $0 WORKERS POLICY NEW_RESULTS_DIRECTORY"
workers=$1
policy=$2
output=$3
case "$workers" in seq|2|4) ;; *) fail "Use workers seq, 2, or 4" ;; esac
case "$policy" in FIFO|SFF) ;; *) fail "Use FIFO or SFF" ;; esac
[ "$workers" != seq ] || [ "$policy" = FIFO ] || fail "Use FIFO for the sequential case"
server=${SERVER:-./wserver}
baseline=${BASELINE:-./wserver-sequential}
root=${WEBROOT:-./www}
tools=${TOOLS_DIR:-./tools}
port=${PORT:-8003}
requests=${REQUESTS:-80}
clients=${CLIENTS:-8}
for value in "$port" "$requests" "$clients"; do
    case "$value" in ''|*[!0-9]*) fail "Invalid numeric setting" ;; esac
    [ "$value" -gt 0 ] || fail "Counts must be positive"
done
[ ! -e "$output" ] || fail "Use a new output directory"
mkdir -p "$output"
temporary=$(mktemp -d "${TMPDIR:-/tmp}/cosc372-case.XXXXXX")
server_pid=
client_pids=
cleanup() {
    if [ -n "$server_pid" ]; then
        kill "$server_pid" 2>/dev/null || :
        wait "$server_pid" 2>/dev/null || :
    fi
    for pid in $client_pids; do wait "$pid" 2>/dev/null || :; done
    rm -rf "$temporary"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

if [ "$workers" = seq ]; then
    "$baseline" -d "$root" -p "$port" -n "$requests" > "$output/server_stats.csv" 2> "$output/server.log" &
else
    "$server" -d "$root" -p "$port" -t "$workers" -b 8 -s "$policy" -n "$requests" > "$output/server_stats.csv" 2> "$output/server.log" &
fi
server_pid=$!
ready=0
for attempt in {1..40}; do
    kill -0 "$server_pid" 2>/dev/null || fail "Server stopped; read server.log"
    # A 404 probe is answered internally and does not consume the -n limit.
    probe=$(curl --noproxy '*' -sS --connect-timeout 1 --max-time 1 \
        -o /dev/null -w '%{http_code}' "http://127.0.0.1:$port/__course_ready_probe__" 2>/dev/null) || probe=000
    if [ "$probe" = 404 ]; then
        sleep 0.05
        kill -0 "$server_pid" 2>/dev/null || fail "Server startup failed"
        ready=1; break
    fi
    sleep 0.1
done
[ "$ready" -eq 1 ] || fail "Server did not respond"
ps -p "$server_pid" -o pid=,comm= > "$output/process.txt"

one_request() {
    trap - EXIT INT TERM
    id=$1
    if [ $((id % 2)) -eq 1 ]; then file=small.txt; else file=large.bin; fi
    if curl --noproxy '*' -sS --connect-timeout 3 --max-time 20 \
        -o /dev/null -w '%{http_code},%{time_total}' \
        "http://127.0.0.1:$port/$file" > "$temporary/$id.time" 2> "$temporary/$id.error"; then
        status=0
    else status=$?; fi
    metric=$(cat "$temporary/$id.time")
    printf '%s,%s,%s\n' "$id" "$metric" "$status" > "$temporary/$id.csv"
}

started=$(python3 "$tools/clock.py")
id=1
while [ "$id" -le "$requests" ]; do
    client_pids=
    batch_count=0
    while [ "$batch_count" -lt "$clients" ] && [ "$id" -le "$requests" ]; do
        one_request "$id" &
        client_pids="$client_pids $!"
        id=$((id + 1)); batch_count=$((batch_count + 1))
    done
    for pid in $client_pids; do wait "$pid"; done
    client_pids=
done
finished=$(python3 "$tools/clock.py")
for attempt in {1..120}; do
    if ! kill -0 "$server_pid" 2>/dev/null; then break; fi
    sleep 0.1
done
if kill -0 "$server_pid" 2>/dev/null; then fail "Server did not finish after its request limit"; fi
if wait "$server_pid"; then server_pid=; else server_pid=; fail "Server exited unsuccessfully"; fi
if [ "$workers" != seq ]; then
    [ "$(head -n 1 "$output/server_stats.csv")" = "completed,failed,mean_queue_seconds,mean_service_seconds" ] || fail "Missing server statistics CSV header"
fi
printf 'id,http_status,seconds,curl_exit\n' > "$output/requests.csv"
id=1
while [ "$id" -le "$requests" ]; do
    cat "$temporary/$id.csv" >> "$output/requests.csv"
    id=$((id + 1))
done
awk -F, -v started="$started" -v finished="$finished" \
    -f "$tools/summarize.awk" "$output/requests.csv" > "$output/summary.csv"
cat "$output/summary.csv"
