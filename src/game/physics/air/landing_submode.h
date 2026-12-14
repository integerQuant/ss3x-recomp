#ifndef SSX3_NATIVE_PLAYER_LANDING_SUBMODE_H
#define SSX3_NATIVE_PLAYER_LANDING_SUBMODE_H
#include <stdint.h>
struct ssx3_player;
/* Physics+2D0: distinct Source submode-7 owner. */
struct ssx3_player_landing_submode {float value;int32_t index;};
/* step points to the live Player process's mutable 2F03EC cell. */
int ssx3_player_landing_submode_enter(struct ssx3_player_landing_submode *,struct ssx3_player *,const float *step);
int ssx3_player_landing_submode_exit(struct ssx3_player *,const float *step);
#endif
