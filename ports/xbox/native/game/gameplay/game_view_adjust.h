#ifndef SSX3_NATIVE_GAME_VIEW_ADJUST_H
#define SSX3_NATIVE_GAME_VIEW_ADJUST_H
#include "gameplay/game_view_position.h"
struct ssx3_game_view_adjust {
 struct ssx3_game_view_position *position;
 float motion_filter[4],held_difference[4],camera_flag_blend,transition;
 int32_t transition_state;
};
int ssx3_game_view_adjust_motion(struct ssx3_game_view_adjust *,const struct ssx3_game_view_sample *,float,float,const float up[4],const float zero[4]);
int ssx3_game_view_adjust_flag(struct ssx3_game_view_adjust *,float,float,float,float,const float up[4],const float refinement[4],const float half[4]);
int ssx3_game_view_adjust_transition(struct ssx3_game_view_adjust *,const struct ssx3_game_view_sample *,float,float,float,const float up[4]);
#endif
