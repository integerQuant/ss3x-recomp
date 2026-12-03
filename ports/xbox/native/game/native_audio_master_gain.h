#ifndef SSX3_NATIVE_AUDIO_MASTER_GAIN_H
#define SSX3_NATIVE_AUDIO_MASTER_GAIN_H
#include <stdint.h>
struct ssx3_audio_channel_actor;
/* 1909F0. Actual actor, voice groups, metadata tables and mixer must outlive
 * the call. Unsupported active voice families are refused at admission. */
int ssx3_audio_actor_set_master_gain(struct ssx3_audio_channel_actor *,int8_t);
#endif
