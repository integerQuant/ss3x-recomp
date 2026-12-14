#ifndef SSX3_NATIVE_GRID_CLASS0_OWNER_H
#define SSX3_NATIVE_GRID_CLASS0_OWNER_H
#include "grid/actors/actor_binding.h"
#include "scene/spatial/spatial_query.h"
#include <stdint.h>
struct ssx3_grid_script_actor_services;struct ssx3_grid_object;struct ssx3_grid_actor_process;
struct ssx3_scene_spatial_owner;struct ssx3_render_world;struct ssx3_native_game_process_context;
struct ssx3_wscript_process;struct ssx3_grid_class4_attachments;struct ssx3_grid_class4_controller;
struct ssx3_renderer;
struct ssx3_particle_emitter_parameters;
struct ssx3_grid_class0_actor {
 struct ssx3_grid_actor actor;struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_grid_object *object;struct ssx3_scene_spatial_owner *scene;
 const struct ssx3_native_game_process_context *process;const struct ssx3_render_world *render;
 struct ssx3_wscript_process *script;struct ssx3_grid_class4_attachments *attachments;
 struct ssx3_grid_class4_controller *pending_controller;
 struct ssx3_grid_actor *previous;struct ssx3_scene_spatial_lifetime *previous_lifetime;
 int32_t countdown,timer,end_mode;int update_failure,controller_error,init_failure,retire_error;unsigned retiring,spatial_restored;uint8_t source_suppress_draw;
};
struct ssx3_grid_class0_parameters {int32_t target;float duration;int32_t end_mode,flag_mode,reserved;};
int ssx3_grid_class0_open(struct ssx3_grid_class0_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_class0_parameters *);
struct ssx3_replay_frame;struct ssx3_grid_replay_actor_stage;
int ssx3_grid_class0_replay_write(const struct ssx3_grid_class0_actor *,struct ssx3_replay_frame *);
int ssx3_grid_class0_replay_restore_begin(struct ssx3_grid_class0_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *,struct ssx3_grid_replay_actor_stage *);
int ssx3_grid_class0_replay_restore_finish(struct ssx3_grid_class0_actor *,const struct ssx3_grid_script_actor_services *,struct ssx3_replay_frame *,struct ssx3_grid_replay_actor_stage *);
int ssx3_grid_class0_replay_restore(struct ssx3_grid_class0_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *);
int ssx3_grid_class13_replay_write(const struct ssx3_grid_class0_actor *,struct ssx3_replay_frame *);
int ssx3_grid_class13_replay_restore_begin(struct ssx3_grid_class0_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *,struct ssx3_grid_replay_actor_stage *);
int ssx3_grid_class13_replay_restore(struct ssx3_grid_class0_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *);
int ssx3_grid_class17_replay_write(const struct ssx3_grid_class0_actor *,struct ssx3_replay_frame *);
int ssx3_grid_class17_replay_restore_begin(struct ssx3_grid_class0_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *,struct ssx3_grid_replay_actor_stage *);
int ssx3_grid_class17_replay_restore(struct ssx3_grid_class0_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *);
int ssx3_grid_class17_open(struct ssx3_grid_class0_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,int static_collision,int force_draw);
int ssx3_grid_class0_frame(struct ssx3_grid_class0_actor *);
int ssx3_grid_class0_attach_particle(struct ssx3_grid_class0_actor *,struct ssx3_native_game_process_context *,struct ssx3_render_world *,const struct ssx3_particle_emitter_parameters *);
/* 1E4AD0/1CA6C0 child traversal; the surrounding class0 draw stays guarded. */
int ssx3_grid_class0_draw_particles(struct ssx3_grid_class0_actor *,struct ssx3_renderer *);
int ssx3_grid_class0_close(struct ssx3_grid_class0_actor **);
int ssx3_grid_class0_root(struct ssx3_grid_class0_actor *,const float **);
int ssx3_grid_script_create_class0(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_class0_parameters *);
int ssx3_grid_class13_open(struct ssx3_grid_class0_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_particle_emitter_parameters *);
int ssx3_grid_class13_replace(struct ssx3_grid_class0_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_particle_emitter_parameters *);
#endif
