#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "platform/common/time.h"
#include <errno.h>

#define NS UINT64_C(1000000000)

static int timer_error(void)
{
    switch (GetLastError()) {
    case ERROR_INVALID_HANDLE: return EBADF;
    case ERROR_NOT_ENOUGH_MEMORY:
    case ERROR_OUTOFMEMORY: return ENOMEM;
    case ERROR_ACCESS_DENIED: return EACCES;
    case ERROR_INVALID_PARAMETER: return EINVAL;
    case ERROR_NOT_SUPPORTED: return ENOTSUP;
    case ERROR_OPERATION_ABORTED: return ECANCELED;
    default: return EIO;
    }
}

static int performance_time(uint64_t *ns, int resolution)
{
    LARGE_INTEGER frequency, counter;
    if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) return EIO;
    uint64_t hz = (uint64_t)frequency.QuadPart;
    if (resolution) {
        *ns = (NS + hz - 1) / hz;
        return 0;
    }
    if (!QueryPerformanceCounter(&counter)) return EIO;
    if (counter.QuadPart < 0) return ERANGE;
    __uint128_t value = (__uint128_t)counter.QuadPart * NS / hz;
    if (value > UINT64_MAX) return ERANGE;
    *ns = (uint64_t)value;
    return 0;
}

static int sample(struct timespec *out, int resolution)
{
    uint64_t ns;
    int error = performance_time(&ns, resolution);
    if (error) return error;
    out->tv_sec = (time_t)(ns / NS);
    out->tv_nsec = (long)(ns % NS);
    return 0;
}

int ssx3_host_monotonic(struct timespec *out)
{
    return sample(out, 0);
}

int ssx3_host_resolution(struct timespec *out)
{
    return sample(out, 1);
}

int ssx3_host_timer_open(ssx3_host_timer *timer)
{
    DWORD access = TIMER_MODIFY_STATE | SYNCHRONIZE;
    HANDLE handle = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, access);
    if (!handle && GetLastError() == ERROR_INVALID_PARAMETER)
        handle = CreateWaitableTimerExW(NULL, NULL, 0, access);
    if (!handle) return timer_error();
    timer->handle = handle;
    timer->open = 1;
    return 0;
}

static int arm_delay(ssx3_host_timer *timer, uint64_t delta)
{
    LARGE_INTEGER due;
    due.QuadPart = delta ? -(LONGLONG)(1 + (delta - 1) / 100) : 0;
    return SetWaitableTimer(timer->handle, &due, 0, NULL, NULL, FALSE) ? 0 : timer_error();
}

int ssx3_host_timer_arm(ssx3_host_timer *timer, uint64_t deadline)
{
    uint64_t now;
    int error = performance_time(&now, 0);
    if (error) return error;
    return arm_delay(timer, deadline > now ? deadline - now : 0);
}

int ssx3_host_timer_read(ssx3_host_timer *timer, uint64_t deadline, int blocking, uint64_t *count)
{
    for (;;) {
        DWORD state = WaitForSingleObject(timer->handle, blocking ? INFINITE : 0);
        if (state == WAIT_TIMEOUT) return EAGAIN;
        if (state != WAIT_OBJECT_0) return state == WAIT_FAILED ? timer_error() : EIO;
        uint64_t now;
        int error = performance_time(&now, 0);
        if (error) {
            *count = 1;
            return error;
        }
        if (now >= deadline) {
            *count = 1;
            return 0;
        }
        error = ssx3_host_timer_arm(timer, deadline);
        if (error) {
            *count = 1;
            return error;
        }
        if (!blocking) return EAGAIN;
    }
}

int ssx3_host_timer_cancel(ssx3_host_timer *timer)
{
    return CancelWaitableTimer(timer->handle) ? 0 : timer_error();
}

int ssx3_host_sleep_until(ssx3_host_timer *timer, uint64_t deadline)
{
    int error = timer->open ? 0 : ssx3_host_timer_open(timer);
    if (error) return error;
    /* A synchronous sleep has no alarm receipt to deliver. Arming an
     * expired waitable timer still makes the scheduler wake this thread. */
    uint64_t now;
    error = performance_time(&now, 0);
    if (error) return error;
    if (now >= deadline) return 0;
    error = arm_delay(timer, deadline - now);
    if (error) return error;
    uint64_t count = 0;
    error = ssx3_host_timer_read(timer, deadline, 1, &count);
    if (error) {
        int cancelled = ssx3_host_timer_cancel(timer);
        if (cancelled) return cancelled;
    }
    return error;
}

int ssx3_host_timer_close(ssx3_host_timer *timer)
{
    if (!timer->open) return 0;
    if (!CloseHandle(timer->handle)) return timer_error();
    timer->handle = NULL;
    timer->open = 0;
    return 0;
}
