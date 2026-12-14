#ifndef SSX3_NATIVE_SOUND_COLLISION_SPEECH_H
#define SSX3_NATIVE_SOUND_COLLISION_SPEECH_H
#include <stdint.h>
struct ssx3_native_sound_context;
struct ssx3_player_reset_services;
/* 11D900 -> 11A900(NULL,1,1), the collision-specific caller. */
int ssx3_sound_special77(struct ssx3_native_sound_context *,const struct ssx3_player_reset_services *,int32_t,int *);
int ssx3_sound_collision_special77(struct ssx3_native_sound_context *,const struct ssx3_player_reset_services *);
#endif
