#ifndef SSX3_NATIVE_PLAYER_BOARD_WAKE_H
#define SSX3_NATIVE_PLAYER_BOARD_WAKE_H
#include <stdint.h>
#include "rendering/commands/strip_producer.h"
#include "physics/world/surface_wake_parameters.h"
/* 13EA20 owns 30 lines and five independent 30-vertex strips. */
struct ssx3_player_wake_line {float offsets[5][3],velocity[3],rate,age;};
struct ssx3_player_board_wake {
 struct ssx3_player_wake_line *lines;
 struct ssx3_native_strip_grid_vertex (*strips)[30];
 float previous[3][4],color[4],track_velocity[5];
 float last_position[4];
 float lifetime,phase,gain,alpha;int32_t tracks,capacity,used,cursor,state;
 uint8_t active,positive_direction;
};
/* The enclosing genuine Player supplies its live +840 index and the real
 * process-owned 3017D0 value. This operation does not fabricate activity. */
int ssx3_player_board_wake_open(struct ssx3_player_board_wake *,int32_t,float,const float zero[4]);
int ssx3_player_board_wake_reset(struct ssx3_player_board_wake *,int32_t,float,const float zero[4]);
/* The actual Player update performs advance, when its source branch requests
 * a new ring entry, and then writes that entry with emit before any draw. */
int ssx3_player_board_wake_advance(struct ssx3_player_board_wake *,float,float,const float effect_color[4]);
struct ssx3_particle_noise;
/* Operation-scoped borrows from the live Player, its Physics owner and its
 * model. The two bone arrays are the actual 64-byte records at model +30
 * and +34; the caller must admit the selected bone before this operation. */
struct ssx3_player_wake_inputs {
 const float *velocity_250, *direction_3d0, *velocity_axis_410;
 const float *bone_matrix_30, *bone_matrix_34;
 const float *motion_260, *motion_278, *motion_284, *motion_2e4;
 const uint8_t *flip_38c;
 const int32_t *physics_state_e60;
 const struct ssx3_surface_wake_parameters *surface;
};
/* Process-owned tuning values from 3017D0..301820. The production owner
 * supplies these values; the wake neither chooses defaults nor owns them. */
struct ssx3_player_wake_tuning {
 float scroll_e4, intensity_e8, intensity_ec, intensity_limit_f0;
 float intensity_scale_f4, carve_threshold_f8, carve_scale_fc;
 float carve_speed_1800, carve_limit_1804, spray_threshold_1808;
 float spray_scale_180c, spray_speed_1810, spray_limit_1814;
 float age_scale_1818, noise_scale_181c, phase_rate_1820;
 const float *zero_vector, *initial_offset, *effect_color;
 const struct ssx3_particle_noise *noise;
};
/* 13EB20: the input and process values are borrowed for this operation. */
int ssx3_player_board_wake_update(struct ssx3_player_board_wake *,
 const struct ssx3_player_wake_inputs *,const struct ssx3_player_wake_tuning *);
/* Inputs are the real process constants and Player-owned vectors, which are
 * distinct from this wake allocation and remain borrowed for the call. */
int ssx3_player_board_wake_emit(struct ssx3_player_board_wake *,const struct ssx3_particle_noise *,
 float noise_gain,const float origin[4],const float initial[4],const float velocity[4],
 const float direction[4],const float position[4],float rate);
/* 13E200 submits the live strip through 1CFE30. disabled is the actual
 * process-owned 378C38 value. texture_selector is the real renderer's
 * +1048 field; both borrows remain live across this operation. */
int ssx3_player_board_wake_draw(struct ssx3_player_board_wake *,struct ssx3_renderer *,
 struct ssx3_command_banks *,const uint32_t *disabled,const int32_t *texture_selector);
void ssx3_player_board_wake_close(struct ssx3_player_board_wake *);
#endif
