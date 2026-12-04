#include "native_grid_basic_owner.h"
#include "native_grid_actor_process.h"
#include "native_grid_script_actor_ops.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_game_process_context.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <string.h>
static float divide(float a,float b)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(a),b));}
/* 1E32B0 after the actual shared 1EC4F0 allocation. */
int ssx3_grid_basic_open_derived(struct ssx3_grid_basic_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_basic_parameters *p,size_t allocation_size,unsigned source_class)
{
 if(!out||*out||!s||!s->process||!object||!p||allocation_size<sizeof(struct ssx3_grid_basic_actor))return EINVAL;
 int32_t frequency;int e=ssx3_native_game_process_frequency(s->process,&frequency);if(e)return e;
 struct ssx3_grid_class4_actor *base=NULL;
 e=ssx3_grid_animated_base_open(&base,s,object,allocation_size,SSX3_GRID_ACTOR_BASIC,source_class,p->force_object_flag!=0);if(e)return e;
 struct ssx3_grid_basic_actor *a=(void *)base;*out=a;base->actor.basic=a;
 float initial=base->position_28,upper=object->model->model.source_2c;
 a->motion.mode=(int16_t)p->mode;a->motion.lower=initial;a->motion.upper=upper;
 if(ssx3_native_original_compare_f32(p->lower,0.0f)!=SSX3_NUM_LESS)a->motion.lower=divide(p->lower,30.0f);
 if(ssx3_native_original_compare_f32(p->upper,0.0f)!=SSX3_NUM_LESS)a->motion.upper=divide(p->upper,30.0f);
 float start=a->motion.lower;
 if(ssx3_native_original_compare_f32(p->start,0.0f)!=SSX3_NUM_LESS)start=divide(p->start,30.0f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(start,a->motion.lower);
 if(order==SSX3_NUM_LESS)start=a->motion.lower;
 if(ssx3_native_original_compare_f32(start,a->motion.upper)==SSX3_NUM_GREATER)start=a->motion.upper;
 if(p->random_start)start=ssx3_native_pc24_store_extended(ssx3_game_random_range(&s->process->gameplay_random,a->motion.lower,a->motion.upper));
 base->position_28=base->position_2c=start;
 double speed=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(p->speed),30.0f);
 if(ssx3_native_original_compare_f32(p->speed_range,0.0f)!=SSX3_NUM_EQUAL){
  float mean=ssx3_native_pc24_store_extended(speed),range=divide(p->speed_range,30.0f);
  double value=ssx3_game_random_range(&s->process->gameplay_random,-1.0f,1.0f);
  float chosen=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_extended(value,range),mean));
  speed=ssx3_native_pc24_load_extended(chosen);
 }
 a->motion.step=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(speed,ssx3_native_original_i32_f32(frequency)));
 if(p->direction==1)a->motion.step=ssx3_native_original_negate_f32(a->motion.step);
 a->motion.enabled=1;a->motion.finished=0;a->motion.delay=0;base->actor.source_flags|=1u;
 return 0;
}
int ssx3_grid_basic_open(struct ssx3_grid_basic_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_basic_parameters *p)
{return ssx3_grid_basic_open_derived(out,s,object,p,sizeof(struct ssx3_grid_basic_actor),1);}
int ssx3_wscript_execute_object_lane5(struct ssx3_wscript_process *,struct ssx3_grid_object *);
int ssx3_wscript_object_controller_finish(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
/* 1E34C0, called by the shared 1DC9B0 actor frame. */
int ssx3_grid_basic_update(struct ssx3_grid_basic_actor *a,int *alive)
{
 if(!a||!alive||!a->base.object||!a->base.script)return EINVAL;
 struct ssx3_grid_class4_actor *b=&a->base;uint32_t bits=0x501502f9u;
 memcpy(&b->previous_30,&bits,4);memcpy(&b->previous_34,&bits,4);
 *alive=1;if(a->motion.finished)return 0;
 if(a->motion.enabled&&a->motion.delay>=0){
  if(a->motion.delay>0)--a->motion.delay;
  else {
   b->previous_30=b->position_28;
   ssx3_grid_basic_motion_step(&a->motion,&b->position_28,&b->previous_34);
   int e=ssx3_wscript_execute_object_lane5(b->script,b->object);if(e)return e;
   if(!b->actor.bound||!b->object||b->object->actor!=&b->actor){*alive=0;return 0;}
  }
 }
 b->actor.source_flags|=1u;b->position_2c=b->position_28;
 if(a->motion.finished){int handled=0;int e=ssx3_wscript_object_controller_finish(b->script,b->object,&handled);if(e)return e;*alive=0;}
 return 0;
}
/* 15AEB0 native 3: resolve the actual current or explicitly selected object. */
int ssx3_grid_script_create_basic(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_basic_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;
 struct ssx3_grid_object *object=current;
 if(p->target!=-1){uint32_t selector;memcpy(&selector,&p->target,4);unsigned category=(unsigned char)selector;size_t index=selector>>8;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:
   category<s->world->category_count?s->world->categories[category]:NULL;
  object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;}
 if(!object)return 0;
 if(object->actor){struct ssx3_grid_actor *old=object->actor;
  if(old->source_class==6||old->source_class==9||old->source_class==22||old->source_class==1)return 0;
  int e=ssx3_grid_actor_retire(old);if(e)return e;}
 struct ssx3_grid_basic_actor *actor=NULL;return ssx3_grid_basic_open(&actor,s,object,p);
}
