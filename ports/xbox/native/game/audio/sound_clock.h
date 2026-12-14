#ifndef SSX3_NATIVE_SOUND_CLOCK_H
#define SSX3_NATIVE_SOUND_CLOCK_H
#include <stdint.h>
struct ssx3_audio_tick_owner;
struct ssx3_audio_channel_actor;
struct ssx3_sound_clock;
struct ssx3_sound_clock_publication { struct ssx3_sound_clock *current; struct ssx3_audio_tick_owner *tick_owner; unsigned registrations; };
struct ssx3_sound_clock_entry;
/* Native callbacks own their actual target and payload; no source addresses are
 * used for dispatch. A native failure is distinct from the game's return. */
struct ssx3_sound_clock_callback_result { int32_t game_result; int native_error; unsigned native_pending; };
typedef struct ssx3_sound_clock_callback_result (*ssx3_sound_clock_callback)(void *,struct ssx3_sound_clock_entry *);
struct ssx3_sound_clock_entry {
 uint32_t active;
 int32_t selector,remaining;
 unsigned callback_pending;
 ssx3_sound_clock_callback callback;
 void *target;
 void *payload_owner;
 void (*payload_release)(void *);
 int32_t payload[4];
};
/* Real 102900 subobject embedded in the high-level sound owner. */
struct ssx3_sound_clock {
 uint32_t pause_selector,ticks,previous,delta,allocation_depth,dispatch_depth;
 uint32_t resume_index;
 unsigned resume_pending,resume_faulted;
 unsigned source_stopped;
 struct ssx3_sound_clock_entry entries[48];
 struct ssx3_audio_tick_owner *tick_owner;
 struct ssx3_audio_channel_actor *actor;
 struct ssx3_sound_clock_publication *publication;
 unsigned registered;
};
/* Enclosing 10C8F0 allocation is actually zero-filled before construction. */
int ssx3_sound_clock_initialize(struct ssx3_sound_clock *,struct ssx3_sound_clock_publication *);
/* 102860 appends on every 10C8F0 call, including repeated getters. The
 * destructor removes one match as 18F470 does; publication owns any remaining
 * callbacks through actual device shutdown, and resolves the live clock. */
/* Bind the actual device actor before derived speech/resource construction;
 * callback registration remains its separate original operation. */
int ssx3_sound_clock_bind_actor(struct ssx3_sound_clock *,struct ssx3_audio_channel_actor *);
int ssx3_sound_clock_register(struct ssx3_sound_clock *,struct ssx3_audio_tick_owner *);
int ssx3_sound_clock_close(struct ssx3_sound_clock *);
int ssx3_sound_clock_ready_to_retire(struct ssx3_sound_clock *);
int ssx3_sound_clock_schedule_attempt(struct ssx3_sound_clock *,int32_t,ssx3_sound_clock_callback,void *,void *,const int32_t [4],int32_t *,int *);
int ssx3_sound_clock_schedule(struct ssx3_sound_clock *,int32_t,ssx3_sound_clock_callback,void *,void *,const int32_t [4],int32_t *);
/* Transfers one already-retained native payload only if game_index >= 0. */
int ssx3_sound_clock_schedule_owned(struct ssx3_sound_clock *,int32_t,ssx3_sound_clock_callback,void *,void *,void (*)(void *),const int32_t [4],int32_t *);
int ssx3_sound_clock_dispatch(struct ssx3_sound_clock *);
int ssx3_sound_clock_cancel_all(struct ssx3_sound_clock *);
int ssx3_sound_clock_cancel_all_attempt(struct ssx3_sound_clock *,int *);
/* 102A50 compares the native callback and its actual target, then resets
 * every matching entry. Source and periodic callbacks share the audio actor. */
int ssx3_sound_clock_cancel_callback(struct ssx3_sound_clock *,ssx3_sound_clock_callback,void *target);
int ssx3_sound_clock_cancel_callback_attempt(struct ssx3_sound_clock *,ssx3_sound_clock_callback,void *target,int *completed);
/* 1029F0 called directly by 108870. The real audio actor serializes the
 * tick against its periodic producer; committed survives a late unlock error. */
int ssx3_sound_clock_advance(struct ssx3_sound_clock *,int *committed);
int ssx3_sound_clock_has_payload(const struct ssx3_sound_clock *,const void *);
int ssx3_sound_clock_retire_source(struct ssx3_sound_clock *);
#endif
