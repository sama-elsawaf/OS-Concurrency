/* Supplied HTTP/file support. No edits required for the project. */
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "support.h"

typedef struct {
    int client_fd;            /* The worker must eventually close this. */
    int file_fd;              /* Already opened by request preparation. */
    off_t size;               /* Bytes, used by SFF and Content-Length. */
    unsigned long arrival;    /* Assigned by the single accepting thread. */
} Request;

static void fatal(const char *what) { perror(what); exit(EXIT_FAILURE); }


static int send_all(int fd, const void *buffer, size_t length) {
    const char *p = buffer;
    while (length) {
        ssize_t n = send(fd, p, length, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        p += n;
        length -= (size_t)n;
    }
    return 0;
}

static void reply_error(int fd, int status, const char *message) {
    char body[128], header[256];
    int n = snprintf(body, sizeof body, "%d %s\n", status, message);
    int h = snprintf(header, sizeof header,
        "HTTP/1.0 %d %s\r\nContent-Length: %d\r\n"
        "Content-Type: text/plain\r\nConnection: close\r\n\r\n",
        status, message, n);
    if (send_all(fd, header, (size_t)h) == 0)
        (void)send_all(fd, body, (size_t)n);
}

/* Reading one byte at a time keeps this teaching helper small. The timeout
 * prevents an incomplete request from blocking acceptance indefinitely.
 * Efficient buffered parsing is outside the assessed work. */
static int read_line(int fd, char *line, size_t capacity) {
    size_t used = 0;
    while (used + 1 < capacity) {
        char c;
        ssize_t n = recv(fd, &c, 1, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        line[used++] = c;
        if (c == '\n') { line[used] = '\0'; return (int)used; }
    }
    return -1;
}

/* Walk from the document-root descriptor. Reject '..' and symlinks at every
 * component, rather than trusting a string-prefix check or the current dir. */
static int open_document(int root_fd, const char *uri) {
    char path[1024];
    if (uri[0] != '/' || strchr(uri, '%') || strchr(uri, '?') || strchr(uri, '#')) {
        errno = EACCES;
        return -1;
    }
    const char *relative = uri[1] ? uri + 1 : "index.html";
    if (strlen(relative) >= sizeof path) { errno = EACCES; return -1; }
    strcpy(path, relative);
    int directory = dup(root_fd);
    if (directory < 0) return -1;
    char *part = path;
    for (;;) {
        char *slash = strchr(part, '/');
        if (slash) *slash = '\0';
        if (!*part || !strcmp(part, ".") || !strcmp(part, "..")) {
            close(directory); errno = EACCES; return -1;
        }
        int flags = O_RDONLY | O_NOFOLLOW | O_NONBLOCK;
        if (slash) flags |= O_DIRECTORY;
        int next = openat(directory, part, flags);
        int saved = errno;
        close(directory);
        if (next < 0) { errno = saved; return -1; }
        if (!slash) return next;
        directory = next;
        part = slash + 1;
    }
}

/* Contract: success transfers BOTH descriptors to the returned Request.
 * On failure this function sends an error but the caller closes client_fd. */
static int prepare_request(int root_fd, int client_fd, unsigned long arrival,
                           Request *request) {
    char line[2048], method[16], uri[1024], version[32], extra[2];
    if (read_line(client_fd, line, sizeof line) < 0 ||
        sscanf(line, "%15s %1023s %31s %1s", method, uri, version, extra) != 3 ||
        (strcmp(version, "HTTP/1.0") && strcmp(version, "HTTP/1.1"))) {
        reply_error(client_fd, 400, "Bad Request"); return -1;
    }
    size_t total = 0;
    for (;;) {
        int n = read_line(client_fd, line, sizeof line);
        if (n < 0 || (total += (size_t)n) > 8192) {
            reply_error(client_fd, 400, "Bad Request"); return -1;
        }
        if (!strcmp(line, "\r\n") || !strcmp(line, "\n")) break;
    }
    if (strcmp(method, "GET")) {
        reply_error(client_fd, 405, "Method Not Allowed"); return -1;
    }
    int file_fd = open_document(root_fd, uri);
    if (file_fd < 0) {
        int missing = errno == ENOENT || errno == ENOTDIR;
        reply_error(client_fd, missing ? 404 : 403, missing ? "Not Found" : "Forbidden");
        return -1;
    }
    struct stat info;
    if (fstat(file_fd, &info) < 0 || !S_ISREG(info.st_mode)) {
        close(file_fd); reply_error(client_fd, 403, "Forbidden"); return -1;
    }
    *request = (Request){client_fd, file_fd, info.st_size, arrival};
    return 0;
}

/* Contract: send the saved file, then close both owned descriptors, including
 * on client disconnect. Workload files should not change during a test. */
static int send_prepared_request(Request request) {
    char header[256], buffer[16384];
    int h = snprintf(header, sizeof header,
        "HTTP/1.0 200 OK\r\nContent-Length: %lld\r\n"
        "Content-Type: application/octet-stream\r\nConnection: close\r\n\r\n",
        (long long)request.size);
    int success = 0;
    if (send_all(request.client_fd, header, (size_t)h) == 0) {
        off_t remaining = request.size;
        while (remaining > 0) {
            size_t want = remaining < (off_t)sizeof buffer ? (size_t)remaining : sizeof buffer;
            ssize_t n = read(request.file_fd, buffer, want);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0 || send_all(request.client_fd, buffer, (size_t)n) < 0) break;
            remaining -= n;
        }
        success = remaining == 0;
    }
    close(request.file_fd);
    close(request.client_fd);
    return success;
}

/* Private storage owns sockets and files; student records hold IDs/metadata. */
#define STORED_REQUESTS (MAX_WAITING + MAX_WORKERS + 1)
typedef struct { int state, id; Request value; } Stored;
static Stored stored[STORED_REQUESTS];
static pthread_mutex_t stored_mutex = PTHREAD_MUTEX_INITIALIZER;
static int root_fd, listener, next_id, trace;

void server_start(const char *directory, int port) {
    signal(SIGPIPE, SIG_IGN);
    trace = getenv("TRACE") != NULL;
    root_fd = open(directory, O_RDONLY | O_DIRECTORY);
    if (root_fd < 0) fatal("document root");
    listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) fatal("socket");
    int yes = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) < 0) fatal("setsockopt");
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_port = htons((unsigned short)port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(listener, (struct sockaddr *)&address, sizeof address) < 0) fatal("bind");
    if (listen(listener, 128) < 0) fatal("listen");
}

int accept_request(void) {
    for (;;) {
        int client = accept(listener, NULL, NULL);
        if (client < 0) { if (errno == EINTR) continue; fatal("accept"); }
        struct timeval timeout = {5, 0};
        (void)setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
        (void)setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
        if (next_id == INT_MAX) { fprintf(stderr, "Request ID limit reached\n"); exit(1); }
        Request request;
        int id = ++next_id;
        if (prepare_request(root_fd, client, (unsigned long)id, &request) != 0) {
            close(client); continue;
        }
        pthread_mutex_lock(&stored_mutex);
        for (int i = 0; i < STORED_REQUESTS; ++i) if (!stored[i].state) {
            stored[i] = (Stored){1, id, request};
            pthread_mutex_unlock(&stored_mutex);
            return id;
        }
        pthread_mutex_unlock(&stored_mutex);
        fprintf(stderr, "No free request slot: check the queue limits\n");
        close(request.client_fd); close(request.file_fd); exit(1);
    }
}

long long request_size(int request_id) {
    pthread_mutex_lock(&stored_mutex);
    for (int i = 0; i < STORED_REQUESTS; ++i)
        if (stored[i].id == request_id && stored[i].state == 1) {
            long long bytes = (long long)stored[i].value.size;
            pthread_mutex_unlock(&stored_mutex); return bytes;
        }
    pthread_mutex_unlock(&stored_mutex);
    fprintf(stderr, "Invalid request ID in queue: %d\n", request_id); exit(1);
}

int serve_request(int request_id) {
    pthread_mutex_lock(&stored_mutex);
    for (int i = 0; i < STORED_REQUESTS; ++i)
        if (stored[i].id == request_id && stored[i].state == 1) {
            Request value = stored[i].value;
            stored[i].state = 2;
            pthread_mutex_unlock(&stored_mutex);
            int success = send_prepared_request(value);
            pthread_mutex_lock(&stored_mutex);
            stored[i].state = 0;
            pthread_mutex_unlock(&stored_mutex);
            return success;
        }
    pthread_mutex_unlock(&stored_mutex);
    fprintf(stderr, "Request ID served twice or invalid: %d\n", request_id); exit(1);
}

void record_selection(int request_id, int waiting_after) {
    if (trace)
        fprintf(stderr, "TAKE id=%d bytes=%lld waiting=%d\n",
                request_id, request_size(request_id), waiting_after);
}

void server_stop(void) {
    close(listener);
    close(root_fd);
}

double now_seconds(void) {
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time) != 0) fatal("clock_gettime");
    return (double)time.tv_sec + (double)time.tv_nsec / 1000000000.0;
}
