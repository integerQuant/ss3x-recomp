#include "grid/objects/basic_variant.h"
#include "grid/objects/object.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/class4/attachments.h"
#include "services/process/game_process_context.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
int ssx3_grid_class4_controller_event(struct ssx3_grid_class4_controller *,int32_t,float);
int ssx3_grid_basic_class2_open(struct ssx3_grid_basic_class2 **out,
 const struct ssx3_grid_script_actor_services *services,struct ssx3_grid_object *object,
 const struct ssx3_grid_basic_parameters *parameters)
{
 if(!out||*out)return EINVAL;struct ssx3_grid_basic_actor *base=NULL;
 int e=ssx3_grid_basic_open_derived(&base,services,object,parameters,sizeof(struct ssx3_grid_basic_class2),2);
 if(e)return e;struct ssx3_grid_basic_class2 *a=(void *)base;
 a->remaining=0.0f;a->basic.motion.enabled=0;*out=a;return 0;
}
int ssx3_grid_basic_common_event(struct ssx3_grid_basic_actor *b,int32_t event,float value)
{
 if(!b||!b->base.process||!b->base.object||!b->base.object->model)return EINVAL;
 if(event==100||event==102){int32_t frequency;int e=ssx3_native_game_process_frequency(b->base.process,&frequency);if(e)return e;
  float f=ssx3_native_original_i32_f32(frequency);
  if(event==100){uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(f),value));memcpy(&b->motion.delay,&bits,4);return 0;}
  float scaled=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(value),30.0f));
  b->motion.step=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(scaled),f));ssx3_grid_basic_physics_rebase_endpoint(b);return 0;
 }
 if(event==101||event==103||event==104){
  float v=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(value),30.0f));
  if(event==101){enum ssx3_numeric_order lo=ssx3_native_original_compare_f32(v,b->motion.lower),hi=ssx3_native_original_compare_f32(v,b->motion.upper);
   if((lo==SSX3_NUM_EQUAL||lo==SSX3_NUM_GREATER)&&(hi==SSX3_NUM_EQUAL||hi==SSX3_NUM_LESS)){b->base.position_28=v;ssx3_grid_basic_physics_rebase_endpoint(b);}
   return 0;
  }
  if(ssx3_native_original_compare_f32(v,b->base.object->model->model.source_2c)==SSX3_NUM_GREATER)v=b->base.object->model->model.source_2c;
  if(ssx3_native_original_compare_f32(v,0.0f)==SSX3_NUM_LESS)v=0.0f;
  if(event==103){b->motion.upper=v;if(ssx3_native_original_compare_f32(b->base.position_28,v)==SSX3_NUM_GREATER)b->base.position_28=v;}
  else {b->motion.lower=v;if(ssx3_native_original_compare_f32(b->base.position_28,v)==SSX3_NUM_LESS)b->base.position_28=v;}
  ssx3_grid_basic_physics_rebase_endpoint(b);return 0;
 }
 if(event==105){b->motion.mode=0;ssx3_grid_basic_physics_rebase_endpoint(b);return 0;}
 /* 1DCF70 -> 1E3A70: the admitted container owns the controller at +0.
  * Splines at +1C are not visited by this command traversal. Other child
  * slots remain unadmitted at their actual construction boundaries. */
 struct ssx3_grid_class4_attachments *a=b->base.attachments;
 return ssx3_grid_attachment_event(a,event,value);
}
int ssx3_grid_basic_class2_event(struct ssx3_grid_basic_class2 *a,int32_t event,float value)
{
 if(!a)return EINVAL;if(event!=0x8c)return ssx3_grid_basic_common_event(&a->basic,event,value);
 double v=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(value),30.0f);
 a->remaining=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(v,a->remaining));return 0;
}
int ssx3_grid_basic_class2_update(struct ssx3_grid_basic_class2 *a,int *alive)
{
 if(!a||!alive)return EINVAL;struct ssx3_grid_basic_actor *b=&a->basic;
 b->physics_segments_active=0;b->physics_receipt_count=0;
 uint32_t sentinel=0x501502f9u;memcpy(&b->base.previous_30,&sentinel,4);memcpy(&b->base.previous_34,&sentinel,4);
 *alive=1;if(b->motion.finished)return 0;
 if(ssx3_native_original_compare_f32(a->remaining,0.0f)!=SSX3_NUM_GREATER){
  if(b->motion.delay>0)--b->motion.delay;
  b->base.actor.source_flags|=1u;return 0;
 }
 if(b->motion.delay<0){b->base.actor.source_flags|=1u;return 0;}
 if(b->motion.delay==0){
  uint32_t bits;float magnitude;memcpy(&bits,&b->motion.step,4);bits&=0x7fffffffu;memcpy(&magnitude,&bits,4);
  a->remaining=ssx3_native_original_sub_f32(a->remaining,magnitude);
  if(ssx3_native_original_compare_f32(a->remaining,0.0f)==SSX3_NUM_LESS)a->remaining=0.0f;
 }
 int ignored=1;int e=ssx3_grid_basic_update(b,&ignored);if(e)return e;
 b->motion.enabled=ssx3_native_original_compare_f32(a->remaining,0.0f)==SSX3_NUM_GREATER;
 /* 1E3020 discards 1E34C0's boolean and itself always returns true. */
 return 0;
}

#include "services/process/game_process_context.h"
#include "scripts/world/process.h"
#include <stdint.h>
int ssx3_grid_basic_class3_open(struct ssx3_grid_basic_class3 **out,
 const struct ssx3_grid_script_actor_services *services,struct ssx3_grid_object *object,
 const struct ssx3_grid_basic_class3_parameters *p)
{
 if(!out||*out||!services||!services->process||!object||!object->model||!p)return EINVAL;
 const struct ssx3_patch_model *model=&object->model->model;
 if(model->part_count<0||(size_t)model->part_count>model->part_capacity)return EINVAL;
 size_t n=(size_t)model->part_count;
 if(n>(SIZE_MAX-sizeof(struct ssx3_grid_basic_class3))/(16*sizeof(float)))return EOVERFLOW;
 int32_t frequency;int e=ssx3_native_game_process_frequency(services->process,&frequency);if(e)return e;
 struct ssx3_grid_basic_parameters common={p->target,p->mode,p->direction,p->lower,p->upper,p->speed,
  p->speed_range,p->start,p->random_start,p->force_object_flag,0};
 struct ssx3_grid_basic_actor *base=NULL;
 e=ssx3_grid_basic_open_derived(&base,services,object,&common,
  sizeof(struct ssx3_grid_basic_class3)+n*16*sizeof(float),3);if(e)return e;
 struct ssx3_grid_basic_class3 *a=(void *)base;*out=a;
 a->snapshot=n?(float (*)[16])(a+1):NULL;
 enum ssx3_numeric_order start=ssx3_native_original_compare_f32(p->transition_start,0.0f);
 float lower=start==SSX3_NUM_LESS?p->upper:p->transition_start;
 a->lower=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(lower),30.0f));
 enum ssx3_numeric_order end=ssx3_native_original_compare_f32(p->transition_end,0.0f);
 a->upper=end==SSX3_NUM_LESS?model->source_2c:
  ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(p->transition_end),30.0f));
 double rate=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(p->transition_rate),30.0f);
 a->rate=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(rate,ssx3_native_original_i32_f32(frequency)));
 a->stop_at_end=p->stop_flags!=0;a->keep_final=p->stop_flags<0;
 a->active=0;a->finished=0;a->progress=0.0f;return 0;
}
int ssx3_grid_basic_class3_event(struct ssx3_grid_basic_class3 *a,int32_t event,float value)
{
 if(!a||!a->basic.base.object||!a->basic.base.object->model)return EINVAL;
 if(event!=0x82)return ssx3_grid_basic_common_event(&a->basic,event,value);
 if(a->active||a->finished)return 0;
 if(a->basic.physics_crossing_due)return EBUSY;
 struct ssx3_grid_class4_actor *b=&a->basic.base;
 for(size_t i=0;i<b->part_count;i++)if(b->object->model->model.parts[i].secondary){
  if(!b->motions[i].local_ready)return ENODATA;
 }
 a->previous=b->position_2c;
 for(size_t i=0;i<b->part_count;i++)if(b->object->model->model.parts[i].secondary)
  memcpy(a->snapshot[i],b->motions[i].local_matrix,16*sizeof(float));
 a->active=1;a->progress=a->lower;return 0;
}
int ssx3_grid_basic_class3_update(struct ssx3_grid_basic_class3 *a,int *alive)
{
 if(!a||!alive)return EINVAL;struct ssx3_grid_basic_actor *b=&a->basic;
 b->physics_segments_active=0;b->physics_receipt_count=0;
 uint32_t sentinel=0x501502f9u;memcpy(&b->base.previous_30,&sentinel,4);memcpy(&b->base.previous_34,&sentinel,4);
 *alive=1;if(a->finished)return 0;
 if(!a->active){int ignored=1;return ssx3_grid_basic_update(b,&ignored);}
 if(b->motion.delay<0){b->base.actor.source_flags|=1u;return 0;}
 if(b->motion.delay>0){--b->motion.delay;b->base.actor.source_flags|=1u;return 0;}
 b->base.previous_30=b->base.position_28;b->base.previous_34=b->base.position_28;
 a->progress=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(a->rate),a->progress);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(a->progress,a->upper);
 if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){a->progress=a->upper;
  if(a->stop_at_end)a->finished=1;a->active=0;}
 int e=ssx3_wscript_execute_object_lane5(b->base.script,b->base.object);if(e)return e;
 if(!b->base.actor.bound||!b->base.object||b->base.object->actor!=&b->base.actor){*alive=0;return 0;}
 b->base.actor.source_flags|=1u;return 0;
}

#include "grid/world/world.h"
#include "grid/actors/actor_process.h"
/* Native 4/5 resolve the real object, perform 157780 replacement and then
 * call their complete derived constructor. No object leaves no actor. */
static struct ssx3_grid_object *resolve_target(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,int32_t target)
{
 if(target==-1)return current;uint32_t key;memcpy(&key,&target,4);
 unsigned category=(unsigned char)key;size_t index=key>>8;
 struct ssx3_world_resource_collection *c=category==255?s->world->shared:
  category<s->world->category_count?s->world->categories[category]:NULL;
 return c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
}
static int replace(struct ssx3_grid_object *object,unsigned source_class,int *declined)
{
 *declined=0;if(!object->actor)return 0;
 struct ssx3_grid_actor *old=object->actor;
 if(old->source_class==6||old->source_class==9||old->source_class==22||old->source_class==source_class){*declined=1;return 0;}
 return ssx3_grid_actor_retire(old);
}
int ssx3_grid_script_create_class2(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_basic_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;struct ssx3_grid_object *o=resolve_target(s,current,p->target);if(!o)return 0;
 int declined=0,e=replace(o,2,&declined);if(e||declined)return e;
 struct ssx3_grid_basic_class2 *a=NULL;return ssx3_grid_basic_class2_open(&a,s,o,p);
}
int ssx3_grid_script_create_class3(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_basic_class3_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;struct ssx3_grid_object *o=resolve_target(s,current,p->target);if(!o)return 0;
 int declined=0,e=replace(o,3,&declined);if(e||declined)return e;
 struct ssx3_grid_basic_class3 *a=NULL;return ssx3_grid_basic_class3_open(&a,s,o,p);
}
