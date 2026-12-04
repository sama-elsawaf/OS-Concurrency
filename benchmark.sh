#!/bin/bash
# Repeat the supplied performance test for one configuration.
# Interface: bash benchmark.sh WORKERS POLICY NEW_RESULTS_DIRECTORY
# Allowed cases: seq FIFO, 2 FIFO, 4 FIFO, 2 SFF, 4 SFF.

# make sure we got exactly three arguments
if [ "$#" -ne 3 ]; then
    echo "Use: bash benchmark.sh WORKERS POLICY NEW_RESULTS_DIRECTORY" >&2
    exit 1
fi

workers=$1
policy=$2
results=$3

# only the five allowed cases can run
case "$workers $policy" in
    "seq FIFO" | "2 FIFO" | "4 FIFO" | "2 SFF" | "4 SFF") ;;
    *)
        echo "Allowed cases: seq FIFO, 2 FIFO, 4 FIFO, 2 SFF, 4 SFF" >&2
        exit 1
        ;;
esac

# don't reuse a directory that is already there
if [ -e "$results" ]; then
    echo "Error: $results already exists" >&2
    exit 1
fi

# new directory that only the owner can open
mkdir -p "$results"
chmod 700 "$results"

# run the helper three times, one new subfolder each time
for i in 1 2 3; do
    echo "Starting run $i of 3..."
    if ! bash tools/run_case.sh "$workers" "$policy" "$results/run-$i"; then
        echo "Run $i failed, stopping" >&2
        exit 1
    fi
done

# show the permissions of the results directory
ls -ld "$results"