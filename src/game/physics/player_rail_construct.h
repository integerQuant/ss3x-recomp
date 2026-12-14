#ifndef SSX3_NATIVE_PLAYER_RAIL_CONSTRUCT_H
#define SSX3_NATIVE_PLAYER_RAIL_CONSTRUCT_H
#include "physics/player_rail_owner.h"
#include <stdint.h>
struct ssx3_grid_dynamic_object_pool;struct ssx3_grid_world;struct ssx3_render_world;struct ssx3_grid_actor_process;
/* 15EAE2 / 15EDD4 provide these actual decoded WScript fields. The first
 * object selector has already been resolved to target by the real caller. */
struct ssx3_player_rail_parameters {
 int32_t node_object[8],node_part[8];
 uint32_t flags,controls[3];
};
int ssx3_player_rail_construct_from_script(struct ssx3_player_rail **out,int *created,
 struct ssx3_grid_world *,struct ssx3_grid_dynamic_object_pool *,struct ssx3_scene_spatial_owner *,struct ssx3_grid_object *target,
 const struct ssx3_player_rail_process *,struct ssx3_grid_actor_process *,const struct ssx3_render_world *,
 enum ssx3_player_rail_class,const struct ssx3_player_rail_parameters *);
#endif
