#ifndef SSX3_NATIVE_GRID_ROLLER_CONTROLLER_H
#define SSX3_NATIVE_GRID_ROLLER_CONTROLLER_H
#include "grid/world/collision_actor.h"
#include "physics/world/world_patch_contact.h"
struct ssx3_grid_record12;struct ssx3_grid_class4_controller;struct ssx3_grid_script_actor_services;struct ssx3_grid_actor;
struct ssx3_grid_script_roller_parameters;struct ssx3_world_contact;struct ssx3_player_impact;struct ssx3_replay_frame;
struct ssx3_grid_roller_controller {
 float position[4],rotation[4],momentum[4],angular_momentum[4],inverse_mass;
 float inverse_inertia[9],velocity[4],angular_velocity[4];
 float energy,mass,coefficient,reserved_scalar,restitution,friction,speed_threshold,elapsed,contact_time;
 float local_inverse_inertia[9],origin[4];
 struct ssx3_grid_collision_actor collision;
 struct ssx3_world_placement_hint patch_hint;
 struct ssx3_grid_object *object;
 struct ssx3_grid_record12 *definition;
 uint32_t collision_index;unsigned physics_pending,physics_prepared;
};
int ssx3_grid_controller_open_roller(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,const struct ssx3_grid_script_roller_parameters *,const struct ssx3_world_contact *,const struct ssx3_player_impact *);
struct ssx3_player_step_time;
int ssx3_grid_roller_admit(const struct ssx3_grid_class4_controller *);
int ssx3_grid_roller_prepare_time(struct ssx3_grid_class4_controller *,const struct ssx3_player_step_time *,int *);
int ssx3_grid_roller_resolve_time(struct ssx3_grid_class4_controller *,const struct ssx3_player_step_time *);
int ssx3_grid_roller_update_time(struct ssx3_grid_class4_controller *,const struct ssx3_player_step_time *);
int ssx3_grid_roller_update(struct ssx3_grid_class4_controller *);
int ssx3_grid_roller_reset(struct ssx3_grid_class4_controller *,const struct ssx3_player_impact *);
void ssx3_grid_roller_close(struct ssx3_grid_roller_controller **);
int ssx3_grid_controller_roller_replay_write(const struct ssx3_grid_class4_controller *,struct ssx3_replay_frame *);
int ssx3_grid_controller_roller_replay_restore(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,struct ssx3_replay_frame *);
#endif
