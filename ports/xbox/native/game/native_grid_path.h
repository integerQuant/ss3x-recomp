#ifndef SSX3_NATIVE_GRID_PATH_H
#define SSX3_NATIVE_GRID_PATH_H
#include <stddef.h>
#include <stdint.h>
#include "native_scene_light_region.h"
#include "native_grid_actor_binding.h"
/* Native owners for the kind-8 group and its 0x90-byte path nodes. */
struct ssx3_grid_path;struct ssx3_grid_world;
struct ssx3_grid_path_node {
 struct ssx3_scene_spatial_item spatial;
 struct ssx3_scene_spatial_box box;
 struct ssx3_grid_path_node *previous,*next;
 struct ssx3_grid_path *owner;
 float parameter_coefficients[4],distance_start,distance_length; /* 1EC700/1EC970 */
 float coefficients[16]; /*1D9AD0/1D9B20, decoded at kind8 asset admission. */
 unsigned char serialized[0x90];
 unsigned registered;
};
struct ssx3_grid_path {
 struct ssx3_scene_spatial_lifetime lifetime;
 unsigned char header[0x30];
 struct ssx3_grid_path_node *nodes;
 size_t count,registered,retired;
 size_t hidden_borrowers; /* 37DD3C retains hidden paths through restoration. */
 size_t dynamic_borrowers; /* 1E6350 attached instances retain the path. */
 int32_t metadata_high,metadata_packed;
 unsigned removal_started,ready;
};
/* 37DD3C: 128 process-global hidden path handles, with native loans and
 * partial spatial progress for real allocation/removal failures. */
struct ssx3_grid_hidden_path_entry {uint32_t handle;struct ssx3_grid_path *path;
 struct ssx3_scene_spatial_owner *scene;size_t cursor;unsigned operation,revision_started;};
struct ssx3_grid_hidden_paths {
 struct ssx3_grid_hidden_path_entry entries[128];
 struct ssx3_grid_actor actor;struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_grid_hidden_paths **owner;
 uint32_t restore_handles[128];size_t restore_cursor;unsigned restoring;
 struct ssx3_grid_world *restore_world;
};
struct ssx3_grid_actor_process;struct ssx3_grid_world;
/* 1D77D0 / 1D7A10: base words and 128 position-preserving handles.
 * An error after publication leaves *out closable and retryable. */
int ssx3_grid_hidden_paths_write_stream(const struct ssx3_grid_hidden_paths *,void *,size_t,size_t *);
int ssx3_grid_hidden_paths_restore_stream(struct ssx3_grid_hidden_paths **,struct ssx3_grid_actor_process *,struct ssx3_grid_world *,unsigned,const void *,size_t,size_t *);
int ssx3_grid_hidden_paths_restore_continue(struct ssx3_grid_hidden_paths *,struct ssx3_grid_world *);
int ssx3_grid_hidden_paths_open(struct ssx3_grid_hidden_paths **,struct ssx3_grid_actor_process *);
int ssx3_grid_hidden_paths_close(struct ssx3_grid_hidden_paths *);
int ssx3_grid_hidden_path_set(struct ssx3_grid_hidden_paths *,uint32_t,struct ssx3_grid_path *,struct ssx3_scene_spatial_owner *,unsigned);
int ssx3_grid_hidden_paths_retire_category(struct ssx3_grid_hidden_paths *,uint32_t);
int ssx3_grid_hidden_paths_busy(const struct ssx3_grid_hidden_paths *);
/* Partial owners remain closable after allocation or spatial insertion fails. */
int ssx3_grid_path_open(struct ssx3_grid_path *,const void *,size_t,struct ssx3_scene_spatial_owner *);
void ssx3_grid_path_initialize_owned(struct ssx3_grid_path *);
int ssx3_grid_path_close(struct ssx3_grid_path **,struct ssx3_scene_spatial_owner *);
#endif
