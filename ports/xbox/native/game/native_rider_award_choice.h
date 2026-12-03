#ifndef SSX3_NATIVE_RIDER_AWARD_CHOICE_H
#define SSX3_NATIVE_RIDER_AWARD_CHOICE_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_game_random;
/* 53E10's real owned reward bitset and live decoded category count. This
 * chooses but does not grant; its caller performs the actual 53A20/etc. */
int ssx3_rider_award_choice(const uint8_t *owned,size_t owned_bytes,int32_t total,struct ssx3_game_random *,int32_t *choice);
#endif
