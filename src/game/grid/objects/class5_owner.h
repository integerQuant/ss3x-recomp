#ifndef SSX3_NATIVE_GRID_CLASS5_OWNER_H
#define SSX3_NATIVE_GRID_CLASS5_OWNER_H
#include "grid/actors/actor_binding.h"
#include "scene/spatial/spatial_query.h"
#include "grid/motion/deform_segments.h"
#include "grid/motion/deform_geometry.h"
struct ssx3_mesh_strip_drawable;struct ssx3_grid_script_actor_services;
struct ssx3_render_world;struct ssx3_native_game_process_context;
struct ssx3_grid_class5_actor {
 struct ssx3_grid_actor actor;struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_grid_object *object;struct ssx3_scene_spatial_owner *scene;
 const struct ssx3_render_world *render;const struct ssx3_native_game_process_context *process;
 struct ssx3_grid_deform_segments segments;struct ssx3_grid_deform_geometry geometry;
 struct ssx3_mesh_strip_drawable *strip;struct ssx3_scene_spatial_box box;
 float edge20[4],edge30[4];float *packed_positions;uint32_t replay_tail[4];
 unsigned box_live,detached,retiring;int failure;
};
struct ssx3_grid_class5_parameters {float value[7];int32_t count,target,reserved;};
int ssx3_grid_class5_open(struct ssx3_grid_class5_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_class5_parameters *);
struct ssx3_replay_frame;
int ssx3_grid_class5_replay_write(const struct ssx3_grid_class5_actor *,struct ssx3_replay_frame *);
int ssx3_grid_class5_replay_restore(struct ssx3_grid_class5_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *);
struct ssx3_player_step_time;
int ssx3_grid_class5_frame_time(struct ssx3_grid_class5_actor *,const struct ssx3_player_step_time *);
int ssx3_grid_class5_frame(struct ssx3_grid_class5_actor *);
int ssx3_grid_class5_close(struct ssx3_grid_class5_actor **);
int ssx3_grid_script_create_class5(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_class5_parameters *);
#endif
