#ifndef SSX3_NATIVE_PROCESS_CALLBACKS_H
#define SSX3_NATIVE_PROCESS_CALLBACKS_H
#include "services/process/actor.h"
#include <stdatomic.h>
#include <stdint.h>
/* One process-owned scheduler; registration and dispatch belong to its
 * designated actor. The actual timer delivery thread advances tick only after
 * a real event, and owns its own start/stop and lifetime. */
typedef void (*ssx3_native_tick_callback)(void *);
struct ssx3_process_tick_slot {ssx3_native_tick_callback callback;void *context;};
typedef uint32_t (*ssx3_process_callback)(void *context,uint32_t argument,uint32_t lateness);
struct ssx3_native_timer_service;
struct ssx3_process_callback_slot {
 ssx3_process_callback callback; void *context;
 uint32_t interval, deadline; int active;
};
struct ssx3_process_callbacks {
 struct ssx3_native_actor *actor; struct ssx3_native_timer_service *timers; atomic_uint_least32_t tick,elapsed_ticks; atomic_int error;
 struct ssx3_process_callback_slot slots[16];
 struct ssx3_process_tick_slot tick_slots[8];
 uint32_t dispatch_tick; unsigned registration_depth; float timer_remainder;
};
void ssx3_process_callbacks_init(struct ssx3_process_callbacks *,struct ssx3_native_actor *);
void ssx3_process_callbacks_delivered_tick(struct ssx3_process_callbacks *);
int ssx3_process_callbacks_is_actor(const struct ssx3_process_callbacks *);
int ssx3_process_callbacks_register(struct ssx3_process_callbacks *,ssx3_process_callback,void *,uint32_t,uint32_t);
void ssx3_process_callbacks_remove(struct ssx3_process_callbacks *,ssx3_process_callback,void *);
uint32_t ssx3_process_callbacks_dispatch(struct ssx3_process_callbacks *,uint32_t);
#endif
