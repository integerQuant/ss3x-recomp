#ifndef SSX3_NATIVE_PLAYER_INITIAL_POSE_H
#define SSX3_NATIVE_PLAYER_INITIAL_POSE_H
#include <stdint.h>
struct ssx3_player_initial_animation;
struct ssx3_player_pose_binding;
struct ssx3_animation_process;
struct ssx3_menu_animation_catalog;
struct ssx3_game_random;
struct ssx3_menu_mesh_scene;
struct ssx3_render_world;
/* Actual two 26910 state-6 pose evaluations and their retained Player values. */
struct ssx3_player_initial_pose {
 float right_foot_relative[8],left_foot_relative[8];
 float head_inverse[4],spine_inverse[4],hips_inverse[4];
 float turned_head_inverse[4],turned_spine_inverse[4],turned_hips_inverse[4];
 int started,failure;
};
int ssx3_player_initial_pose_capture(struct ssx3_player_initial_pose *,
 struct ssx3_player_initial_animation *,const struct ssx3_player_pose_binding *,
 struct ssx3_menu_mesh_scene *,struct ssx3_animation_process *,
 const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,
 uint32_t player_selection_mask,const float identity[8],const float axis[4],
 const struct ssx3_render_world *);
#endif
