#!/bin/bash

# Compile and run the seven queue tests.
# Run using: bash run_queue_tests.sh

if cc -std=c11 -Wall -Wextra -Werror -pthread test_queue.c queue.c support.c -o test_queue
then
    echo "Compilation successful"
else
    echo "Compilation failed"
    exit 1
fi

# Start a fresh output file
echo "Queue tests - $(date)" > queue_tests.txt

# Test counters
passed=0
failed=0

# Run each test
for name in fifo_order sff_order full_blocks empty_blocks close_idle_workers close_drains capacity_one_stress
do
    if ./test_queue "$name" >> queue_tests.txt 2>&1
    then
        ((passed++))
    else
        ((failed++))
        echo "FAIL $name (failed, timed out or crashed)" >> queue_tests.txt
    fi
done

# Display the summary
echo "$passed passed, $failed failed" >> queue_tests.txt

# Display all test results
cat queue_tests.txt

# Return the final exit status
if [ "$failed" -gt 0 ]
then
    exit 1
else
    exit 0
fi
