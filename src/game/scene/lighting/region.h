#ifndef SSX3_NATIVE_SCENE_LIGHT_REGION_H
#define SSX3_NATIVE_SCENE_LIGHT_REGION_H
#include "scene/spatial/spatial_query.h"
#include <stdint.h>
/* Actual scene owner supplies the mutable revision and eight live spatial
 * roots. Its actor owns both tree and query backing through traversal. */
struct ssx3_scene_spatial_owner {
 uint32_t revision;
 size_t query_owners,world_owners;
 struct ssx3_scene_spatial_root roots[8];
};
struct ssx3_quadratic_lighting;
struct ssx3_scene_light;
struct ssx3_scene_region_query {
 struct ssx3_scene_spatial_owner *scene;
 uint32_t revision;
 int32_t first_count,second_count,all_count;
 struct ssx3_scene_spatial_item *first[64],*second[64];
 struct ssx3_scene_spatial_item **all,**scratch;
 const struct ssx3_scene_light **lights;size_t capacity,scratch_capacity,lights_capacity;
};
struct ssx3_scene_light_region {
 uint32_t object_handle;
 int32_t last_frame;
 struct ssx3_scene_spatial_box box;
 struct ssx3_scene_region_query *query;
};
struct ssx3_scene_light_regions {struct ssx3_scene_light_region slots[8];};
/* Source allocates each query independently; a failed allocation remains NULL
 * and later callers must propagate it rather than report a completed query. */
void ssx3_scene_light_regions_initialize(struct ssx3_scene_light_regions *,
 struct ssx3_scene_spatial_owner *);
void ssx3_scene_light_regions_close(struct ssx3_scene_light_regions *);
struct ssx3_scene_light_region *ssx3_scene_light_region_select(
 struct ssx3_scene_light_regions *,int32_t frame);
/* Caller admits the live tree and its entire result capacity once before this
 * source operation; no fabricated truncation or per-item guest checks. */
void ssx3_scene_light_region_apply(struct ssx3_quadratic_lighting *,
 const struct ssx3_scene_light_region *,const float position[3]);
int ssx3_scene_light_region_rebuild(struct ssx3_scene_light_region *,
 const float position[4]);
int ssx3_scene_light_region_contains(const struct ssx3_scene_light_region *,
 const float position[3]);
int ssx3_scene_region_query_update(struct ssx3_scene_region_query *,
 const struct ssx3_scene_spatial_box *);
#endif
