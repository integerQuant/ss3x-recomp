#ifndef SSX3_NATIVE_GAME_VIEW_MOTION_H
#define SSX3_NATIVE_GAME_VIEW_MOTION_H
#include "gameplay/game_view_position.h"
#include "gameplay/game_view_curve.h"
/* Process-owned live 2F79F0..2F7AAC: authored camera curve key pairs. */
struct ssx3_game_view_motion_keys {float time,value;};
float ssx3_game_view_remap(float low,float high,float value);
float ssx3_game_view_smooth_remap(float low,float high,float value);
struct ssx3_game_view_motion_tuning {
 struct ssx3_game_view_motion_keys first[12],second[12];
 float blend_duration;
};
struct ssx3_game_view_motion_parameters {float initial_strength,contact_strength,damping_target;};
/* Process-owned real 33959C/3395A0/3395A4 publication. The camera owns
 * the borrowed curves and must clear publication before curve retirement. */
struct ssx3_game_view_curve_publication {
 struct ssx3_game_view_curve *first,*second;
 uint8_t enabled;
};
struct ssx3_game_view_motion {
 struct ssx3_game_view_position *position;
 struct ssx3_game_view_curve primary[2],secondary[2];
 float elapsed,amplitude,time_scale,duration;
 float primary_offset[2],secondary_time,secondary_offset[2],damping,strength;
 uint8_t damping_active,secondary_active;
};
/* 64DC0 consumes the actual camera/Player/contact owners, process tuning,
 * process curve-publication owner and the real process numeric vectors.
 * Native failures retain already committed curve and owner mutations. */
int ssx3_game_view_apply_motion(struct ssx3_game_view_motion *,
  const struct ssx3_game_view_sample *,const struct ssx3_game_view_motion_tuning *,const struct ssx3_game_view_motion_parameters *,
 struct ssx3_game_view_curve_publication *,const float up[4],const float process_vector[4]);
/* Retire only after real process publication and camera consumers end. */
int ssx3_game_view_motion_close(struct ssx3_game_view_motion *,struct ssx3_game_view_curve_publication *);
#endif
