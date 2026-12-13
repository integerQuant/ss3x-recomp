#ifndef SSX3_NATIVE_GRID_CLASS4_OWNER_H
#define SSX3_NATIVE_GRID_CLASS4_OWNER_H
#include "native_grid_actor_binding.h"
#include "native_grid_class4_motion.h"
#include "native_scene_spatial_query.h"
struct ssx3_grid_script_actor_services;struct ssx3_grid_script_class4_parameters;
struct ssx3_render_world;struct ssx3_player_ground_contact;
struct ssx3_wscript_process;struct ssx3_native_game_process_context;
struct ssx3_grid_object;struct ssx3_scene_spatial_owner;struct ssx3_grid_class4_attachments;struct ssx3_grid_class4_controller;
/* Native ownership of Source 1DC2C0 -> 1EC4F0 -> 1E25B0. */
struct ssx3_grid_class4_actor {
 struct ssx3_grid_actor actor;struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_grid_object *object;struct ssx3_scene_spatial_owner *scene;
 const struct ssx3_native_game_process_context *process;struct ssx3_wscript_process *script;
 const struct ssx3_render_world *render;
 struct ssx3_grid_class4_attachments *attachments;
 struct ssx3_grid_class4_controller *pending_controller,*retire_restored_controller;int controller_error,update_failure;
 struct ssx3_grid_class4_motion *motions;float (*part_world)[16];
 float (*part_velocity)[8];size_t part_count;
 float position_28,position_2c,previous_30,previous_34;
 float force_4c,velocity_50,scale_54,mode_58,lower_5c,upper_60,limit_64;
 float value_68,value_6c,value_70,acceleration_74;uint32_t mask_78;
 unsigned motion_rate;
 unsigned dirty,changed;uint8_t replay_padding_39[3];uint8_t source_suppress_draw;int32_t countdown_1c;
};
float ssx3_grid_class4_motion_scale(const struct ssx3_grid_class4_actor *);
int ssx3_grid_class4_surface_velocity(struct ssx3_grid_class4_actor *,struct ssx3_player_ground_contact *);
int ssx3_grid_class4_contact(struct ssx3_grid_class4_actor *,const struct ssx3_player_ground_contact *,const float impulse[4]);
int ssx3_grid_class4_contact_scaled(struct ssx3_grid_class4_actor *,const struct ssx3_player_ground_contact *,const float [4],float);
int ssx3_grid_class4_part_transform(struct ssx3_grid_class4_actor *,int32_t part,float out[16]);
int ssx3_grid_actor_object_part_transform(struct ssx3_grid_object *,int32_t part,float out[16]);
int ssx3_grid_class4_frame_effects(struct ssx3_grid_class4_actor *);
int ssx3_grid_class4_update_effects(struct ssx3_grid_class4_actor *);
int ssx3_grid_class4_frame(struct ssx3_grid_class4_actor *);
int ssx3_grid_class4_update(struct ssx3_grid_class4_actor *);
struct ssx3_player_step_time;
int ssx3_grid_class4_integrate_time(struct ssx3_grid_class4_actor *,const struct ssx3_player_step_time *);
void ssx3_grid_class4_integrate(struct ssx3_grid_class4_actor *,float step);
/* Shared 1EC4F0 animated-base storage; BASIC embeds it as its first member. */
int ssx3_grid_animated_base_open(struct ssx3_grid_class4_actor **,
 const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,
 size_t allocation_size,enum ssx3_grid_actor_kind,unsigned source_class,int force_object_flag);
int ssx3_grid_class4_open(struct ssx3_grid_class4_actor **,
 const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,
 const struct ssx3_grid_script_class4_parameters *);
struct ssx3_grid_world;struct ssx3_replay_frame;
int ssx3_grid_class4_replay_write(const struct ssx3_grid_class4_actor *,const struct ssx3_grid_world *,struct ssx3_replay_frame *);
struct ssx3_grid_replay_actor_stage;
int ssx3_grid_class4_replay_restore_begin(struct ssx3_grid_class4_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *,struct ssx3_grid_replay_actor_stage *);
int ssx3_grid_class4_replay_restore_finish(struct ssx3_grid_class4_actor *,const struct ssx3_grid_script_actor_services *,struct ssx3_replay_frame *,struct ssx3_grid_replay_actor_stage *);
int ssx3_grid_class4_replay_restore(struct ssx3_grid_class4_actor **,const struct ssx3_grid_script_actor_services *,unsigned,struct ssx3_replay_frame *);
int ssx3_grid_class4_close(struct ssx3_grid_class4_actor **);
#endif
