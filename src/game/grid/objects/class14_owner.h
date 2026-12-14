#ifndef SSX3_NATIVE_GRID_CLASS14_OWNER_H
#define SSX3_NATIVE_GRID_CLASS14_OWNER_H
#include "grid/actors/actor_binding.h"
#include "grid/objects/class14_motion.h"
#include "scene/spatial/spatial_query.h"
struct ssx3_grid_script_actor_services;struct ssx3_grid_object;struct ssx3_render_world;
struct ssx3_scene_spatial_owner;struct ssx3_native_game_process_context;struct ssx3_wscript_process;
struct ssx3_grid_class4_attachments;
struct ssx3_grid_class4_controller;
struct ssx3_player_ground_contact;struct ssx3_replay_frame;struct ssx3_grid_world;
struct ssx3_grid_class14_actor {
 struct ssx3_grid_actor actor;struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_grid_object *object;struct ssx3_scene_spatial_owner *scene;
 const struct ssx3_native_game_process_context *process;const struct ssx3_render_world *render;
 struct ssx3_wscript_process *script;
 struct ssx3_grid_class4_attachments *attachments;
 struct ssx3_grid_class4_controller *pending_controller;int controller_error;
 struct ssx3_grid_class14_motion motion;float (*parts)[16];size_t part_count;
 struct ssx3_scene_spatial_box bounds;float extent;int32_t countdown;unsigned has_bounds,detached,restored,retiring;int update_failure;uint8_t source_suppress_draw;
};
struct ssx3_grid_class14_parameters {int32_t target;float value[6];int32_t reserved;};
int ssx3_grid_class14_replay_write(const struct ssx3_grid_class14_actor *,const struct ssx3_grid_world *,struct ssx3_replay_frame *);
struct ssx3_grid_replay_actor_stage;
int ssx3_grid_class14_replay_restore_begin(struct ssx3_grid_class14_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *,struct ssx3_grid_replay_actor_stage *);
int ssx3_grid_class14_replay_restore_finish(struct ssx3_grid_class14_actor *,const struct ssx3_grid_script_actor_services *,struct ssx3_replay_frame *,struct ssx3_grid_replay_actor_stage *);
int ssx3_grid_class14_replay_restore(struct ssx3_grid_class14_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *);
int ssx3_grid_class14_open(struct ssx3_grid_class14_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_class14_parameters *);
int ssx3_grid_class14_part_transform(struct ssx3_grid_class14_actor *,int32_t,float out[16]);
int ssx3_grid_class14_refresh(struct ssx3_grid_class14_actor *);
int ssx3_grid_class14_spatial(struct ssx3_grid_class14_actor *);
int ssx3_grid_class14_restore_spatial(struct ssx3_grid_class14_actor *);
int ssx3_grid_class14_bounds(struct ssx3_grid_class14_actor *,const struct ssx3_scene_spatial_box **);
struct ssx3_player_step_time;
int ssx3_grid_class14_frame_time(struct ssx3_grid_class14_actor *,const struct ssx3_player_step_time *);
int ssx3_grid_class14_frame_effects(struct ssx3_grid_class14_actor *);
int ssx3_grid_class14_frame(struct ssx3_grid_class14_actor *);
int ssx3_grid_class14_surface_velocity(struct ssx3_grid_class14_actor *,const float root[16],struct ssx3_player_ground_contact *);
int ssx3_grid_class14_contact(struct ssx3_grid_class14_actor *,const float root[16],const struct ssx3_player_ground_contact *,const float impulse[4]);
int ssx3_grid_class14_close(struct ssx3_grid_class14_actor **);
int ssx3_grid_script_create_class14(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_class14_parameters *);
#endif
