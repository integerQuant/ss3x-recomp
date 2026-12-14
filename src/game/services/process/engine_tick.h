#ifndef SSX3_NATIVE_ENGINE_TICK_H
#define SSX3_NATIVE_ENGINE_TICK_H
#include <stdint.h>
struct ssx3_native_engine_tick;
struct ssx3_native_engine_tick_ops {void (*update)(struct ssx3_native_engine_tick *);};
/* The real process engine owns this live state and its native update method. */
struct ssx3_native_engine_tick {const struct ssx3_native_engine_tick_ops *ops;uint32_t count;float step,fraction;int native_error;uint64_t deadline_ns;};
int ssx3_native_engine_tick_advance(struct ssx3_native_engine_tick *);
#endif
