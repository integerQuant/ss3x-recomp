#ifndef SSX3_NATIVE_SCENE_LIGHT_CACHE_H
#define SSX3_NATIVE_SCENE_LIGHT_CACHE_H
#include "native_mesh_owner.h"
#include <stdint.h>
struct ssx3_scene_light_region;
/* Live 152480 cache: the scene actor owns synchronization and retains the
 * entries, their region owners, and source objects through application. */
struct ssx3_scene_light_cache_entry {
 uint32_t object_handle;
 int32_t last_frame;
 struct ssx3_quadratic_lighting result,base;
 float position[4];
 struct ssx3_scene_light_region *region;
 struct ssx3_scene_light_cache_entry *next,*previous;
};
struct ssx3_scene_light_cache {
 struct ssx3_scene_light_cache_entry entries[32];
 struct ssx3_scene_light_cache_entry *buckets[32];
 uint32_t used;
};
/* Reinitialization must follow the actual scene owner's teardown. Existing
 * coefficient contents are deliberately retained, as in the source. */
void ssx3_scene_light_cache_initialize(struct ssx3_scene_light_cache *,const float initial_position[4]);
/* Native NULL is an actual admission failure if the source's signed oldest
 * scan cannot select an entry. A successful result remains scene-owned. */
struct ssx3_scene_light_cache_entry *ssx3_scene_light_cache_acquire(
 struct ssx3_scene_light_cache *,uint32_t object_handle,int32_t frame,int *is_new);
/* 152480 split at the real base-lighting acquisition, which occurs after
 * region refresh. The scene actor supplies the actual resolved object position
 * only for a new entry or an allowed update. Return -1 on a real missing
 * allocation, 0 when the cached result is reused, 1 when finish is needed. */
struct ssx3_scene_light_regions;
int ssx3_scene_light_cache_prepare(struct ssx3_scene_light_cache_entry *,
 struct ssx3_scene_light_regions *,uint32_t handle,int32_t frame,int is_new,
 int allow_update,const float position[4],int *base_needed);
/* If base_needed was set, base is the genuinely obtained scene lighting;
 * otherwise the source reuses entry->base. The region must still be owned. */
void ssx3_scene_light_cache_finish(struct ssx3_scene_light_cache_entry *,
 int base_needed,const struct ssx3_quadratic_lighting *base);
#endif
