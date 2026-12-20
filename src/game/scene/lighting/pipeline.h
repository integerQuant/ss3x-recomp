#ifndef SSX3_NATIVE_SCENE_LIGHT_PIPELINE_H
#define SSX3_NATIVE_SCENE_LIGHT_PIPELINE_H
#include "scene/lighting/cache.h"
#include "scene/lighting/region.h"
#include "scene/settings/setting_world.h"
#include <stddef.h>
struct ssx3_patch_model;
/* Borrowed from the actual pose actor while its matrices remain stable. */
struct ssx3_scene_pose {
 const float (*world_matrices)[16];
 size_t world_matrix_count;
 const float *root_transform;
 unsigned world_matrices_ready;
};
/* The game object owner constructs the real transform and optional pose;
 * packed handle and flags remain meaningful 32-bit game values. */
struct ssx3_scene_light_subject {
 uint32_t handle,flags;
 float transform[16];
 struct ssx3_scene_pose *pose;
};
/* 1D6A50 world-transform operation, used here for index zero. Pose, model
 * and matrix storage must remain live and stable throughout this call. */
int ssx3_scene_pose_world_transform(const struct ssx3_scene_light_subject *,
 const struct ssx3_patch_model *,float scale,unsigned index,float out[16]);
const struct ssx3_quadratic_lighting *ssx3_scene_light_pipeline_update(
 struct ssx3_scene_light_cache *,struct ssx3_scene_light_regions *,
 struct ssx3_scene_setting_world *,struct ssx3_scene_setting_query *,
 const struct ssx3_scene_light_subject *,const struct ssx3_patch_model *,float scale,int32_t frame);
struct ssx3_scene_light_profile {
 uint64_t pipeline_calls,pipeline_wall_ns,pipeline_cpu_ns,pipeline_failures;
 uint64_t cache_hits,cache_misses,cache_evictions;
 uint64_t static_reuses,unmoved_reuses,updates,base_refreshes;
 uint64_t region_reuses,region_rebuilds,region_evictions;
 uint64_t select4_calls,select4_items,select4_candidates,select4_selected,select4_wall_ns;
 uint64_t select8_calls,select8_items,select8_candidates,select8_selected,select8_wall_ns;
};
int ssx3_scene_light_profile_enabled(void);
struct ssx3_scene_light_profile *ssx3_scene_light_profile_current(void);
void ssx3_scene_light_profile_report(uint32_t cycle);
#endif
