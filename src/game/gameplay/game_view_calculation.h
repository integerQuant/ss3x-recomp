#ifndef SSX3_NATIVE_GAME_VIEW_CALCULATION_H
#define SSX3_NATIVE_GAME_VIEW_CALCULATION_H
#include <stdint.h>
#include "gameplay/game_view_target.h"
/* Native state actually retained by the camera calculations; target and its
 * Player/scene owners remain live throughout each Source operation. */
struct ssx3_game_view_filter {
 float inputs[5],outputs[5],errors[5];
 int32_t cursor;
 float proportional,integral,derivative;
};
struct ssx3_game_view_heading_tuning {float dead_angle,angle_scale,min_blend,max_blend;};
struct ssx3_game_view_calculation {
 struct ssx3_game_view_target target;
 float camera_position[4],previous_velocity[4],previous_horizontal[4];
 float published_scalar,published_half_scalar,target_position[4];
 float heading[4],previous_fast_velocity[4];
 struct ssx3_game_view_filter heading_filter;
 int32_t fade_ticks,last_mode1_tick,mode1_delay;
 float mode1_elapsed_22c; /* Shared 63130/66020 camera timer. */
 uint8_t mode1_entered,mode1_triggered,mode1_aux,mode1_suppress_delay;
 uint8_t published_mode5;
};
struct ssx3_game_view_sample {
 float camera_position[4],head_position[4],velocity[4];
 float direction[4];
 int32_t physics_mode;
 float speed,fade,scalar,half_scalar,second_scalar;
 uint8_t mode2,mode5,mode1,mode4;
};
struct ssx3_game_view_velocity_tuning {
 float low_factor,high_factor,low_threshold,high_threshold;
 float alternate_low_factor,alternate_high_factor,alternate_low_threshold,alternate_high_threshold;
};
/* 62CF0. The target is a bound real Player with a loaded pose and live
 * physics. zero/refinement/half are the actual process numeric vectors. */
int ssx3_game_view_calculate_velocity(struct ssx3_game_view_calculation *,
 const struct ssx3_game_view_velocity_tuning *,const float zero[4],
 const float refinement[4],const float half[4],struct ssx3_game_view_sample *);
/* 63090/63130/63240, called in that order by 60B00. The tick is the
 * actual Source PlayerManager tick read by 127D0. */
void ssx3_game_view_update_fade(struct ssx3_game_view_calculation *,struct ssx3_game_view_sample *);
void ssx3_game_view_update_mode1(struct ssx3_game_view_calculation *,const struct ssx3_game_view_sample *,uint32_t tick);
void ssx3_game_view_capture_target(struct ssx3_game_view_calculation *,const struct ssx3_game_view_sample *);
/* 63270 uses the live tuning and the 62A00 filter constructed by the real
 * camera owner; invalid filter cursor is refused at operation admission. */
int ssx3_game_view_update_heading(struct ssx3_game_view_calculation *,
 struct ssx3_game_view_sample *,const struct ssx3_game_view_heading_tuning *);
#endif
