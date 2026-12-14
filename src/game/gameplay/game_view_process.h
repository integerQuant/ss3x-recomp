#ifndef SSX3_NATIVE_GAME_VIEW_PROCESS_H
#define SSX3_NATIVE_GAME_VIEW_PROCESS_H
#include "gameplay/game_view_motion.h"
#include "gameplay/game_view_adjust.h"
#include "gameplay/game_view_recovery.h"
/*609E0/60A90/60D60 share calculation code, not their mutable class data.
 * Keys and common heading/mode5 settings remain shared process producers. */
enum ssx3_chase_path {SSX3_CHASE_STANDARD,SSX3_CHASE_COMPASS,SSX3_CHASE_LOOK_BACK};
struct ssx3_game_view_chase_tuning {
 enum ssx3_chase_path path;
 float side_offset,target_shift;
 struct ssx3_game_view_distance_tuning distance;
 struct ssx3_game_view_height_tuning height;
 struct ssx3_game_view_fov_tuning fov;
 struct ssx3_game_view_target_height_tuning target_height;
 float initial_height;
 float reset_direction_scale,reset_up_scale;
 float recovery_return,motion_distance;
 float flag_lateral,flag_axial,flag_vertical;
 float pitch_rising,pitch_falling;
 struct ssx3_game_view_motion_parameters motion;
};
struct ssx3_game_view_mode42_tuning {
 struct ssx3_game_view_velocity_tuning velocity;
 float pose_first,pose_second,pose_rising,pose_falling;
 float reset_direction,reset_up,distance_floor;
 float position_blend,distance,direction_blend,target_height,near_distance,far_distance,target_blend,fov;
};
/* Real mutable process camera tuning, not a serialized memory image. */
struct ssx3_game_view_process {
 struct ssx3_game_view_mode42_tuning mode42;
 struct {struct ssx3_game_view_velocity_tuning velocity;float pose_first,pose_second,reset_direction,reset_up,initial_height,pose_rising,pose_falling,line_offset,target_height,maximum_distance,fov;} authored_line;
 struct {struct ssx3_game_view_velocity_tuning velocity;float minimum_distance,maximum_distance,initial_distance,angular_rate,zoom_rate,orbit_height,orbit_distance,raised_target;float yaw,pitch,distance;uint8_t distance_initialized;} replay_camera;
 struct {struct ssx3_game_view_velocity_tuning velocity;float target_height,eye_height,eye_distance,orbit_amplitude,blend_divisor;} finish44;
 int32_t frame_stack[8],frame_stack_index; /*33A528/33A54C*/
 uint32_t frame_flag_table[13]; /*2FC53C, mutable process data*/
 uint32_t frame_flags; /*33A548, original process BSS; bit0 freezes controller updates. */
 struct ssx3_game_view_shake_tuning {float period,width,strength,distance;uint8_t scale_distance;} shake[5];
 struct ssx3_game_view_velocity_tuning velocity;
 struct ssx3_game_view_heading_tuning heading;
 struct ssx3_game_view_mode5_tuning mode5;
 struct ssx3_game_view_motion_tuning motion;
 struct ssx3_game_view_chase_tuning close_chase,default_chase,far_chase;
 struct ssx3_game_view_chase_tuning mid_chase,compass_chase,look_back_chase;
 struct {float target_height,eye_height,zoom,span;} idle;
 struct {float target_height,range,near_limit,far_limit,far_retention,near_retention;} lazy;
 struct {float height,distance,rate,target_height;} matrix_orbit;
 float look_back_extension;
 float recovery_keys[7];
 float filter_p,filter_i,filter_d;
 float height_smoothing,motion_retention,flag_retention;
 float transition_threshold,transition_enter,transition_exit;
 float pitch_first,pitch_second;
 int32_t preferred_camera[2]; /* 66C90 initializes both live selections. */
 float initial_field_of_view; /*2FC574, read byCA500. */
 struct ssx3_game_view_curve_publication motion_publication;
 struct ssx3_game_view_recovery_publication recovery_publication;
};
/* Process construction copies authenticated initialized data and BSS once.
 * The native process owns and can mutate the resulting live fields. */
void ssx3_game_view_process_construct(struct ssx3_game_view_process *);
#endif
