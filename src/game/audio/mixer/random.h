#ifndef SSX3_NATIVE_AUDIO_RANDOM_H
#define SSX3_NATIVE_AUDIO_RANDOM_H
#include "services/numeric/game_random.h"
#include <stdint.h>
/* The sound engine has its own process RNG. It uses the same integer
 * algorithm as the game RNG but is seeded independently during audio init. */
struct ssx3_audio_random { struct ssx3_game_random state; };
void ssx3_audio_random_seed(struct ssx3_audio_random *,uint32_t seed);
uint32_t ssx3_audio_random_next(struct ssx3_audio_random *);
int32_t ssx3_audio_random_signed_range(struct ssx3_audio_random *,int32_t width);
#endif
