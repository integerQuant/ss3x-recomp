#ifndef SSX3_NATIVE_PLAYER_GROUND_PROBE_H
#define SSX3_NATIVE_PLAYER_GROUND_PROBE_H
#include <stdint.h>
struct ssx3_player_nearby_query;
struct ssx3_render_world;
struct ssx3_grid_path;
struct ssx3_grid_object;
struct ssx3_grid_path_node;
#include "physics/ground/ground_contact.h"
#include "physics/routes/route_nearest.h"
int ssx3_player_nearby_nearest_ground(const struct ssx3_player_nearby_query *,
 const struct ssx3_render_world *,const float center[4],float radius,unsigned filter,
 struct ssx3_player_ground_contact *,int *found);
/* 29BC0: pose is the selected Player model's live transform; translation
 * is Player+990, blend is Player+2CC, and stance is Player+398. */
int ssx3_player_ground_validate(const struct ssx3_player_nearby_query *,
 const struct ssx3_render_world *,const float pose[8],const float translation[4],float blend,int stance,
 const struct ssx3_player_ground_contact *,int *accepted);
struct ssx3_player;
struct ssx3_menu_mesh_scene;
struct ssx3_menu_animation_owner;
struct ssx3_animation_process;
int ssx3_player_ground_probe(struct ssx3_player *,const struct ssx3_menu_mesh_scene *,
 const struct ssx3_render_world *,const struct ssx3_menu_animation_owner *,const struct ssx3_animation_process *,
 struct ssx3_player_ground_contact *,int *found);

#endif
