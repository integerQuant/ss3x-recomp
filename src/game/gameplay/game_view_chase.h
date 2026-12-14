#ifndef SSX3_NATIVE_GAME_VIEW_CHASE_H
#define SSX3_NATIVE_GAME_VIEW_CHASE_H
#include "gameplay/game_view_process.h"
#include "gameplay/game_view_pose.h"
#include "services/game_camera.h"
struct ssx3_render_world;
struct ssx3_player;
/* The 60A90 camera and its actual stateful 60B00 calculations. The allocating
 * native owner zero-initializes this storage before its first construction. */
struct ssx3_game_view_chase {
 struct ssx3_game_view_calculation calculation;
 struct ssx3_game_view_position position;
 struct ssx3_game_view_motion motion;
 struct ssx3_game_view_recovery recovery;
 struct ssx3_game_view_adjust adjust;
 struct ssx3_game_view_pose pose;
 struct ssx3_game_view_shake {float period[6],current[6],previous[6],elapsed[6],fade;uint8_t active;} shake;
 struct ssx3_native_game_camera camera;
 struct ssx3_game_view_process *process;
 const struct ssx3_game_view_chase_tuning *tuning; /* Real process-owned class settings. */
 const struct ssx3_render_world *world;
 const float *refinement,*half;
 unsigned constructed;
};
int ssx3_game_view_chase_construct(struct ssx3_game_view_chase *,struct ssx3_player *,
 struct ssx3_game_view_process *,const struct ssx3_render_world *,const float refinement[4],const float half[4]);
int ssx3_game_view_chase_update(struct ssx3_game_view_chase *,uint32_t player_manager_tick);
/*62140: fallback reset, actual calculation and66C30 pose operation. */
int ssx3_game_view_chase_frame(struct ssx3_game_view_chase *,uint32_t tick,int secondary);
/* 60D20: declines an identity mismatch and executes 63DD0/62570 in order. */
int ssx3_game_view_base_reset_state(struct ssx3_game_view_chase *,int32_t,float initial_height);
void ssx3_game_view_base_reset_heading(struct ssx3_game_view_chase *,float,float);
int ssx3_game_view_chase_reset(struct ssx3_game_view_chase *,int32_t identity,uint32_t player_manager_tick);
int ssx3_game_view_chase_close(struct ssx3_game_view_chase *);
#endif
