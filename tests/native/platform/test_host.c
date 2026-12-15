#define _POSIX_C_SOURCE 200809L
#include "platform/common/counter.h"
#include "platform/common/frame_clock.h"
#include "platform/common/frame_profile.h"
#include "platform/common/graphics_jobs.h"
#include "platform/common/thread.h"
#include "services/process/grid_capacity.h"
#include "services/numeric/renderer_numeric.h"
#include "audio/effects/sound_effect_convert_internal.h"
#include <errno.h>
#include <fenv.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
#include "../fixtures/fixed-clock-fixture.inc"

#define HOST_CHECK(x) do { if (!(x)) { fprintf(stderr, "NATIVE_HOST_FAILURE line=%d %s\n", __LINE__, #x); exit(1); } } while (0)

static uint32_t bits(float value)
{
    uint32_t result;
    memcpy(&result, &value, sizeof result);
    return result;
}

static void check_numeric(void)
{
    unsigned short reduced = 0x0e7f, control;
    __asm__ volatile("fldcw %0" : : "m"(reduced));
    _mm_setcsr(0x7fc1);
    HOST_CHECK(ssx3_native_numeric_thread_init());
    __asm__ volatile("fnstcw %0" : "=m"(control));
    HOST_CHECK(control == 0x037f && _mm_getcsr() == 0x9f80 && !fetestexcept(FE_ALL_EXCEPT));
#if defined(_WIN32) && defined(__MINGW32__)
    /* First raise, both flags set, and each independently cleared. */
    for (unsigned i = 0; i < 4; ++i) {
        if (i == 2) _mm_setcsr(_mm_getcsr() & ~0x20u);
        if (i == 3) __asm__ volatile("fnclex" : : : "memory");
        HOST_CHECK(ssx3_native_original_add_f32(1.0f, 0x1p-24f) == 1.0f);
        unsigned short status;
        __asm__ volatile("fnstsw %0; fnstcw %1" : "=am"(status), "=m"(control) : : "memory");
        HOST_CHECK(status == 0x20 && control == 0x037f && _mm_getcsr() == 0x9fa0);
    }
    HOST_CHECK(ssx3_native_numeric_thread_init());
#endif
    HOST_CHECK(ssx3_native_original_floor_f32(-1.25f) == -2.0f);
    HOST_CHECK(ssx3_native_original_add_compare(1.0f, 0x1p-24f, 1.0f) == SSX3_NUM_EQUAL);
    HOST_CHECK(bits(ssx3_native_pc24_store_extended(0x1p-149)) == 1);
    HOST_CHECK(bits(ssx3_native_pc24_store_extended(0x1p-150)) == 0);
    HOST_CHECK((fetestexcept(FE_UNDERFLOW | FE_INEXACT) & (FE_UNDERFLOW | FE_INEXACT)) ==
             (FE_UNDERFLOW | FE_INEXACT));
    int error = 0;
    float value, alpha, gain;
    HOST_CHECK(ssx3_native_original_game_exp(1.0f, &value, &error) && !error && bits(value) == 0x402df854);
    HOST_CHECK(ssx3_native_original_game_exp_f64(-1.0, &value, &error) && !error && bits(value) == 0x3ebc5ab2);
    HOST_CHECK(!ssx3_sound_effect_filter(-600, -1200, 4000, 48000, &alpha, &gain));
    HOST_CHECK(alpha > 0.0f && alpha < 1.0f && gain > 0.0f && gain < 1.0f);
    uint32_t signal = 0x7f812345;
    memcpy(&value, &signal, sizeof value);
    HOST_CHECK(ssx3_native_original_game_exp(value, &value, &error) && bits(value) == 0x7fc12345);
    HOST_CHECK(ssx3_native_game_math_errno() == 33 && fetestexcept(FE_INVALID));
    HOST_CHECK((_mm_getcsr() & ~0x3fu) == 0x9f80);
    fprintf(stderr, "NATIVE_NUMERIC_PASS filter=%08x,%08x\n", bits(alpha), bits(gain));
}

static void *worker(void *context)
{
    HOST_CHECK(!ssx3_host_is_main_thread() && !ssx3_host_register_main_thread());
    check_numeric();
    ssx3_host_clock_alarm **alarm = context;
    HOST_CHECK(!ssx3_host_clock_alarm_bind_runtime(*alarm).code);
    for (int i = 0; i < 3; ++i) HOST_CHECK(!ssx3_host_clock_alarm_wait_next(*alarm).code);
    HOST_CHECK(!ssx3_host_clock_alarm_cancel_runtime(*alarm).code);
    HOST_CHECK(!ssx3_host_clock_alarm_destroy_runtime(alarm).code && !*alarm);
    return NULL;
}

#ifdef _WIN32
static void *write_profile_rows(void *arg)
{
    HOST_CHECK(ssx3_native_numeric_thread_init());
    unsigned id=*(unsigned *)arg;
    for(unsigned i=0;i<4096;i++){
        errno=ERANGE;
        ssx3_frame_profile_log("NATIVE_HOST_TRACE producer=%u row=%u value=%08x\n",id,i,i*31u+id);
        HOST_CHECK(errno==ERANGE);
    }
    return NULL;
}

static void check_profile_rows(void)
{
    if(!ssx3_frame_profile_enabled())return;
    unsigned ids[2]={0,1};
    pthread_t threads[2];
    HOST_CHECK(!ssx3_windows_frame_trace_append("x",1));
    HOST_CHECK(ssx3_windows_frame_trace_start(stderr));
    HOST_CHECK(!ssx3_windows_frame_trace_start(stderr));
    for(unsigned i=0;i<2;i++)HOST_CHECK(!pthread_create(&threads[i],NULL,write_profile_rows,&ids[i]));
    for(unsigned i=0;i<2;i++)HOST_CHECK(!pthread_join(threads[i],NULL));
    HOST_CHECK(ssx3_windows_frame_trace_stop());
    HOST_CHECK(!ssx3_windows_frame_trace_append("x",1));
    HOST_CHECK(ssx3_windows_frame_trace_start(stderr));
    ssx3_frame_profile_log("NATIVE_HOST_TRACE_END\n");
    HOST_CHECK(ssx3_windows_frame_trace_stop());
}
#endif

static void check_frame_clock(void)
{
    ssx3_host_frame_clock *clock = NULL;
    ssx3_frame_clock_prepared rate = {1, SSX3_FRAME_CLOCK_MONOTONIC_ABSOLUTE_V1, SSX3_FRAME_CLOCK_RATE, 60000, 1001};
    HOST_CHECK(!ssx3_host_frame_clock_create(&clock, &rate).code);
    ssx3_frame_clock_frame frame = {0};
    for (int i = 0; i < 2; ++i) {
        HOST_CHECK(!ssx3_host_frame_clock_wait(clock, &frame).code);
        HOST_CHECK(frame.wait_called && frame.wake_ns >= frame.deadline_ns);
        ssx3_frame_clock_frame copy = frame;
        HOST_CHECK(ssx3_host_frame_clock_acknowledge(clock, &copy).code == SSX3_FRAME_CLOCK_STALE);
        HOST_CHECK(ssx3_host_frame_clock_pause(clock).code == SSX3_FRAME_CLOCK_BUSY);
        HOST_CHECK(ssx3_host_frame_clock_acknowledge(clock, &frame).consumed);
    }
    /* Force an overdue receipt, acknowledge it and reuse the timer. */
    ssx3_frame_clock_state state;
    HOST_CHECK(!ssx3_host_frame_clock_get_state(clock, &state).code);
    uint64_t late = state.origin_ns + (state.next_schedule_index + 2) *
                    UINT64_C(1000000000) * rate.rate_denominator / rate.rate_numerator;
    while (fc_now() < late) fc_sleep();
    HOST_CHECK(!ssx3_host_frame_clock_wait(clock, &frame).code);
    HOST_CHECK(frame.wait_called && frame.wait_started_ns >= frame.deadline_ns &&
               frame.wake_ns >= frame.wait_started_ns && frame.missed_deadlines >= 2);
    HOST_CHECK(ssx3_host_frame_clock_acknowledge(clock, &frame).consumed);
    HOST_CHECK(!ssx3_host_frame_clock_wait(clock, &frame).code);
    HOST_CHECK(frame.wait_called && frame.wake_ns >= frame.deadline_ns);
    HOST_CHECK(ssx3_host_frame_clock_acknowledge(clock, &frame).consumed);
    HOST_CHECK(!ssx3_host_frame_clock_pause(clock).code);
    HOST_CHECK(ssx3_host_frame_clock_poll(clock, &frame).code == SSX3_FRAME_CLOCK_PAUSED);
    HOST_CHECK(!ssx3_host_frame_clock_resume(clock).code);
    ssx3_host_clock_alarm *alarm = NULL;
    HOST_CHECK(!ssx3_host_frame_clock_alarm_open(clock, &alarm).code);
    pthread_t thread;
    HOST_CHECK(!pthread_create(&thread, NULL, worker, &alarm));
    HOST_CHECK(!pthread_join(thread, NULL) && !alarm && ssx3_host_is_main_thread());
    for (int cancel = 0; cancel < 2; ++cancel) {
        ssx3_clock_alarm_receipt receipt = {0};
        HOST_CHECK(!ssx3_host_frame_clock_alarm_open(clock, &alarm).code);
        HOST_CHECK(!ssx3_host_clock_alarm_bind(alarm).code);
        HOST_CHECK(ssx3_host_frame_clock_destroy(&clock).code == SSX3_FRAME_CLOCK_BUSY);
        HOST_CHECK(!ssx3_host_clock_alarm_arm(alarm, cancel ? UINT64_C(60000000000) : 2000000, &receipt).code);
        if (cancel) {
            ssx3_frame_clock_outcome early = ssx3_host_clock_alarm_due(alarm, &receipt);
            HOST_CHECK(early.code == SSX3_FRAME_CLOCK_BUSY && early.native_error == EAGAIN);
            HOST_CHECK(!ssx3_host_clock_alarm_cancel(alarm, &receipt).code && !receipt.due);
        } else {
            ssx3_frame_clock_outcome result;
            do {
                fc_sleep();
                result = ssx3_host_clock_alarm_due(alarm, &receipt);
            } while (result.code == SSX3_FRAME_CLOCK_BUSY && fc_now() - receipt.armed_ns < 2000000000);
            HOST_CHECK(!result.code && receipt.due && receipt.expirations == 1 && receipt.observed_ns >= receipt.deadline_ns);
        }
        HOST_CHECK(ssx3_host_clock_alarm_retire(alarm, &receipt).consumed && receipt.retired);
        HOST_CHECK(!ssx3_host_clock_alarm_destroy(&alarm).code);
    }
    rate.rate_numerator=300;rate.rate_denominator=1;
    HOST_CHECK(!ssx3_host_frame_clock_reset(clock,&rate).code);
    uint64_t late_sum=0,late_max=0;
    for(unsigned i=0;i<120;i++){
        HOST_CHECK(!ssx3_host_frame_clock_get_state(clock,&state).code);
        uint64_t expected=state.origin_ns+state.next_schedule_index*UINT64_C(1000000000)/300;
        if(i&1u)while(fc_now()+300000<expected)_mm_pause();
        HOST_CHECK(!ssx3_host_frame_clock_wait(clock,&frame).code);
        HOST_CHECK(frame.deadline_ns==expected&&frame.wait_called&&frame.wake_ns>=expected);
        uint64_t last=frame.schedule_index+frame.missed_deadlines;
        HOST_CHECK(frame.lateness_ns==frame.wake_ns-expected);
        HOST_CHECK(state.origin_ns+last*UINT64_C(1000000000)/300<=frame.wake_ns);
        HOST_CHECK(state.origin_ns+(last+1)*UINT64_C(1000000000)/300>frame.wake_ns);
        late_sum+=frame.lateness_ns;
        if(frame.lateness_ns>late_max)late_max=frame.lateness_ns;
        HOST_CHECK(ssx3_host_frame_clock_acknowledge(clock,&frame).consumed);
    }
    fprintf(stderr,"NATIVE_HOST_300 samples=120 mean_late_ns=%llu max_late_ns=%llu\n",
        (unsigned long long)(late_sum/120),(unsigned long long)late_max);
    rate.mode = SSX3_FRAME_CLOCK_UNCAPPED;
    rate.rate_numerator = rate.rate_denominator = 0;
    HOST_CHECK(!ssx3_host_frame_clock_reset(clock, &rate).code);
    HOST_CHECK(!ssx3_host_frame_clock_poll(clock, &frame).code && !frame.deadline_valid && !frame.wait_called);
    HOST_CHECK(!ssx3_host_frame_clock_acknowledge(clock, &frame).code);
    HOST_CHECK(!ssx3_host_frame_clock_destroy(&clock).code && !clock);
}

static void check_host_lifetimes(void)
{
    ssx3_host_counter *counter = NULL;
    ssx3_counter_prepared config = {1, SSX3_COUNTER_MONOTONIC_ORIGIN_V1, 10000000, 1};
    ssx3_host_counter_sample *sample = NULL;
    ssx3_counter_view view = {0};
    HOST_CHECK(!ssx3_host_counter_create(&counter, &config).code);
    HOST_CHECK(!ssx3_host_counter_sample_acquire(counter, &sample).code);
    HOST_CHECK(!ssx3_host_counter_sample_retain(counter, sample, &view).code);
    HOST_CHECK(view.value->counter == view.value->elapsed_100ns);
    HOST_CHECK(!ssx3_host_counter_sample_consume(counter, &sample).code);
    HOST_CHECK(ssx3_host_counter_sample_retire(counter, &sample).code == SSX3_COUNTER_BUSY);
    HOST_CHECK(!ssx3_host_counter_sample_release(counter, &view).code);
    HOST_CHECK(!ssx3_host_counter_sample_retire(counter, &sample).code);
    HOST_CHECK(!ssx3_host_counter_destroy(&counter).code);
    ssx3_host_graphics_jobs *jobs = NULL;
    ssx3_graphics_jobs_limits limits = {1, 1, 1, 1, 128, 128};
    HOST_CHECK(!ssx3_host_graphics_jobs_create(&jobs, &limits).code);
    uint64_t start = fc_now();
    HOST_CHECK(ssx3_host_graphics_jobs_owner_wait(jobs, 3).code == SSX3_GRAPHICS_JOBS_TIMEOUT);
    HOST_CHECK(fc_now() >= start + 3000000);
    HOST_CHECK(!ssx3_host_graphics_jobs_stop(jobs, SSX3_GRAPHICS_STOP_DRAIN).code);
    HOST_CHECK(!ssx3_host_graphics_jobs_destroy(&jobs).code);
    struct ssx3_grid_capacity grid = {0};
    uint32_t counts[] = {1, 1, 2}, sizes[] = {129, 1024, 0};
    HOST_CHECK(ssx3_grid_capacity_open(&grid, counts, sizes) == EINVAL);
    HOST_CHECK(!ssx3_grid_capacity_close(&grid));
    sizes[2] = 1025;
    HOST_CHECK(!ssx3_grid_capacity_open(&grid, counts, sizes));
    HOST_CHECK(!ssx3_grid_capacity_open_section(&grid, 0, "ASNOW"));
    void *buffer = ssx3_grid_capacity_allocate(&grid, 0, 1024, 5);
    HOST_CHECK(buffer && !((uintptr_t)buffer % 128));
    HOST_CHECK(ssx3_grid_capacity_close(&grid) == EBUSY);
    HOST_CHECK(!ssx3_grid_capacity_close_section(&grid, 0) && !ssx3_grid_capacity_close(&grid));
}

int main(void)
{
    HOST_CHECK(ssx3_host_register_main_thread());
    HOST_CHECK(ESTALE != ENOKEY && ESTALE != ENOENT && ENOKEY != ENOTSUP && ENOTSUP != ECANCELED);
    check_numeric();
#ifdef _WIN32
    check_profile_rows();
#endif
    check_host_lifetimes();
    check_frame_clock();
    check_pause_boundaries();
    check_fixed_clock();
    check_execution_wait_until();
    fprintf(stderr, "NATIVE_HOST_PASS\n");
    return 0;
}
