#ifndef SSX3_NATIVE_SPEECH_RANDOM_H
#define SSX3_NATIVE_SPEECH_RANDOM_H
#include "services/numeric/game_random.h"
#include <stdint.h>
struct ssx3_speech_random {
 struct ssx3_game_random generator;
 struct {uint16_t value,key;} history[32];
 unsigned cursor;
};
/* 1A0320 initializes the distinct speech generator from the real 106B60
 * process draw and clears the actual bounded selection history. */
void ssx3_speech_random_seed(struct ssx3_speech_random *,uint32_t draw);
/* 1A03B0 returns the original low word and updates its real history. */
int ssx3_speech_random_select(struct ssx3_speech_random *,int32_t count,int32_t key,uint16_t *result);
#endif
