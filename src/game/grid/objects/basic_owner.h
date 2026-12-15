#ifndef SSX3_NATIVE_GRID_BASIC_OWNER_H
#define SSX3_NATIVE_GRID_BASIC_OWNER_H
#include "grid/class4/owner.h"
#include "grid/objects/basic_motion.h"
/* 1E32B0: derived BASIC actor owns the shared 1EC4F0 animated base. */
struct ssx3_grid_basic_actor {struct ssx3_grid_class4_actor base;struct ssx3_grid_basic_motion motion;unsigned physics_script_due,physics_crossing_due,physics_started,physics_endpoint_armed,physics_step_seen;
 unsigned physics_segment_count,physics_receipt_count,physics_segments_active,physics_receipt_borrowed;float physics_segments[16][2],physics_receipt[17][2];};
struct ssx3_grid_basic_parameters {
 int32_t target,mode,direction;float lower,upper,speed,speed_range,start;
 int32_t random_start,force_object_flag,reserved;
};
int ssx3_grid_basic_open_derived(struct ssx3_grid_basic_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_basic_parameters *,size_t allocation_size,unsigned source_class);
int ssx3_grid_basic_open(struct ssx3_grid_basic_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_basic_parameters *);
int ssx3_grid_script_create_basic(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_basic_parameters *);
struct ssx3_player_step_time;
int ssx3_grid_basic_receipt_native(const struct ssx3_grid_basic_actor *,float *,float *,int *);
int ssx3_grid_basic_handback(struct ssx3_grid_basic_actor *,int);
void ssx3_grid_basic_physics_rebase_endpoint(struct ssx3_grid_basic_actor *);
int ssx3_grid_basic_physics_admit(const struct ssx3_grid_basic_actor *);
int ssx3_grid_basic_physics_step(struct ssx3_grid_basic_actor *,const struct ssx3_player_step_time *);
int ssx3_grid_basic_crossed(const struct ssx3_grid_basic_actor *,float);
int ssx3_grid_basic_effects_admit(const struct ssx3_grid_basic_actor *);
int ssx3_grid_basic_update_effects(struct ssx3_grid_basic_actor *,int *);
int ssx3_grid_basic_frame_effects(struct ssx3_grid_basic_actor *);
int ssx3_grid_basic_update(struct ssx3_grid_basic_actor *,int *);
int ssx3_grid_basic_frame(struct ssx3_grid_basic_actor *);
#endif
