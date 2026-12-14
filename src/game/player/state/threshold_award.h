#ifndef SSX3_NATIVE_PLAYER_THRESHOLD_AWARD_H
#define SSX3_NATIVE_PLAYER_THRESHOLD_AWARD_H
#include <stdint.h>
struct ssx3_player;
/* 33D40: actual mode threshold, numeric HUD effect and conditional speech.
 * A native error may follow committed Source writes; do not replay the call. */
int ssx3_player_threshold_award(struct ssx3_player *,int32_t amount);
#endif
