#ifndef SSX3_NATIVE_WORLD_PATCH_CONTACT_H
#define SSX3_NATIVE_WORLD_PATCH_CONTACT_H
#include <stddef.h>
struct ssx3_world_surface_entry;struct ssx3_player_collision_body;struct ssx3_scene_spatial_box;
struct ssx3_world_surface_cache;struct ssx3_renderer_grid_patch;struct ssx3_world_contact;
struct ssx3_player_intersect_hint;
int ssx3_world_patch_board_contact(struct ssx3_world_surface_entry *,const struct ssx3_player_collision_body *,const struct ssx3_scene_spatial_box *,float[4],float[4],float *,float[2],int *);
int ssx3_world_patch_collect(struct ssx3_world_surface_cache *,struct ssx3_renderer_grid_patch *,const struct ssx3_player_collision_body *,const struct ssx3_scene_spatial_box *,const float[4],struct ssx3_world_contact *,size_t,size_t *);
/* 1FACB0 sphere query with its actual coarse/fine mode, optional directional
 * gate and Player-owned cached triangle hint. */
int ssx3_world_patch_collect_sphere(struct ssx3_world_surface_cache *,struct ssx3_renderer_grid_patch *,const struct ssx3_player_collision_body *,const struct ssx3_scene_spatial_box *,const float[4],int,const float *,struct ssx3_player_intersect_hint *,struct ssx3_world_contact *,size_t,size_t *);
struct ssx3_player_placement_shape;
/*1FACB0's persistent triangle hint. The Source actor links this weak cache
 * to the actual patch; retirement invalidates it before freeing the patch. */
struct ssx3_world_placement_hint {
 struct ssx3_renderer_grid_patch *patch;
 struct ssx3_world_placement_hint *next,**previous;
 unsigned u,v,triangle;
 int kind;
};
void ssx3_world_placement_hint_clear(struct ssx3_world_placement_hint *);
void ssx3_world_placement_hints_clear_patch(struct ssx3_renderer_grid_patch *);
int ssx3_world_patch_placement_collect(struct ssx3_world_surface_cache *,struct ssx3_renderer_grid_patch *,const struct ssx3_player_placement_shape *,const struct ssx3_scene_spatial_box *,const float[4],struct ssx3_world_contact *,size_t,size_t *);
int ssx3_world_patch_placement_collect_player_hint(struct ssx3_world_surface_cache *,struct ssx3_renderer_grid_patch *,const struct ssx3_player_placement_shape *,const struct ssx3_scene_spatial_box *,const float[4],struct ssx3_world_contact *,size_t,size_t *,struct ssx3_player_intersect_hint *);
int ssx3_world_patch_placement_collect_hint(struct ssx3_world_surface_cache *,struct ssx3_renderer_grid_patch *,const struct ssx3_player_placement_shape *,const struct ssx3_scene_spatial_box *,const float[4],struct ssx3_world_contact *,size_t,size_t *,struct ssx3_world_placement_hint *);
#endif
