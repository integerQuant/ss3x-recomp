#ifndef SSX3_NATIVE_PLAYER_LOAD_PREFIX_H
#define SSX3_NATIVE_PLAYER_LOAD_PREFIX_H
#include "player/animation/initial_animation.h"
#include "player/animation/initial_pose.h"
#include "player/animation/pose_binding.h"
#include <stdint.h>
struct ssx3_player;
struct ssx3_player_motion;
struct ssx3_player_shadow;
struct ssx3_player_nearby_query;
struct ssx3_character_process;
struct ssx3_game_mode_selection;
struct ssx3_animation_process;
struct ssx3_menu_animation_catalog;
struct ssx3_game_random;
struct ssx3_menu_mesh_scene;
struct ssx3_render_world;
struct ssx3_scene_light;
/* State-6 prefix only. It owns actual RiderAnim and outputs; the real Player
 * owns every other argument. Later 264E0/physics is still required for Player
 * load completion, so this type does not expose a Player-ready result. */
struct ssx3_player_load_prefix {
 struct ssx3_player_pose_binding binding;
 struct ssx3_player_initial_animation animation;
 struct ssx3_player_initial_pose pose;
 const struct ssx3_scene_light *lights[8];
 float service_scale;
 uint32_t character_mask;
 int started,failure;
};
int ssx3_player_load_prepare_prefix(struct ssx3_player_load_prefix *,struct ssx3_player *,
 struct ssx3_player_motion *,float center_480[4],struct ssx3_player_shadow *,
 struct ssx3_player_nearby_query *,struct ssx3_menu_mesh_scene *,
 const struct ssx3_character_process *,const struct ssx3_game_mode_selection *,unsigned player,
 struct ssx3_animation_process *,const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,
 const float identity[8],const float axis[4],const float axis210[4],const float axis220[4],
 const float axis230[4],const struct ssx3_render_world *);
void ssx3_player_load_prefix_close(struct ssx3_player_load_prefix *);
#endif
