#ifndef SSX3_NATIVE_GAME_STATE_FADE_H
#define SSX3_NATIVE_GAME_STATE_FADE_H
#include <stdint.h>
/* Shared 0D7510 state owner; actor serialization owns both values. */
struct ssx3_native_game_state_fade {float phase;uint8_t stopping;};
void ssx3_native_game_state_fade_construct(struct ssx3_native_game_state_fade *);
/* 0D6A60 publishes stopping on every call and returns the real stop gate. */
int ssx3_native_game_state_fade_request_stop(struct ssx3_native_game_state_fade *);
/* 0D6A80; the game actor invokes it at each actual source update point. */
void ssx3_native_game_state_fade_update(struct ssx3_native_game_state_fade *);
#endif
