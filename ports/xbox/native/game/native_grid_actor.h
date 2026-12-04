#ifndef SSX3_NATIVE_GRID_ACTOR_H
#define SSX3_NATIVE_GRID_ACTOR_H
#include "native_grid_sections.h"
#include "native_ui_file.h"
#include "native_grid_backend.h"
struct ssx3_native_grid_actor {
 struct ssx3_render_world *process;
 struct ssx3_native_file_channel *files;
 struct ssx3_native_strm *construction_stream;
 unsigned char *construction_scratch;
 struct ssx3_ui_file descriptor_file;
 struct ssx3_grid_descriptor descriptor;
 struct ssx3_grid_world world;
 struct ssx3_grid_stream_pacing stream_pacing;
 struct ssx3_grid_capacity capacity;
 struct ssx3_grid_backend_context *backend;
 struct ssx3_scene_spatial_owner *parent_spatial;
 struct ssx3_grid_collision_cache *collision_cache;
 uint32_t pool_counts[3],pool_sizes[3];
 /* Actual writable process cells, retained through the World load. */
 const uint32_t *process_pool_counts,*process_pool_sizes;
 struct ssx3_grid_scheduler scheduler;
 struct ssx3_grid_sections sections;
 char *descriptor_path,*stream_path;
 int file_priority;
 int close_error,last_consumed_error,operation_error,load_error;
 unsigned close_stage;
};
/* 1A4640 initializes its embedded 1A56C0 stream before 1A46A0 reads .xdb. */
int ssx3_native_grid_actor_construct(struct ssx3_native_grid_actor *,
 struct ssx3_render_world *,struct ssx3_native_file_channel *,int,
 const uint32_t counts[3],const uint32_t sizes[3]);
int ssx3_native_grid_actor_bind_stream_clock(struct ssx3_native_grid_actor *,struct ssx3_native_game_process_context *);
int ssx3_native_grid_actor_bind_parent(struct ssx3_native_grid_actor *,struct ssx3_scene_spatial_owner *,struct ssx3_grid_collision_cache *);
int ssx3_native_grid_actor_load(struct ssx3_native_grid_actor *,const char *,int32_t,struct ssx3_scene_setting_actor *,
 const struct ssx3_grid_invalidation *,struct ssx3_grid_backend_context *);
/* 1A2D40 -> 1A2920; serialized with section loading and retirement. */
int ssx3_native_grid_actor_activate_objects(struct ssx3_native_grid_actor *);
int ssx3_native_grid_actor_tick(struct ssx3_native_grid_actor *,int32_t,int32_t);
int ssx3_native_grid_actor_unload_continue(struct ssx3_native_grid_actor *,struct ssx3_grid_retirement_outcome *);
int ssx3_native_grid_actor_close_continue(struct ssx3_native_grid_actor *,struct ssx3_grid_retirement_outcome *);
int ssx3_native_grid_actor_unload(struct ssx3_native_grid_actor *);
int ssx3_native_grid_actor_close(struct ssx3_native_grid_actor *);
#endif
