#ifndef SSX3_NATIVE_PLAYER_EFFECT_LIGHTING_H
#define SSX3_NATIVE_PLAYER_EFFECT_LIGHTING_H
struct ssx3_player_effect_vectors;
struct ssx3_quadratic_lighting;
/* 225B0's 22643–226C3 join consumes the actual +DB0 state after the
 * preceding process/scene light inputs have populated this lighting. */
int ssx3_player_effect_vectors_apply_lighting(const struct ssx3_player_effect_vectors *,struct ssx3_quadratic_lighting *);
#endif
