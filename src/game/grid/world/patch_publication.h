#ifndef SSX3_NATIVE_GRID_PATCH_PUBLICATION_H
#define SSX3_NATIVE_GRID_PATCH_PUBLICATION_H
#include <stddef.h>
#include <stdint.h>
#include "rendering/renderer/grid_cache.h"
#include "scene/lighting/region.h"
#include "scene/assets/world_resource_slots.h"
#include "rendering/renderer/grid_scene.h"
/* The Source actor owns the pending resource claim and the shared spatial
 * owner. On failure *patch remains owned by the caller, including a real
 * inserted node if publication itself cannot be completed. */
int ssx3_grid_patch_publish(struct ssx3_world_resource_pending *,
 struct ssx3_scene_spatial_owner *,struct ssx3_renderer_grid_patch **,
 const void *,size_t,uint16_t);
/* The actual 1A4950 last-use result is passed here once. Removal precedes
 * dropping the actor's patch reference; existing queued users keep theirs. */
int ssx3_grid_patch_retire(struct ssx3_scene_spatial_owner *,
 struct ssx3_renderer_grid_patch **);
/* One actual Source load operation owns its in-progress native decode and
 * pending 1A4EC0 claim until publication or failure cleanup. */
struct ssx3_grid_patch_load {struct ssx3_world_resource_pending pending;
 struct ssx3_renderer_grid_patch *patch;};
int ssx3_grid_patch_load(struct ssx3_grid_patch_load *,struct ssx3_world_resource_collection *,
 struct ssx3_world_resource_uses *,struct ssx3_scene_spatial_owner *,uint32_t,
 const void *,size_t,uint16_t);
/* Dispose a failed native load only after its actual partial tree insertion
 * has been removed. The operation remains owned on any cleanup failure. */
int ssx3_grid_patch_load_close(struct ssx3_grid_patch_load *,struct ssx3_scene_spatial_owner *);
/* Actual actor's last-use transfer survives a failed spatial removal. */
struct ssx3_grid_patch_retirement { struct ssx3_renderer_grid_patch *patch; };
int ssx3_grid_patch_release_use(struct ssx3_world_resource_collection *,uint32_t,
 struct ssx3_scene_spatial_owner *,struct ssx3_grid_patch_retirement *);
/* Retire the real actor's last kind-1 use from the shared live category
 * array. The caller handles other kinds in their own type-specific paths. */
int ssx3_grid_patch_retire_last_use(struct ssx3_world_resource_uses *,
 struct ssx3_renderer_grid_scene *,struct ssx3_world_resource_collection *shared,
 struct ssx3_scene_spatial_owner *,struct ssx3_grid_patch_retirement *);
/* List-1 portion of 1F4960/1F3D70. List-0 effects and interleaving
 * still require their actual actor; caller owns tree and output capacity during the
 * traversal. Each returned patch remains borrowed from that owner. */
void ssx3_grid_patch_collect_intersecting(struct ssx3_renderer_grid_patch **,
 size_t *,const struct ssx3_scene_spatial_node *,const struct ssx3_scene_spatial_box *);
#endif
