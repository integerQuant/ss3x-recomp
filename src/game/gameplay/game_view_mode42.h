#ifndef SSX3_NATIVE_GAME_VIEW_MODE42_H
#define SSX3_NATIVE_GAME_VIEW_MODE42_H
#include "gameplay/game_view_chase.h"
/* 5F960 inherits 64430's live base and owns the distinct +380 vector. */
struct ssx3_game_view_mode42 {struct ssx3_game_view_chase base;float previous_direction[4];};
int ssx3_game_view_mode42_target(struct ssx3_game_view_mode42 *,float out[4]);
int ssx3_game_view_mode42_desired(struct ssx3_game_view_mode42 *,const float velocity[4],float out[4]);
int ssx3_game_view_mode42_update(struct ssx3_game_view_mode42 *,uint32_t);
int ssx3_game_view_mode42_reset(struct ssx3_game_view_mode42 *,int32_t,uint32_t);
int ssx3_game_view_mode42_frame(struct ssx3_game_view_mode42 *,uint32_t);
#endif
