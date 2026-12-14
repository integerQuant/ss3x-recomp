#ifndef SSX3_NATIVE_PLAYER_PHYSICS_H
#define SSX3_NATIVE_PLAYER_PHYSICS_H
#include "physics/air/landing_submode.h"
#include "physics/contacts/mode4_contact.h"
#include "physics/contacts/wall_contact.h"
#include "physics/contacts/wall_submode.h"
#include "player/effects/effects.h"
#include "player/effects/effect_vectors.h"
#include <stdint.h>
struct ssx3_player;
struct ssx3_renderer;struct ssx3_player_effects_process;
struct ssx3_player_ground_physics {
 float value; /* Ground+00 phase, initialized by 429F0 and advanced by 43D00. */
 float material_min,material_max;
 uint8_t flag;
 uint32_t entered_tick,previous_tick;
};
/* The 31130 owner is embedded in the real Player allocation. It owns these
 * actual visual subowners and the two mode values read by 21730/31Bxx.
 * Remaining embedded state owners and transitions are still under conversion;
 * this definition alone does not publish a constructed Player. */
struct ssx3_player_rotation_pose {
 int32_t phase,selection,state,trick_phase;
 float angle_goal[2],angle_history[2],angle_current[2],angle_offset[2],phase_value[2];
 float rate[2],axis_blend;uint8_t flag;
 float hold_time[2],next_time,neutral_hold_time;
};
struct ssx3_player_physics {
 struct ssx3_player_effects effects;
 struct ssx3_player_effect_vectors effect_vectors;
 int32_t mode,submode;
 /*39250/39310/399D0: actual submode-six launch/pump state. */
 struct {int32_t selection_state;float elapsed,low,high,current;} animation_state;
 /*36890 clears this distinct embedded submode1 owner. */
 struct {int32_t phase;float first,second,third;uint8_t flag;} ground_lean;
 /*48610: board body lives in Player.motion, with these real entry cells. */
 struct {int32_t state;uint8_t flag;float previous_position[4],initial_position[4],impulse[4],angular_impulse[4],release_angular_velocity[4];} board;
 /*3FD70: actual submode8 entry pose snapshots and mutable state. */
 struct {int32_t phase;float hips[8],board[8],snapshot_progress_50,impact_velocity_60[4],value_70;uint8_t flag_54;} bailout;
 struct ssx3_player_landing_submode landing;
 struct {int32_t phase,index;} special_trick; /*Physics+3B0,3F380/3F4F0. */
 struct ssx3_player_mode4_contact mode4_contact; /*Actual Physics+D0 owner. */
 struct ssx3_player_wall_contact wall_contact; /*45D10/45C90,Physics+130. */
 struct ssx3_player_wall_submode wall_submode; /*39AA0/39C60,Physics+390. */
 int32_t contact_recovery_phase; /*38E40, distinct embedded submode10 state. */
 struct {float phase;uint8_t triggered;} recovery; /*3BCC0 /3BDE0, Physics+370. */
 struct ssx3_player_ground_physics ground;
 struct {float angle,magnitude;uint8_t active,phase;int32_t index;} special_motion;
 uint8_t contact_mode_from_five;
 /*3C810/3CAB0: actual embedded submode5 pose state. Its producers are
  * native Physics entry/update operations, never Player-relative offsets. */
 struct ssx3_player_rotation_pose rotation_pose;
 unsigned construction_started,constructed;
 int input_failure; /* A failed packet consumer must not read/record it again. */
};
/*31130(0) after the real common Player constructor;19510 retires these
 * actual effects and then49200's Board before common20B10 resources. */
int ssx3_player_physics_construct(struct ssx3_player *,struct ssx3_renderer *,const struct ssx3_player_effects_process *);
int ssx3_player_physics_close(struct ssx3_player *);
struct ssx3_surface_properties_cache;struct ssx3_player_manager;
void ssx3_player_physics_enter_submode_zero(struct ssx3_player *);
int ssx3_player_ground_physics_enter(struct ssx3_player *,const struct ssx3_surface_properties_cache *,
 const struct ssx3_player_manager *,const float *min_factor);
int ssx3_player_ground_physics_exit(struct ssx3_player *,const struct ssx3_player_manager *);
/* Call at their respective real 31130 points, around the actual embedded
 * effect constructors; neither operation publishes Player readiness. */
void ssx3_player_physics_begin_construct(struct ssx3_player_physics *);
void ssx3_player_physics_finish_construct(struct ssx3_player_physics *);
/* 21730 reads the live mode of the Player's embedded 31130 owner. */
int32_t ssx3_player_physics_mode(const struct ssx3_player_physics *);
#endif
