#ifndef SSX3_NATIVE_GAME_VIEW_POSITION_H
#define SSX3_NATIVE_GAME_VIEW_POSITION_H
#include "gameplay/game_view_calculation.h"
/* Remaining camera state is owned by the same real algorithm as calculation;
 * process tuning and up are supplied by its real enclosing process owner. */
struct ssx3_game_view_position {
 struct ssx3_game_view_calculation *calculation;
 float distance,height,fov_factor,mode5_time,vertical,stored_height,stored_target_scalar;
 float scalar_peak,peak_decay,previous_scalar,mode5_difference[4],mode5_target[4];
 float field_of_view;
 uint8_t fallback_applied;
};
struct ssx3_game_view_distance_tuning {
 float base,speed_scale,speed_threshold,scalar_scale,scalar_decay,approach,retreat;
};
struct ssx3_game_view_height_tuning {float speed_scale,offset,scalar_scale,second_scale,smoothing;};
struct ssx3_game_view_fov_tuning {float speed_scale,scale,scalar_scale,smoothing;};
struct ssx3_game_view_mode5_tuning {float duration,offset,smoothing,decay;};
struct ssx3_game_view_target_height_tuning {float base,speed_scale,second_scale,scalar_scale,smoothing;};
int ssx3_game_view_position_guard(struct ssx3_game_view_position *,const float up[4]);
int ssx3_game_view_apply_distance(struct ssx3_game_view_position *,const struct ssx3_game_view_sample *,const struct ssx3_game_view_distance_tuning *,const float up[4]);
int ssx3_game_view_apply_height(struct ssx3_game_view_position *,const struct ssx3_game_view_sample *,const struct ssx3_game_view_height_tuning *,const float up[4]);
int ssx3_game_view_apply_fov(struct ssx3_game_view_position *,const struct ssx3_game_view_sample *,const struct ssx3_game_view_fov_tuning *,const float up[4]);
int ssx3_game_view_apply_mode5(struct ssx3_game_view_position *,const struct ssx3_game_view_sample *,const struct ssx3_game_view_mode5_tuning *,const float up[4]);
int ssx3_game_view_apply_target_height(struct ssx3_game_view_position *,const struct ssx3_game_view_sample *,const struct ssx3_game_view_target_height_tuning *,const float up[4]);
#endif
