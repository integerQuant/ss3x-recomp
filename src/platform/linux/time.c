#define _POSIX_C_SOURCE 200809L
#include "platform/common/time.h"
#include <errno.h>
#include <poll.h>
#include <sys/timerfd.h>
#include <unistd.h>

static struct timespec absolute_time(uint64_t deadline)
{
    return (struct timespec){(time_t)(deadline / 1000000000), (long)(deadline % 1000000000)};
}

int ssx3_host_monotonic(struct timespec *out)
{
    return clock_gettime(CLOCK_MONOTONIC, out) ? errno : 0;
}

int ssx3_host_resolution(struct timespec *out)
{
    return clock_getres(CLOCK_MONOTONIC, out) ? errno : 0;
}

int ssx3_host_sleep_until(ssx3_host_timer *timer, uint64_t deadline)
{
    (void)timer;
    struct timespec target = absolute_time(deadline);
    return clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &target, NULL);
}

int ssx3_host_timer_open(ssx3_host_timer *timer)
{
    timer->fd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
    if (timer->fd < 0) return errno;
    timer->open = 1;
    return 0;
}

int ssx3_host_timer_arm(ssx3_host_timer *timer, uint64_t deadline)
{
    struct itimerspec target = {.it_value = absolute_time(deadline)};
    return timerfd_settime(timer->fd, TFD_TIMER_ABSTIME, &target, NULL) ? errno : 0;
}

int ssx3_host_timer_read(ssx3_host_timer *timer, uint64_t deadline, int blocking, uint64_t *count)
{
    (void)deadline;
    if (blocking) {
        struct pollfd wait = {timer->fd, POLLIN, 0};
        int n = poll(&wait, 1, -1);
        if (n < 0) return errno;
        if (n != 1 || !(wait.revents & POLLIN) || (wait.revents & (POLLERR | POLLHUP | POLLNVAL))) return EIO;
    }
    ssize_t bytes = read(timer->fd, count, sizeof *count);
    if (bytes < 0) return errno;
    return bytes == sizeof *count && *count == 1 ? 0 : EIO;
}

int ssx3_host_timer_cancel(ssx3_host_timer *timer)
{
    struct itimerspec stop = {0};
    return timerfd_settime(timer->fd, 0, &stop, NULL) ? errno : 0;
}

int ssx3_host_timer_close(ssx3_host_timer *timer)
{
    if (!timer->open) return 0;
    timer->open = 0;
    return close(timer->fd) ? errno : 0;
}
