#ifndef SSX3_NATIVE_PLAYER_EFFECT_VECTORS_H
#define SSX3_NATIVE_PLAYER_EFFECT_VECTORS_H
#include <stdint.h>
/* The real embedded Physics +DB0 owner. Its five pairs are live inputs to
 * downstream Physics/effect consumers and are reset by the Player actor. */
struct ssx3_player_effect_vectors {
 float accumulated[3];
 int32_t count;
 float sizes[5][3],vectors[5][4];
 uint8_t first_enabled,second_enabled;
};
/* 1B3D70 resets only accumulated/count/flags; it does not clear old pairs. */
void ssx3_player_effect_vectors_reset(struct ssx3_player_effect_vectors *);
void ssx3_player_effect_vectors_accumulate(struct ssx3_player_effect_vectors *,const float value[3]);
/* 1B3DC0 publishes both values, then increments the real count. */
int ssx3_player_effect_vectors_append(struct ssx3_player_effect_vectors *,const float vector[4],const float size[3]);
void ssx3_player_effect_vectors_set_first(struct ssx3_player_effect_vectors *,uint8_t);
void ssx3_player_effect_vectors_set_second(struct ssx3_player_effect_vectors *,uint8_t);
#endif
