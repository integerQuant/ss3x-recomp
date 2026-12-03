#ifndef SSX3_NATIVE_PLAYER_TRANSITION_H
#define SSX3_NATIVE_PLAYER_TRANSITION_H
/* Source 36A00 uses four (x,y) pairs, shared by lean and surface rows. */
double ssx3_player_curve4_evaluate(const float [4][2],float);
float ssx3_player_curve4_sample(const float [4][2],float);
struct ssx3_player;struct ssx3_player_reset_services;
struct ssx3_replay_input_record;
int ssx3_player_transition_initial_course(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_transition_initial_special(struct ssx3_player *,const struct ssx3_player_reset_services *);
/*31B00/31B30: exit, publish new value, then enter with the old value.
 * Unsupported effectful owners retain their native refusal. */
int ssx3_player_physics_change_mode(struct ssx3_player *,const struct ssx3_player_reset_services *,int);
int ssx3_player_physics_change_submode(struct ssx3_player *,const struct ssx3_player_reset_services *,int);
/*38670 ->2E370 within38690. The enclosing caller must run its earlier
 * grounded branches first; this operation does not read or admit a packet. */
int ssx3_player_ground_lean(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_replay_input_record *,int *taken);
/*2E370 is shared with the landing packet consumer. */
int ssx3_player_ground_lean_axis(struct ssx3_player *,const struct ssx3_player_reset_services *,float,int *taken);
/*2DD80: actual due reaction selection/Sound and pending-state consumption. */
int ssx3_player_update_reaction(struct ssx3_player *,const struct ssx3_player_reset_services *);
/*36F90: complete phase-zero operation after381B0's preceding consumers.
 * This does not admit381B0, consume Replay, or implement phases1..3. */
int ssx3_player_ground_lean_begin(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_replay_input_record *);
/*368C0: reverse the live lean and select its authored recovery clip. */
int ssx3_player_ground_lean_reverse(struct ssx3_player *,const struct ssx3_player_reset_services *,int *taken);
/*37790 and380F0's tail, after its earlier collision/trick/balance owners.
 * taken means the real phase3/return-clip transition, not score completion. */
int ssx3_player_ground_lean_release(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_replay_input_record *,int *taken);
/*371B0's active-return branch. waiting includes its no-input decline;
 * !waiting requires the distinct scoring/Physics finish, still unadmitted. */
int ssx3_player_ground_lean_resume(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_replay_input_record *,int *waiting,int *resumed);
/*37B30: real release, launch, Physics1/submode5 and115390 Sound. The
 * enclosing ground dispatcher remains separately admitted. */
int ssx3_player_ground_lean_jump(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_replay_input_record *,int *taken);
/*37C50 with378E0/379A0/36C10: complete lean steering/turn suboperation,
 * after380F0's earlier owners. Does not admit381B0 or consume Replay. */
int ssx3_player_ground_lean_steer(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_replay_input_record *,int *taken);
/*3A9B0 and2E430/3ACD0: orientation-table selection and button entry. */
#include <stdint.h>
int ssx3_player_select_orientation_animation(struct ssx3_player *,const struct ssx3_player_reset_services *,const uint32_t table[9][5]);
int ssx3_player_jump_buttons(struct ssx3_player *,const struct ssx3_player_reset_services *,uint8_t,uint8_t,int *taken);
/*2DFE0: actual proximity-driven full-upper/neck animation consumer. */
int ssx3_player_update_nearby_reaction(struct ssx3_player *,const struct ssx3_player_reset_services *);
/*371B0: return clip re-entry or actual scoring/posture/Physics finish. */
int ssx3_player_ground_lean_return(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_replay_input_record *);
/*2DA60/380A0/380F0: connected posture, scoring-end and active-lean calls. */
int ssx3_player_finish_posture(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_ground_lean_end(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_ground_lean_active(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_replay_input_record *);
/*2C5C0 ->38E40: actual elapsed-contact transition and Rider reset. */
int ssx3_player_contact_recovery(struct ssx3_player *,const struct ssx3_player_reset_services *,int *taken);
/*36D30: real airborne handoff from the ground-lean owner. */
int ssx3_player_ground_lean_air(struct ssx3_player *,const struct ssx3_player_reset_services *,int *taken);
/*37380 with36A00, real117AB0 warning and complete2F5B0 bailout.
 * This operation does not admit380F0/381B0 or read a Replay packet. */
int ssx3_player_ground_lean_balance(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_replay_input_record *,int *taken);
/* 48770: publish the actual board pose override and retained impulses. */
void ssx3_player_board_override(struct ssx3_player *,const float impulse[4],
 const float angular_impulse[4],const float transform[8]);
/* 48840: retain release angular velocity and configure real Player motion. */
int ssx3_player_board_release(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const float velocity[4],const float angular_velocity[4]);
struct ssx3_player_rotation_pose;
/* 3BFC0: update the existing Physics rotation goals and offsets. */
void ssx3_player_rotation_install_goals(struct ssx3_player_rotation_pose *,float first,float second);
#endif
