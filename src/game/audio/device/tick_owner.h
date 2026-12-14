#ifndef SSX3_NATIVE_AUDIO_TICK_OWNER_H
#define SSX3_NATIVE_AUDIO_TICK_OWNER_H
#include "audio/device/tick_list.h"
#include "audio/process/sound_cancel_outcome.h"
struct ssx3_native_strm_retirement;
#include <stdint.h>
#include <stdatomic.h>
struct ssx3_audio_voice_pool;
struct ssx3_audio_output_owner;
struct ssx3_audio_tick_hook { void (*invoke)(void *); void *context; };
struct ssx3_audio_tick_owner {
 struct ssx3_audio_channel_actor *actor;
 struct ssx3_audio_voice_pool *pool;
 struct ssx3_audio_output_owner *output;
 struct ssx3_audio_tick_list listeners;
 struct ssx3_audio_tick_hook before,after;
 struct ssx3_audio_tick_hook periodic[17];
 int (*shutdown)(void *);void *shutdown_context;
 int (*shutdown_continue)(void *,struct ssx3_native_strm_retirement *);
 struct ssx3_sound_cancel_outcome shutdown_out;unsigned shutdown_active;
 unsigned periodic_count,pending,thread_owned;
 float interval,accumulator;
 int32_t tick;
 atomic_int error;
};
/* 18F440/18F470 own the real actor's ordered periodic callbacks. */
int ssx3_audio_tick_register(struct ssx3_audio_tick_owner *,struct ssx3_audio_tick_hook,int *committed);
int ssx3_audio_tick_unregister(struct ssx3_audio_tick_owner *,struct ssx3_audio_tick_hook,int *committed);
/* Invoke the live MIDI shutdown hook at its 190E20 position; the other
 * shutdown callbacks and device/thread teardown remain separate operations. */
int ssx3_audio_tick_shutdown(struct ssx3_audio_tick_owner *);
/* Zero-initialized native process storage. The real 190xxx constructor
 * supplies interval after configuration;
 * caller retains actor, pool, output and installed callback owners. */
int ssx3_audio_tick_owner_initialize(struct ssx3_audio_tick_owner *,
 struct ssx3_audio_channel_actor *,struct ssx3_audio_voice_pool *,
 struct ssx3_audio_output_owner *,float interval);
/* The process retains the sound actor lock after pre_output succeeds; acquire
 * the actual voice position at that point, then call output with its actual
 * SDK-equivalent write position. Neither operation fabricates that position. */
int ssx3_audio_tick_pre_output(struct ssx3_audio_tick_owner *);
int ssx3_audio_tick_output(struct ssx3_audio_tick_owner *,uint32_t write_position);
/* A failed native cursor acquisition ends the owned operation with its real
 * error; completed pre-output mutations remain as source-side state. */
int ssx3_audio_tick_fail(struct ssx3_audio_tick_owner *,int error);
int ssx3_audio_tick_shutdown_continue(struct ssx3_audio_tick_owner *,struct ssx3_native_strm_retirement *);
#endif
