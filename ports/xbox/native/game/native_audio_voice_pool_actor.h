#ifndef SSX3_NATIVE_AUDIO_VOICE_POOL_ACTOR_H
#define SSX3_NATIVE_AUDIO_VOICE_POOL_ACTOR_H
#include "native_audio_voice_pool.h"
/* Existing concrete pool bodies. Caller holds the actual audio actor across
 * every operation, so no nested lock/unlock obscures commitment. */
uint8_t pool_next_event_tag_locked(struct ssx3_audio_voice_pool *);
int pool_publish_event_locked(struct ssx3_audio_voice_pool *,struct ssx3_audio_voice_group *const *,size_t,uint8_t);
int pool_acquire_locked(struct ssx3_audio_voice_pool *,struct ssx3_script_sound_bank *,int16_t,size_t,size_t,
 size_t,size_t,int32_t,const struct ssx3_audio_layer_event *,struct ssx3_audio_random *,struct ssx3_audio_voice_group **);
struct ssx3_audio_voice_group *pool_lookup_locked(struct ssx3_audio_voice_pool *,uint32_t);
#endif
