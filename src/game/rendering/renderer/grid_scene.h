#ifndef SSX3_NATIVE_RENDERER_GRID_SCENE_H
#define SSX3_NATIVE_RENDERER_GRID_SCENE_H
#include "rendering/renderer/grid_cache.h"
#include "scene/assets/world_resource_slots.h"

/* Kind 26 owns the live vectors read by 1B86C0. The decoded category owner
 * keeps the backing live through cache generation and actual Source readers. */
struct ssx3_renderer_grid_normals {
 float (*vectors)[3];
 size_t count;
 size_t references;
};
int ssx3_renderer_grid_normals_retain(struct ssx3_renderer_grid_normals *);
void ssx3_renderer_grid_normals_release(struct ssx3_renderer_grid_normals **);
/* This is the live category array owned by the 1A4640 scene actor. The
 * caller passes the real owner and joins its lifetime with the Source actor. */
struct ssx3_renderer_grid_scene {
 struct ssx3_world_resource_collection *const *categories;
 size_t category_count;
};
/* Real world collection roles used by 1B8220/1B8B90. Kind 1 is the decoded
 * grid patch; kind 26 slot 0 supplies the optional current normal table. */
int ssx3_renderer_grid_scene_open_category(struct ssx3_renderer_grid_cache *,unsigned,
 const struct ssx3_world_resource_collection *);
struct ssx3_renderer_grid_cache_entry *ssx3_renderer_grid_scene_resolve(
 struct ssx3_renderer_grid_cache *,const struct ssx3_world_resource_collection *,
 uint32_t key,const int16_t texture_selector[3]);
/* 1B83F0 consumes the live queue and real scene categories. Renderer command
 * banks and this cache remain alive through all queued CPU readers. */
int ssx3_renderer_grid_scene_submit(struct ssx3_renderer_grid_cache *,
 struct ssx3_renderer_grid_scene *,struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
