#ifndef SSX3_NATIVE_GAMEPLAY_LOADER_H
#define SSX3_NATIVE_GAMEPLAY_LOADER_H
#include "gameplay/gameplay_course.h"
#include "player/player_lifecycle.h"
/* Storage and every supplied process parent must outlive close, including a
 * failed or canceled construction. Calls run on the designated loader actor. */
struct ssx3_gameplay_loader {
 struct ssx3_gameplay_cc990_prefix prefix;
 struct ssx3_gameplay_cc990_roster roster;
 struct ssx3_gameplay_post_menu post_menu;
 struct ssx3_player_lifecycle_inputs parents;
 struct ssx3_player_reset_services reset;
 struct ssx3_animation_runtime *animation;
 struct ssx3_native_game_action_owner *actions;
 const int *priority;
 unsigned stage,closing;
 int error,cleanup_error;
};
int ssx3_gameplay_loader_begin(struct ssx3_gameplay_loader *,
 struct ssx3_native_gameplay_state *,struct ssx3_gameplay_world *,struct ssx3_scene_setting_world *,
 const struct ssx3_player_lifecycle_inputs *,struct ssx3_animation_runtime *,
 struct ssx3_native_game_action_owner *,const int *,const uint32_t[3],const uint32_t[3]);
/* Source retains the exact submitted task through construction or retirement. */
int ssx3_gameplay_loader_bind_worker(struct ssx3_gameplay_loader *,struct ssx3_native_execution_task *);
/* Bounded continuation: ready at the loaded normal roster, before MenuSys.
 * The full constructor still reports ready only at CD2CE. */
int ssx3_gameplay_loader_step_roster(struct ssx3_gameplay_loader *,int *ready);
int ssx3_gameplay_loader_join_roster_worker(struct ssx3_gameplay_loader *);
/* Complete constructor join at CD2CE, after the exact task returns. */
int ssx3_gameplay_loader_join_worker(struct ssx3_gameplay_loader *);
int ssx3_gameplay_loader_step(struct ssx3_gameplay_loader *,int *ready);
/* Source-order destruction; retry retained ownership. Returns cleanup status;
 * the caller retains any constructor error returned by step. */
int ssx3_gameplay_loader_close_continue(struct ssx3_gameplay_loader *,struct ssx3_grid_retirement_outcome *);
int ssx3_gameplay_loader_close(struct ssx3_gameplay_loader *);
#endif
