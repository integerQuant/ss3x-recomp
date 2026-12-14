#ifndef SSX3_NATIVE_PLAYER_PROCESS_H
#define SSX3_NATIVE_PLAYER_PROCESS_H
#include <stdint.h>
#include <stddef.h>
#include "physics/triggers/course_trigger.h"
/* Actual mutable process cells, initialized once rather than cached at a
 * Player or reset. Native producers update these same typed fields. */
struct ssx3_player_computer;struct ssx3_replay_input_record;
typedef int (*ssx3_player_computer_input_stage)(struct ssx3_player_computer *,struct ssx3_replay_input_record *);
struct ssx3_player_balance_curve {float point[4][2];};
struct ssx3_player_process {
 uint32_t wake_disabled_378c38,trail_disabled_378c28;
 uint32_t draw_parameter_315ca0;float shadow_padding_30a458;
 float computer_brake_threshold_2ef768; /* 15C50 mutable data cell */
 float computer_steering_tuning[13]; /* 2EF76C..2EF79C */
 float computer_action_probability_315c40,computer_special_probability_315c44; /* process BSS, initial zero */
 float computer_tuning[82]; /* 2EF7A0..2EF8E4: live process cells. */
 ssx3_player_computer_input_stage computer_stages[4]; /* 315C48/54/60/6C, initialized 21D280. */
 ssx3_player_computer_input_stage computer_initial_input_stage; /* 21D280 -> 315C54. */
 unsigned computer_tuning_prepared;
 float impact_zero_direction[4]; /* 224F50 initializes distinct 37E140. */
 float impact_mode1_side_limit,impact_mode1_forward_limit; /* 2EF900/904. */
 float impact_side_limit,impact_forward_limit,impact_speed_limit; /* 2EF8F8/FC,2EF910. */
 float bailout_rate_decay,bailout_rate_boost[3]; /*2F0454..460. */
 uint32_t trigger_box_basis_flags;float trigger_box_basis[3][4]; /* 339690 and 339660..680, BSS. */
 struct ssx3_player_course_trigger course_triggers; /* 3395F8; opened by CC990. */
 float placement_radius,special_lift,contact_extent,ground_min_factor;
 float script_listener_range;
 float wipeout_sound_curve[10],wipeout_sound_range[2]; /*2FFD70/2FFF34/38. */
 float surface_sound_tuning_2ffe7c[14],surface_sound_pitch_343338;
 float ground_sound_tuning_2ffda8[15]; /* mutable Source .data, 1103B0 */
 float surface_sound_alternate_2ffeb4[2][15]; /* 1106B0/1108B0 */
 float edge_sound_alternate_2ffe18[25]; /* 110CE0/110ED0 */
 float edge_sound_tuning_2ffde4[13],edge_sound_pitch_343330[2]; /* mutable Source process data/BSS */
 float peer_sound_curve[10],peer_sound_listener_range; /*2FFD20/2FFD9C. */
 float rider_nonhuman_sound_range; /* mutable 2FFDA0; 115C60 Computer branch */
 float crash_sound_listener_range; /*2FFD98. */
 float contact_speech_minimum_depth; /*2FFF30,119880. */
 float start_input_level,start_response,start_minimum_step,start_pump_gain,start_speed;
 float control_camera_rate,control_bend_rate;
 float control_steer_rate,control_steer_limit,control_steer_speed,control_steer_surface;
 float control_29c_rate,control_29c_limit,control_boost_drain;
 float lean_exit_rate; /*2F021C, read by36BB0. */
 /*37380/36A00: real mutable process curves and timing cells. The two
  * initialized bindings have no text writers; their backing stays native. */
 struct ssx3_player_balance_curve lean_balance_curve[2];
 /*2F0480..04B0: thirteen distinct mutable pointer cells and target curves. */
 struct ssx3_player_balance_curve ground_curve_storage[13];
 struct ssx3_player_balance_curve *ground_curve_cells[13];
 float ground_tuning_04bc[15],ground_tuning_05b8[17]; /* 2F04BC..04F4, 2F05B8..05F8. */
 float ground_steer_denominator; /* 2F0538; distinct from both adjacent curves. */
 float lean_balance_ramp_seconds,lean_balance_curve_seconds,lean_balance_bailout_seconds;
 float player_impact_weight_scale,player_impact_special_scale; /* 2EF8CC/2EF908. */
 float player_impact_minimum,player_impact_bailout; /* 2EF8F0/F4. */
 float proximity_reset_limits[2]; /*2EF754/58,14400. */
 float nearby_reaction_distance,nearby_look_distance; /*2EF948/94C. */
 float score_gain_multiplier; /*2EF968, read afresh by2F040. */
 float air_rotation_minimum,air_rotation_animation_multiplier,air_rotation_exit_multiplier;
 /* Shared mutable 1F1C0 and 3D650 process cells; 2F0400 is retained in
  * the existing render-world owner, and 2F0414/20/24 in fields above. */
 float trick_score_base,trick_score_stat_multiplier;
 float air_tuning_3f8,air_tuning_3fc,air_tuning_404,air_tuning_408;
 float air_tuning_40c,air_tuning_410,air_tuning_418,air_tuning_41c;
 float air_tuning_428,air_tuning_42c,air_tuning_430,air_tuning_434;
 float air_tuning_438,air_tuning_43c,air_tuning_440,air_tuning_444,air_tuning_448;
 /*2EF934..944/958..960:2CD00 launch strength, wall loss and ground-time gain. */
 unsigned int bailout_recovery_selector; /*2F0450,40150. */
 unsigned int bailout_selector; /*2EF964, actual mutable packed clip selector. */
 uint32_t air_collision_selector; /*2F0464, 41D80. */
 uint32_t ground_collision_selector; /*2F04B4, 45880. */
 float air_landing_thresholds[2]; /*2F046C/2F0470, 41940/419B0. */
 float air_landing_alignment,air_landing_stat_scale; /* 2F0474/2F0478, 41D80. */
 float air_landing_speed_reduction; /* 315E4C, zero-initialized BSS. */
 float external_impulse_extent; /*2EF8BC, 23DA0. */
 float sine_table[640]; /*378C80, with 378E80 alias at lane128. */
 float mode4_tuning[6]; /*2F0628..063C, 46E10. */
 float mode4_gravity[4]; unsigned mode4_gravity_flags; /*315E60/315E70, lazy 46E10 owner. */
 float danger_surface_blend,danger_surface_degrees; /*2EF8D4/D8:25FF0/1F720*/
 float focus_reach[4];
 float effect_decay_one,effect_decay_two; /*2EF8C4/C0:217D0*/
 float board_contact_extent; /*2F0640,48610. */
 uint32_t jump_animation[9][5]; /*2F0278, actual mutable orientation/class table. */
 uint32_t jump_release_animation[9][5]; /*2F0330,3AD00 release. */
 float jump_orientation_rate[2]; /*2F03E4/E8: normal and nonzero reset class. */
 float submode11_exit_step; /*2F0244, mutable39B40 step. */
 float special_trick_return_rate; /*2F044C,3F4F0. */
 float landing_transition_step; /*2F03EC, mutable3B2C0/3B300 step. */
 float contact_recovery_return_rate; /*2F0228,38EF0. */
 float contact_recovery_speed; /*2F022C, actual mutable38E40 threshold. */
 float recovery_track_ahead,recovery_lift[2]; /*2F01AC,2F03F0/F4. */
 float ground_animation_rate; /*2F0224,38690's live channel return step. */
 float air_input_rate[3]; /*2F026C/70/74,3A4A0. */
 float trick_animation_return_rate; /*Distinct2F0220,383E0. */
 float wall_exit_tuning[10],wall_exit_vertical[2],wall_flight_speed;
 /*2F0600..624,315E50/54(BSS),2F05FC;46220/46660. */
 float wall_high_speed; /*2F0268,39AA0. */
 float wall_balance[7]; /*2F0248..260,39D80's shared mutable curves. */
 float wall_probe_distance; /*2EF90C,29660. */
 float jump_charge; /*2F01CC, mutable37B30 launch charge. */
 float jump_minimum,jump_maximum,jump_speed,jump_fixed,jump_wall_retention;
 float jump_ground_full_seconds,jump_ground_low_seconds,jump_ground_minimum;
 /*315D88: shared mutable36550 coefficients, not a per-Player snapshot.
  * BSS is zero until the distinct36520/36420 initializer actually runs. */
 float speed_table[2][3][4][2];
};
int ssx3_player_computer_tuning_initialize(struct ssx3_player_process *);
int ssx3_player_computer_tuning_decode(struct ssx3_player_process *,const void *,size_t);
void ssx3_player_process_construct(struct ssx3_player_process *);
/*224830 ->1B1FE0, under the already-initialized native FP policy. */
int ssx3_player_process_initialize_sine(struct ssx3_player_process *);
/*36520 ->36420. Kept distinct: no enclosing production caller is established. */
void ssx3_player_speed_table_initialize(struct ssx3_player_process *);
#endif
