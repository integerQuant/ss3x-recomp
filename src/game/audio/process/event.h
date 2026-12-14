#ifndef SSX3_NATIVE_AUDIO_EVENT_H
#define SSX3_NATIVE_AUDIO_EVENT_H
#include "audio/process/sound_cancel_outcome.h"
#include "audio/mixer/voice_pool.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_script_sound_registry;
struct ssx3_audio_bank_notifications;
struct ssx3_audio_event_request {
 struct ssx3_audio_layer_event layer;
 int8_t key,velocity;
};
struct ssx3_audio_event_result { int native_error; int32_t game_result; unsigned partial,actor_entered; };
struct ssx3_audio_event_retained {uint32_t *handles;size_t count;int cleanup_error;struct ssx3_audio_voice_pool *pool;unsigned abort_running;};
/* 1905C0 initializes these actual event controls at context construction. */
void ssx3_audio_event_initialize(struct ssx3_audio_event_request *);
/* The live request and actor survive real callbacks. Bank is captured at
 * admission; callbacks may remove or replace its registry slot. */
struct ssx3_audio_event_result ssx3_audio_event_start(struct ssx3_script_sound_registry *,struct ssx3_audio_voice_pool *,struct ssx3_audio_bank_notifications *,struct ssx3_audio_random *,int16_t bank_slot,size_t instrument,const struct ssx3_audio_event_request *);
struct ssx3_audio_event_result ssx3_audio_event_start_owned(struct ssx3_script_sound_registry *,struct ssx3_audio_voice_pool *,struct ssx3_audio_bank_notifications *,struct ssx3_audio_random *,int16_t,size_t,const struct ssx3_audio_event_request *,struct ssx3_audio_event_retained *);
int ssx3_audio_event_retained_abort(struct ssx3_audio_voice_pool *,struct ssx3_audio_event_retained *,int *completed);
int ssx3_audio_event_retained_abort_continue(struct ssx3_audio_voice_pool *,struct ssx3_audio_event_retained *,struct ssx3_sound_cancel_outcome *);
int ssx3_audio_event_retained_handoff_error(struct ssx3_audio_voice_pool *,struct ssx3_audio_event_retained *,int *);
#endif
