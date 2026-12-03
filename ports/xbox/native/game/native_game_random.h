#ifndef SSX3_NATIVE_GAME_RANDOM_H
#define SSX3_NATIVE_GAME_RANDOM_H
#include <stdint.h>

/* Each original random stream has its own process owner. These are the
 * algorithm's six meaningful 32-bit integers, not host register state.
 * Callers preserve the game's actor ordering; this API adds no hidden lock. */
struct ssx3_game_random {
 uint32_t accumulator,sum1,sum2,sum3,sum4,counter;
};
void ssx3_game_random_seed(struct ssx3_game_random *,uint32_t);
uint32_t ssx3_game_random_next(struct ssx3_game_random *);
/* 202C80: PC24 arithmetic return, before the caller's actual float spill or
 * further arithmetic. This consumes precisely one draw from the given owner. */
double ssx3_game_random_range(struct ssx3_game_random *,float lower,float upper);
#endif
