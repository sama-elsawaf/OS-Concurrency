#!/bin/bash
# Repeat the supplied performance test for one configuration.
# Interface: bash benchmark.sh WORKERS POLICY NEW_RESULTS_DIRECTORY
# Allowed cases: seq FIFO, 2 FIFO, 4 FIFO, 2 SFF, 4 SFF.

# TODO: check there are three arguments and save their values.
# TODO: reject settings outside the five allowed cases.
# TODO: reject an existing results directory; create a new private directory.
# TODO: run the supplied helper three times, using new subfolders:
# bash tools/run_case.sh WORKERS POLICY RESULTS_SUBDIRECTORY
# Use names run-1, run-2, run-3 inside your results directory.
# TODO: report a failed helper call and stop.
# TODO: display the results directory permissions with a suitable Unix command.

# The helper handles concurrent clients, server startup/cleanup, and measurements.
printf 'Complete the TODOs in benchmark.sh before running tests.\n' >&2
exit 1
