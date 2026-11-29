// Semaphore compatibility for macOS, using private named semaphores.
#ifndef COURSE_COMPAT_SEM_H
#define COURSE_COMPAT_SEM_H
#include <semaphore.h>
#ifdef __APPLE__
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
typedef struct { sem_t *address, *handle; } CourseSemaphore;
static CourseSemaphore course_semaphores[16];
static unsigned int course_sequence;
static sem_t *course_lookup(sem_t *address) {
    for (int i = 0; i < 16; ++i)
        if (course_semaphores[i].address == address) return course_semaphores[i].handle;
    errno = EINVAL; return SEM_FAILED;
}
static inline int course_sem_init(sem_t *address, int shared, unsigned int value) {
    if (shared) { errno = ENOTSUP; return -1; }
    for (int i = 0; i < 16; ++i) if (!course_semaphores[i].address) {
        char name[32];
        snprintf(name, sizeof name, "/cosc%ld_%u", (long)getpid(), ++course_sequence);
        sem_t *handle = sem_open(name, O_CREAT | O_EXCL, 0600, value);
        if (handle == SEM_FAILED) return -1;
        sem_unlink(name);
        course_semaphores[i] = (CourseSemaphore){address, handle};
        return 0;
    }
    errno = ENOSPC; return -1;
}
static inline int course_sem_wait(sem_t *address) {
    sem_t *handle = course_lookup(address);
    return handle == SEM_FAILED ? -1 : sem_wait(handle);
}
static inline int course_sem_post(sem_t *address) {
    sem_t *handle = course_lookup(address);
    return handle == SEM_FAILED ? -1 : sem_post(handle);
}
#define sem_init course_sem_init
#define sem_wait course_sem_wait
#define sem_post course_sem_post
#endif
#endif
