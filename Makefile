CC = cc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror -pthread
STUDENT_SOURCES = main.c queue.c pool.c stats.c
STUDENT_HEADERS = $(wildcard *.h)

all: wserver-sequential

wserver-sequential: baseline.c support.c support.h
	$(CC) $(CFLAGS) baseline.c support.c -o $@

wserver: $(STUDENT_SOURCES) support.c $(STUDENT_HEADERS)
	$(CC) $(CFLAGS) $(STUDENT_SOURCES) support.c -o $@

check: wserver
	python3 tools/check_server.py

itest: wserver
	python3 tests/test_server.py ./wserver

clean:
	rm -f wserver wserver-sequential

.PHONY: all check itest clean