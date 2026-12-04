#ifndef SSX3_NATIVE_SOUND_PLAYER_QUEUE_H
#define SSX3_NATIVE_SOUND_PLAYER_QUEUE_H
#include "native_sound_cancel_outcome.h"
#include <stdint.h>
struct ssx3_native_sound_context;
struct ssx3_grid_object;
struct ssx3_scene_spatial_lifetime;
/* Native pointer backing for the Source 32-bit ring word. */
struct ssx3_sound_queue_word { int32_t value; struct ssx3_grid_object *object; struct ssx3_scene_spatial_lifetime *life; };
/*111470/111A30 share the actual200-word ring, with five words per event.
 * A queued event refers to an already performed Sound operation. */
int ssx3_sound_player_queue_contains(struct ssx3_native_sound_context *,int32_t kind,int32_t subject,int *);
int ssx3_sound_player_queue_add(struct ssx3_native_sound_context *,int32_t kind,int32_t handle,int32_t ticks,int32_t parameter,int32_t subject);
int ssx3_sound_player_queue_contains_object(struct ssx3_native_sound_context *,struct ssx3_grid_object *,int32_t,int *);
int ssx3_sound_player_queue_add_object(struct ssx3_native_sound_context *,struct ssx3_grid_object *,int32_t,int32_t,int32_t,int32_t);
void ssx3_sound_player_queue_dispose(struct ssx3_native_sound_context *);
int ssx3_sound_player_queue_abort_eviction_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_player_queue_abort_eviction(struct ssx3_native_sound_context *,int *completed);
/*1115D0 uses the actual periodic Sound clock, never a fixture/game clock. */
int ssx3_sound_player_queue_update(struct ssx3_native_sound_context *);
/*111C90 retains the original word-count iteration, including its behavior
 * on a partially filled five-word record. */
int ssx3_sound_player_queue_deadline(struct ssx3_native_sound_context *,int32_t kind,int32_t ticks,int32_t subject);
#endif
