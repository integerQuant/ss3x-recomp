#ifndef SSX3_NATIVE_PLAYER_WORLD_QUERY_H
#define SSX3_NATIVE_PLAYER_WORLD_QUERY_H
#include "physics/world/world_contact.h"
#include "scene/spatial/spatial_query.h"
#include "physics/contacts/collision.h"
struct ssx3_grid_collision_actor;
struct ssx3_player_placement_shape;
struct ssx3_player_collision_body;
struct ssx3_world_surface_cache;
struct ssx3_grid_object;
struct ssx3_player_world_query {
 struct ssx3_world_placement_hint *placement_hint;
 struct ssx3_grid_collision_actor *collision_actor;
 const struct ssx3_player_collision_body *body;
 const struct ssx3_player_placement_shape *placement;
 struct ssx3_scene_spatial_box bounds;
 float center[4];
 struct ssx3_world_surface_cache *surfaces;
 const float *zero,*zero_direction;
 const float *direction_gate; /* Source query+15/+20; NULL means disabled. */
 /* 1F0320 admits 64; 1F0750 admits 128 records. */
 struct ssx3_world_contact records[128];
 size_t capacity;
 /* 1ED050's actual selector: 0 accepts all, 1 accepts -1 surface,
  * 2 accepts non--1 surface. The ordinary World traversal uses 1 or 2. */
 unsigned object_filter;
 size_t count;
};
int ssx3_player_world_actor_query_initialize(struct ssx3_player_world_query *,struct ssx3_grid_collision_actor *,struct ssx3_world_surface_cache *,const float[4]);
int ssx3_world_object_collect(struct ssx3_player_world_query *,struct ssx3_grid_object *);
int ssx3_player_collision_bounds(const struct ssx3_player_collision_body *,struct ssx3_scene_spatial_box *);
int ssx3_player_world_query_initialize(struct ssx3_player_world_query *,const struct ssx3_player_collision_body *,struct ssx3_world_surface_cache *,const float[4],const float[4]);
void ssx3_player_world_transform_body(struct ssx3_player_collision_body *,const struct ssx3_player_collision_body *,const float[16],float);
int ssx3_player_world_body_overlaps_box(const struct ssx3_player_collision_body *,const float[3],const float[3]);
int ssx3_player_world_query_roots(struct ssx3_player_world_query *,const struct ssx3_scene_spatial_root[8]);
#endif
