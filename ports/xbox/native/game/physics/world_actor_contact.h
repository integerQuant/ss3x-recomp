#ifndef SSX3_NATIVE_WORLD_ACTOR_CONTACT_H
#define SSX3_NATIVE_WORLD_ACTOR_CONTACT_H
#include <stddef.h>
struct ssx3_grid_collision_actor;struct ssx3_world_contact;struct ssx3_scene_spatial_box;
struct ssx3_world_placement_hint;
struct ssx3_world_surface_cache;struct ssx3_renderer_grid_patch;
int ssx3_world_actor_bounds(const struct ssx3_grid_collision_actor *,struct ssx3_scene_spatial_box *);
int ssx3_world_actor_overlaps_box(const struct ssx3_grid_collision_actor *,const float[3],const float[3]);
int ssx3_world_actor_triangle(struct ssx3_grid_collision_actor *,const float[4],const float[4],const float[4],const float[4],int,const float[4],struct ssx3_world_contact *,int *);
int ssx3_world_actor_box(struct ssx3_grid_collision_actor *,const float[3],const float[3],const float[4],struct ssx3_world_contact *,int *);
int ssx3_world_actor_pair(struct ssx3_grid_collision_actor *,struct ssx3_grid_collision_actor *,const float[4],struct ssx3_world_contact *,int *);
int ssx3_world_patch_actor_collect(struct ssx3_world_surface_cache *,struct ssx3_renderer_grid_patch *,struct ssx3_grid_collision_actor *,const struct ssx3_scene_spatial_box *,const float[4],struct ssx3_world_contact *,size_t,size_t *,struct ssx3_world_placement_hint *);
#endif
