#ifndef SSX3_NATIVE_PLAYER_PAIR_RESPONSE_H
#define SSX3_NATIVE_PLAYER_PAIR_RESPONSE_H
#include <stdint.h>
struct ssx3_player;struct ssx3_player_reset_services;
/* 2BCA0 is a synchronous manager/Player borrow, not a frame dispatcher. */
int ssx3_player_pair_frame(struct ssx3_player *,const struct ssx3_player_reset_services *);
/* 1F130 returns its actual PC24 register value to 2BCA0. */
int ssx3_player_pair_weight(const struct ssx3_player *,const struct ssx3_player_reset_services *,double *);
/* 2A6E0: both Players are genuine manager-owned, live synchronous borrows. */
int ssx3_player_pair_response(struct ssx3_player *,struct ssx3_player *,
 const struct ssx3_player_reset_services *,float impulse,const float direction[4],uint8_t special);
/* Real 2EE10/2EE60/2EEB0/2F1D0 Sound/profile/score effects. */
int ssx3_player_pair_outcome(struct ssx3_player *,struct ssx3_player *,
 const struct ssx3_player_reset_services *,uint8_t special,uint8_t bailout);
struct ssx3_native_sound_context;
int ssx3_sound_player_rank_change(struct ssx3_native_sound_context *,struct ssx3_player *,
 struct ssx3_player *next,struct ssx3_player *previous,int32_t old_rank,int32_t new_rank,
 const struct ssx3_player_reset_services *);
#endif
