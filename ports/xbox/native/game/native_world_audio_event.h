#ifndef SSX3_NATIVE_WORLD_AUDIO_EVENT_H
#define SSX3_NATIVE_WORLD_AUDIO_EVENT_H
#include <stdint.h>
#include "native_sound_cancel_outcome.h"
struct ssx3_native_sound_context;
struct ssx3_world_audio_instance;
struct ssx3_world_audio_process;
/* 11E894 -> FF870: the instance owns the real in-progress context frame and
 * any accepted voice until the monitor is published or cleanup consumes it. */
int ssx3_world_audio_event_start(struct ssx3_native_sound_context *,struct ssx3_world_audio_instance *,int32_t bank,int32_t instrument);
int ssx3_world_audio_event_abort(struct ssx3_native_sound_context *,struct ssx3_world_audio_instance *,int *consumed);
int ssx3_world_audio_group_event_start(struct ssx3_native_sound_context *,struct ssx3_world_audio_instance *,int32_t event);
int ssx3_world_audio_group_event_abort(struct ssx3_native_sound_context *,struct ssx3_world_audio_instance *,int *consumed);
int ssx3_world_audio_group_event_retire(struct ssx3_native_sound_context *,struct ssx3_world_audio_instance *,int *consumed);
int ssx3_world_audio_group_retire_all(struct ssx3_native_sound_context *,struct ssx3_world_audio_process *,int *consumed);
/* 11E600's admitted kind-1 and named kind-3 branches; other condition families remain
 * owned by their actual gameplay/speech producers. */
int ssx3_world_audio_group_instance_update(struct ssx3_native_sound_context *,struct ssx3_world_audio_process *,struct ssx3_world_audio_instance *);
/* The caller supplies the actual high-level sound pause byte. */
int ssx3_world_audio_group_tick(struct ssx3_native_sound_context *,struct ssx3_world_audio_process *,uint8_t paused);
int ssx3_world_audio_event_abort_continue(struct ssx3_native_sound_context *,struct ssx3_world_audio_instance *,struct ssx3_sound_cancel_outcome *);
int ssx3_world_audio_group_event_abort_continue(struct ssx3_native_sound_context *,struct ssx3_world_audio_instance *,struct ssx3_sound_cancel_outcome *);
int ssx3_world_audio_group_event_retire_continue(struct ssx3_native_sound_context *,struct ssx3_world_audio_instance *,struct ssx3_sound_cancel_outcome *);
int ssx3_world_audio_group_retire_all_continue(struct ssx3_native_sound_context *,struct ssx3_world_audio_process *,struct ssx3_sound_cancel_outcome *);
#endif
