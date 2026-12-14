#define _POSIX_C_SOURCE 200809L
#include "platform/common/condition.h"
#include <errno.h>

int ssx3_host_condition_clock(pthread_condattr_t *attributes)
{
#ifdef _WIN32
    return pthread_condattr_setclock(attributes, CLOCK_REALTIME);
#else
    return pthread_condattr_setclock(attributes, CLOCK_MONOTONIC);
#endif
}

int ssx3_host_condition_init(pthread_cond_t *condition)
{
    pthread_condattr_t attributes;
    int error = pthread_condattr_init(&attributes);
    if (error) return error;
    error = ssx3_host_condition_clock(&attributes);
    if (!error) error = pthread_cond_init(condition, &attributes);
    pthread_condattr_destroy(&attributes);
    return error;
}

int ssx3_host_condition_wait_until(pthread_cond_t *condition, pthread_mutex_t *lock,
                                   const struct timespec *deadline)
{
#ifdef _WIN32
    if (deadline->tv_nsec < 0 || deadline->tv_nsec >= 1000000000L) return EINVAL;
    for (;;) {
        struct timespec now;
        int error = ssx3_host_monotonic(&now);
        if (error) return error;
        if (deadline->tv_sec < now.tv_sec ||
            (deadline->tv_sec == now.tv_sec && deadline->tv_nsec <= now.tv_nsec)) return ETIMEDOUT;
        time_t seconds = deadline->tv_sec - now.tv_sec;
        long nanos = deadline->tv_nsec - now.tv_nsec;
        if (nanos < 0) {
            --seconds;
            nanos += 1000000000L;
        }
        if (seconds > (INT32_MAX / 1000 - 1)) seconds = (INT32_MAX / 1000 - 1);
        long ms = (nanos + 999999L) / 1000000L;
        struct timespec relative = {seconds + ms / 1000, (ms % 1000) * 1000000L};
        error = pthread_cond_timedwait_relative_np(condition, lock, &relative);
        if (error != ETIMEDOUT) return error;
    }
#else
    return pthread_cond_timedwait(condition, lock, deadline);
#endif
}
