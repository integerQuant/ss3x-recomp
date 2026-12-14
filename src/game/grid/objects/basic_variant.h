#ifndef SSX3_NATIVE_GRID_BASIC_VARIANT_H
#define SSX3_NATIVE_GRID_BASIC_VARIANT_H
#include "grid/objects/basic_owner.h"
/* Source 1E2F10: class 2 adds one distance accumulator to BASIC. */
struct ssx3_grid_basic_class2 {struct ssx3_grid_basic_actor basic;float remaining;};
/* Source 1E2C40 carries the common BASIC parameters plus four live
 * transition arguments; the final reserved word is accepted by native 5. */
struct ssx3_grid_basic_class3_parameters {
 int32_t target,mode,direction;float lower,upper,speed,speed_range,start;
 int32_t random_start,force_object_flag;
 float transition_start,transition_end,transition_rate;int32_t stop_flags,reserved;
};
struct ssx3_grid_basic_class3 {
 struct ssx3_grid_basic_actor basic;
 float rate,progress,lower,upper,previous;
 unsigned active,finished,stop_at_end,keep_final;
 float (*snapshot)[16];
};
int ssx3_grid_basic_class3_open(struct ssx3_grid_basic_class3 **,
 const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,
 const struct ssx3_grid_basic_class3_parameters *);
int ssx3_grid_basic_class3_update(struct ssx3_grid_basic_class3 *,int *alive);
int ssx3_grid_basic_class3_event(struct ssx3_grid_basic_class3 *,int32_t event,float value);
int ssx3_grid_basic_class2_open(struct ssx3_grid_basic_class2 **,
 const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,
 const struct ssx3_grid_basic_parameters *);
int ssx3_grid_basic_class2_update(struct ssx3_grid_basic_class2 *,int *alive);
/* Exact 1E2FB0 event 0x8c body. Other inherited events remain separately
 * guarded until their real dispatch and owner joins are connected. */
int ssx3_grid_basic_common_event(struct ssx3_grid_basic_actor *,int32_t event,float value);
int ssx3_grid_basic_class2_event(struct ssx3_grid_basic_class2 *,int32_t event,float value);
int ssx3_grid_script_create_class2(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_basic_parameters *);
int ssx3_grid_script_create_class3(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_basic_class3_parameters *);
#endif
