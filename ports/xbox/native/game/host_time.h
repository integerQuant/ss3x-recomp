#ifndef SSX3_HOST_TIME_H
#define SSX3_HOST_TIME_H
#include <stdint.h>
#include <time.h>

typedef struct {
#ifdef _WIN32
    void *handle;
#else
    int fd;
#endif
    int open;
} ssx3_host_timer;

int ssx3_host_monotonic(struct timespec *);
int ssx3_host_resolution(struct timespec *);
int ssx3_host_sleep_until(ssx3_host_timer *, uint64_t);
int ssx3_host_timer_open(ssx3_host_timer *);
int ssx3_host_timer_arm(ssx3_host_timer *, uint64_t);
int ssx3_host_timer_read(ssx3_host_timer *, uint64_t, int, uint64_t *);
int ssx3_host_timer_cancel(ssx3_host_timer *);
int ssx3_host_timer_close(ssx3_host_timer *);

#endif
