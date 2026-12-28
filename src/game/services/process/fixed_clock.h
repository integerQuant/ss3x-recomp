#ifndef SSX3_NATIVE_FIXED_CLOCK_H
#define SSX3_NATIVE_FIXED_CLOCK_H
#include <stdint.h>
struct ssx3_native_fixed_clock {
 uint64_t origin_ns,last_ns,pause_ns,completed,cancelled;
 uint32_t numerator,denominator;
 unsigned active,paused;
};
struct ssx3_native_present_window {
 uint64_t owner,epoch,row,origin_ns,until_ns;
 uint32_t rate;
};
uint64_t ssx3_native_present_after(const struct ssx3_native_present_window *,const struct ssx3_native_fixed_clock *,
 uint64_t,uint64_t,uint64_t,uint32_t);
static inline uint64_t ssx3_native_present_wait(uint64_t now,uint64_t after,uint64_t physics)
{
 if(after<=now||physics<=now)return 0;
 return after<physics?after:physics;
}
int ssx3_native_present_wake(uint64_t next,uint64_t now,uint64_t *wake,uint64_t *retried);
int ssx3_native_present_slot(uint32_t,uint64_t *,uint64_t *);
int ssx3_native_fixed_clock_now(uint64_t *);
int ssx3_native_fixed_clock_start(struct ssx3_native_fixed_clock *,uint64_t,uint32_t,uint32_t);
int ssx3_native_fixed_clock_observe(struct ssx3_native_fixed_clock *,uint64_t,uint64_t *);
int ssx3_native_fixed_clock_pending(const struct ssx3_native_fixed_clock *,uint64_t *);
int ssx3_native_fixed_clock_complete(struct ssx3_native_fixed_clock *,uint64_t);
int ssx3_native_fixed_clock_cancel(struct ssx3_native_fixed_clock *,uint64_t);
int ssx3_native_fixed_clock_deadline(const struct ssx3_native_fixed_clock *,uint64_t *);
int ssx3_native_fixed_clock_delay_ms(const struct ssx3_native_fixed_clock *,uint32_t *);
int ssx3_native_fixed_clock_poll_delay_ms(const struct ssx3_native_fixed_clock *,uint32_t *);
int ssx3_native_fixed_clock_pause(struct ssx3_native_fixed_clock *,uint64_t);
int ssx3_native_fixed_clock_resume(struct ssx3_native_fixed_clock *,uint64_t);
int ssx3_native_fixed_clock_pause_at(struct ssx3_native_fixed_clock *,uint64_t);
int ssx3_native_fixed_clock_resume_at(struct ssx3_native_fixed_clock *,uint64_t);
struct ssx3_native_present_time {
 uint64_t slot,next_ns,step,elapsed_ns;
 float alpha;
};
uint64_t ssx3_native_present_sample_ns(const struct ssx3_native_present_time *,uint64_t,uint64_t,uint32_t,uint32_t);
uint64_t ssx3_native_present_next_extra(uint64_t origin,uint64_t next,uint64_t sample,uint32_t rate);
int ssx3_native_fixed_clock_from_step(struct ssx3_native_fixed_clock *,uint64_t,uint64_t,uint32_t);
int ssx3_native_fixed_clock_present_step(struct ssx3_native_fixed_clock *,uint64_t,uint64_t,uint64_t,uint32_t,int *);
int ssx3_native_fixed_clock_frame(const struct ssx3_native_fixed_clock *,uint64_t,uint32_t,uint32_t,int,unsigned,struct ssx3_native_present_time *);
int ssx3_native_fixed_clock_presentation(const struct ssx3_native_fixed_clock *,uint64_t,uint32_t,uint32_t,struct ssx3_native_present_time *);
float ssx3_surface_effect_fraction(uint64_t,uint64_t,uint32_t);
#endif
