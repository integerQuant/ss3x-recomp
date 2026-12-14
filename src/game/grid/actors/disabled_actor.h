#ifndef SSX3_NATIVE_GRID_DISABLED_ACTOR_H
#define SSX3_NATIVE_GRID_DISABLED_ACTOR_H
#include "grid/actors/actor_binding.h"
#include "scene/spatial/spatial_query.h"
struct ssx3_replay_frame;struct ssx3_grid_object;struct ssx3_grid_actor_process;struct ssx3_wscript_process;
struct ssx3_native_game_process_context;struct ssx3_render_world;struct ssx3_surface_effect_manager;struct ssx3_surface_effect_parameters;
struct ssx3_grid_script_actor_services;
struct ssx3_grid_debris_part {float orientation[4],axis[4],angle,position[4],velocity[4];};
struct ssx3_grid_disabled_actor {struct ssx3_grid_actor actor;struct ssx3_scene_spatial_lifetime lifetime;struct ssx3_grid_object *object;
 struct ssx3_surface_effect_manager *surface_manager;int surface_failure;unsigned surface_member_owned;
 struct ssx3_wscript_process *script;int32_t counter;uint32_t counter_mask;
 struct ssx3_native_game_process_context *boost_process;const struct ssx3_render_world *boost_render;
 float boost_direction[4],boost_speed,boost_strength;int32_t boost_duration,boost_remaining,boost_mode;int boost_failure;uint32_t boost_tail_44[3];
 struct ssx3_grid_actor *fade_previous;struct ssx3_scene_spatial_lifetime *fade_previous_lifetime;
 float (*fade_parts)[16];size_t fade_part_count;float fade_alpha,fade_delta,fade_phase,fade_angular_step;
 int32_t fade_target,fade_mode;int fade_failure,retire_error;
 struct ssx3_render_world *debris_render;struct ssx3_grid_debris_part *debris_parts;size_t debris_count;
 float debris_remaining,debris_angular_step,debris_alpha_limit,debris_gravity,debris_random_range[4],debris_base_velocity[4];int32_t debris_finish_mode;int debris_failure;};
int ssx3_grid_disabled_actor_open(struct ssx3_grid_disabled_actor **,struct ssx3_grid_actor_process *,struct ssx3_grid_object *,unsigned source_class);
int ssx3_grid_disabled_actor_replay_open(struct ssx3_grid_disabled_actor **,struct ssx3_grid_actor_process *,struct ssx3_grid_object *);
int ssx3_grid_disabled_actor_close(struct ssx3_grid_disabled_actor **);
int ssx3_grid_surface_actor_open(struct ssx3_grid_disabled_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_surface_effect_parameters *);
int ssx3_grid_counter_actor_open(struct ssx3_grid_disabled_actor **,struct ssx3_grid_actor_process *,struct ssx3_wscript_process *,struct ssx3_grid_object *,int32_t);
int ssx3_grid_counter_actor_frame(struct ssx3_grid_disabled_actor *);
int ssx3_grid_counter_actor_event(struct ssx3_grid_disabled_actor *,int32_t,float);
struct ssx3_grid_script_actor_services;struct ssx3_renderer;struct ssx3_patch_source_world;
struct ssx3_grid_boost_parameters {int32_t target,mode;float duration,strength,speed,direction[3];int32_t reserved;};
int ssx3_grid_boost_actor_open(struct ssx3_grid_disabled_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_boost_parameters *);
int ssx3_grid_boost_actor_frame(struct ssx3_grid_disabled_actor *);
int ssx3_grid_boost_actor_event(struct ssx3_grid_disabled_actor *,int32_t);
struct ssx3_player_impact;
struct ssx3_grid_debris_parameters {int32_t target,finish_mode;float gravity,impact_gain,duration,random_velocity[3],velocity[3],angular_speed,alpha_limit;int32_t source_object,source_part,reserved;};
int ssx3_grid_debris_actor_open(struct ssx3_grid_disabled_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_debris_parameters *,const struct ssx3_player_impact *);
int ssx3_grid_boost_write_stream(const struct ssx3_grid_disabled_actor *,void *,size_t,size_t *);
int ssx3_grid_boost_restore_stream(struct ssx3_grid_disabled_actor **,const struct ssx3_grid_script_actor_services *,unsigned,const void *,size_t,size_t *);
int ssx3_grid_counter_write_stream(const struct ssx3_grid_disabled_actor *,void *,size_t,size_t *);
int ssx3_grid_counter_restore_stream(struct ssx3_grid_disabled_actor **,const struct ssx3_grid_script_actor_services *,unsigned,const void *,size_t,size_t *);
int ssx3_grid_class19_write_stream(const struct ssx3_grid_disabled_actor *,void *,size_t,size_t *);
int ssx3_grid_class19_restore_stream(struct ssx3_grid_disabled_actor **,const struct ssx3_grid_script_actor_services *,unsigned,const void *,size_t,size_t *);
int ssx3_grid_class16_write_stream(const struct ssx3_grid_disabled_actor *,void *,size_t,size_t *);
int ssx3_grid_class16_restore_stream(struct ssx3_grid_disabled_actor **,const struct ssx3_grid_script_actor_services *,unsigned,const void *,size_t,size_t *);
int ssx3_grid_surface_actor_write_stream(const struct ssx3_grid_disabled_actor *,void *,size_t,size_t *);
int ssx3_grid_surface_actor_restore_stream(struct ssx3_grid_disabled_actor **,const struct ssx3_grid_script_actor_services *,unsigned,const void *,size_t,size_t *);
int ssx3_grid_debris_actor_write_stream(const struct ssx3_grid_disabled_actor *,void *,size_t,size_t *);
int ssx3_grid_debris_actor_restore_stream(struct ssx3_grid_disabled_actor **,const struct ssx3_grid_script_actor_services *,unsigned,const void *,size_t,size_t *);
int ssx3_grid_debris_actor_frame(struct ssx3_grid_disabled_actor *);
int ssx3_grid_debris_actor_exit(struct ssx3_grid_disabled_actor *);
int ssx3_grid_debris_actor_draw(struct ssx3_grid_disabled_actor *,struct ssx3_renderer *,struct ssx3_patch_source_world *);
struct ssx3_grid_fade_parameters {int32_t target,mode;float duration,angular_speed;int32_t reserved;};
int ssx3_grid_fade_actor_open(struct ssx3_grid_disabled_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_fade_parameters *);
int ssx3_grid_object_terminal(struct ssx3_grid_actor_process *,struct ssx3_grid_object *,int32_t);
int ssx3_grid_fade_actor_frame(struct ssx3_grid_disabled_actor *);
int ssx3_grid_fade_actor_draw(struct ssx3_grid_disabled_actor *,struct ssx3_renderer *,struct ssx3_patch_source_world *);
int ssx3_grid_fade_replay_write(const struct ssx3_grid_disabled_actor *,struct ssx3_replay_frame *);
int ssx3_grid_fade_replay_restore(struct ssx3_grid_disabled_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *);
#endif
