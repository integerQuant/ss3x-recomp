#ifndef SSX3_NATIVE_SOUND_SCENE_CONSUMERS_H
#define SSX3_NATIVE_SOUND_SCENE_CONSUMERS_H
#include "audio/process/sound_cancel_outcome.h"
#include <stdint.h>
struct ssx3_sound_cancel_outcome;
struct ssx3_native_sound_context;
struct ssx3_player;
struct ssx3_sound_spatial_value;
/* 10F2C0 and 10C8C0 consume the actual query-owned value.  ENOTSUP
 * denotes an unbacked effect before it is executed. */
struct ssx3_sound_clock_entry;
int ssx3_sound_scene18_retry_timer(const struct ssx3_native_sound_context *,const struct ssx3_sound_clock_entry *);
int ssx3_sound_scene18_cancel(struct ssx3_native_sound_context *,int *);
int ssx3_sound_scene_music_owned(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_sound_spatial_value *,const void *,int *,struct ssx3_sound_cancel_outcome *,int *);
int ssx3_sound_scene_alternate_owned(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_sound_spatial_value *,const void *,int *,struct ssx3_sound_cancel_outcome *,int *);
int ssx3_sound_scene_music(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_sound_spatial_value *,int *completed);
int ssx3_sound_scene_environment(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_sound_spatial_value *);
int ssx3_sound_scene_alternate(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_sound_spatial_value *,int *completed);
/* 10AE80, shared by scene queries and Source 10C2F0 retirement. */
int ssx3_sound_scene_apply_mix(struct ssx3_native_sound_context *,int32_t);
int ssx3_sound_scene18_cancel_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
#endif
