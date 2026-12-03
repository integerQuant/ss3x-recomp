#ifndef SSX3_NATIVE_GRID_BASIC_OWNER_H
#define SSX3_NATIVE_GRID_BASIC_OWNER_H
#include "native_grid_class4_owner.h"
#include "native_grid_basic_motion.h"
/* 1E32B0: derived BASIC actor owns the shared 1EC4F0 animated base. */
struct ssx3_grid_basic_actor {struct ssx3_grid_class4_actor base;struct ssx3_grid_basic_motion motion;};
struct ssx3_grid_basic_parameters {
 int32_t target,mode,direction;float lower,upper,speed,speed_range,start;
 int32_t random_start,force_object_flag,reserved;
};
int ssx3_grid_basic_open_derived(struct ssx3_grid_basic_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_basic_parameters *,size_t allocation_size,unsigned source_class);
int ssx3_grid_basic_open(struct ssx3_grid_basic_actor **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_basic_parameters *);
int ssx3_grid_script_create_basic(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_basic_parameters *);
int ssx3_grid_basic_update(struct ssx3_grid_basic_actor *,int *);
int ssx3_grid_basic_frame(struct ssx3_grid_basic_actor *);
#endif
