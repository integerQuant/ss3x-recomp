#include "grid/actors/actor_timing.h"
#include "grid/class4/owner.h"
#include "grid/objects/basic_owner.h"
#include "grid/objects/basic_variant.h"
#include "replay/grid_replay_object.h"
#include "replay/grid_basic_replay.h"
#include "replay/replay_frames.h"
#include "replay/grid_basic_replay_prefix.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "grid/actors/actor_process.h"
#include "services/process/game_process_context.h"
#include "scripts/world/process.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static void destroy(void *owner)
{
 struct ssx3_grid_class4_actor *a=owner;
 ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 if(a->object)ssx3_grid_object_query_release(a->object);
 if(a->script)ssx3_wscript_actor_release(a->script);
 free(a->motions);free(a->part_world);free(a->part_velocity);free(a);
}
static float divided(float value,float denominator)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(value),denominator));}
int ssx3_grid_animated_base_open(struct ssx3_grid_class4_actor **out,
 const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_object *object,
 size_t allocation_size,enum ssx3_grid_actor_kind kind,unsigned source_class,int force_object_flag)
{
 if(!out||*out||!s||!s->world||!s->scene||!s->actors||!s->actors->changes||!s->render||!s->process||!s->script||
    !object||!object->model||object->actor||allocation_size<sizeof(struct ssx3_grid_class4_actor))return EINVAL;
 int e;
 const struct ssx3_patch_model *model=&object->model->model;
 if(model->part_count<0||(size_t)model->part_count>model->part_capacity||(!model->parts&&model->part_count))return EINVAL;
 struct ssx3_grid_class4_actor *a=calloc(1,allocation_size);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.destroy=destroy;a->lifetime.owner=a;a->scene=s->scene;
 a->process=s->process;a->render=s->render;
 e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}
 a->object=object;*out=a;
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,source_class);if(e)goto fail;
 a->actor.lifetime=&a->lifetime;a->actor.kind=kind;a->actor.object=object;if(kind==SSX3_GRID_ACTOR_CLASS4)a->actor.class4=a;a->actor.bound=1;
 a->actor.source_flags|=1u;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){
  e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto fail;
 }
 a->part_count=(size_t)model->part_count;
 if(a->part_count){
  if(a->part_count>SIZE_MAX/sizeof *a->motions||a->part_count>SIZE_MAX/sizeof *a->part_world||a->part_count>SIZE_MAX/sizeof *a->part_velocity){e=EOVERFLOW;goto fail;}
  a->motions=calloc(a->part_count,sizeof *a->motions);a->part_world=calloc(a->part_count,sizeof *a->part_world);a->part_velocity=calloc(a->part_count,sizeof *a->part_velocity);
  if(!a->motions||!a->part_world||!a->part_velocity){e=ENOMEM;goto fail;}
 }
 float initial=0;int first=1;
 for(size_t i=0;i<a->part_count;i++)if(model->parts[i].secondary){
  const struct ssx3_patch_motion_secondary *sec=model->parts[i].secondary;
  e=ssx3_grid_class4_motion_bind(&a->motions[i],sec);if(e)goto fail;
  if(first){
   if(sec->curve_count&&sec->curves&&sec->curves[0].count&&sec->curves[0].knots)initial=sec->curves[0].knots[0].values[4];
   first=0;
  }
 }
 a->position_28=a->position_2c=initial;
 {uint32_t bits=0x501502f9u;memcpy(&a->previous_30,&bits,4);memcpy(&a->previous_34,&bits,4);}
 a->changed=1;
 if(force_object_flag||(object->draw.lighting_subject.flags&1u)){uint32_t f=object->draw.lighting_subject.flags;f=(f&~2u)|4u;
  object->draw.lighting_subject.flags=f;object->spatial.kind=f;}
 for(size_t i=0;i<a->part_count;i++)if(a->motions[i].secondary){
  e=ssx3_grid_class4_motion_pose(&a->motions[i],a->position_2c,a->part_world[i]);if(e)goto fail;
 }
 return 0;
 fail:*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
int ssx3_grid_class4_open(struct ssx3_grid_class4_actor **out,
 const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_object *object,
 const struct ssx3_grid_script_class4_parameters *p)
{
 if(!p||!s||!s->process)return EINVAL;
 int32_t frequency;int e=ssx3_native_game_process_frequency(s->process,&frequency);if(e)return e;
 e=ssx3_grid_animated_base_open(out,s,object,sizeof **out,SSX3_GRID_ACTOR_CLASS4,4,0);if(e)return e;
 struct ssx3_grid_class4_actor *a=*out;const struct ssx3_patch_model *model=&object->model->model;
 float initial=a->position_28;
 a->lower_5c=initial;a->upper_60=model->source_2c;
 if(ssx3_native_original_compare_f32(p->value_8,0)!=SSX3_NUM_LESS)a->lower_5c=divided(p->value_8,30.0f);
 if(ssx3_native_original_compare_f32(p->value_9,0)!=SSX3_NUM_LESS)a->upper_60=divided(p->value_9,30.0f);
 a->mode_58=p->value_2;a->scale_54=ssx3_native_original_mul_f32(p->value_1,0x1.0c6f7ap-20f);
 double limit=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(p->value_3),30.0f);
 a->limit_64=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(limit,ssx3_native_original_i32_f32(frequency)));
 a->mask_78=(uint32_t)p->value_7;a->value_70=divided(p->value_5,30.0f);
 a->value_68=p->value_6;a->value_6c=p->value_4;a->dirty=1;
 return 0;
}
int ssx3_grid_script_create_class4(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_script_class4_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;
 struct ssx3_grid_object *object=current;
 if(p->target!=-1){
  uint32_t selector;memcpy(&selector,&p->target,4);unsigned category=(unsigned char)selector;size_t index=selector>>8;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:
   (category<s->world->category_count?s->world->categories[category]:NULL);
  object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
 }
 if(!object)return 0;
 if(object->actor){
  struct ssx3_grid_actor *old=object->actor;
  if(old->source_class==6||old->source_class==9||old->source_class==22)return 0;
  if(old->kind==SSX3_GRID_ACTOR_CLASS4)return 0;
  int e=ssx3_grid_actor_retire(old);if(e)return e;
 }
 struct ssx3_grid_class4_actor *owner=NULL;return ssx3_grid_class4_open(&owner,s,object,p);
}

int ssx3_grid_basic_replay_open(struct ssx3_grid_basic_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,const struct ssx3_grid_basic_replay_prefix *p)
{
 if(s&&s->actors&&s->actors->physics_rate)return EBUSY;
 if(!out||*out||!s||!s->world||!s->scene||!s->actors||!s->actors->changes||!s->render||!s->process||!s->script||!p)return EINVAL;
 unsigned cls=p->type&0xffffu;if(cls<1||cls>3)return EINVAL;
 struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,p->object);
 if(!object||!object->model)return ENODATA;if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 const struct ssx3_patch_model *model=&object->model->model;
 if(model->part_count<0||(size_t)model->part_count>model->part_capacity||(!model->parts&&model->part_count))return EINVAL;
 size_t parts=(size_t)model->part_count,allocation=cls==1?sizeof(struct ssx3_grid_basic_actor):cls==2?sizeof(struct ssx3_grid_basic_class2):sizeof(struct ssx3_grid_basic_class3);
 if(cls==3){if(parts>(SIZE_MAX-allocation)/sizeof(float[16]))return EOVERFLOW;allocation+=parts*sizeof(float[16]);}
 struct ssx3_grid_basic_actor *b=calloc(1,allocation);if(!b)return ENOMEM;struct ssx3_grid_class4_actor *a=&b->base;
 if(cls==3)((struct ssx3_grid_basic_class3 *)b)->snapshot=parts?(float (*)[16])((struct ssx3_grid_basic_class3 *)b+1):NULL;
 a->lifetime.references=1;a->lifetime.destroy=destroy;a->lifetime.owner=a;a->scene=s->scene;a->process=s->process;a->render=s->render;
 int e=ssx3_wscript_actor_acquire(s->script);if(e){free(b);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(b);return EBUSY;}a->object=object;
 e=ssx3_grid_actor_process_restore(s->actors,&a->actor,bucket,cls,p->id);if(e){ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.lifetime=&a->lifetime;a->actor.kind=SSX3_GRID_ACTOR_BASIC;a->actor.basic=b;a->actor.object=object;a->actor.bound=1;
 a->actor.source_flags=(uint16_t)(p->type>>16);a->actor.draw_blend=p->blend;a->countdown_1c=p->countdown;a->source_suppress_draw=p->suppress;
 object->actor=&a->actor;uint32_t old=object->draw.lighting_subject.flags;object->draw.lighting_subject.flags=old^((p->flags^old)&0xfcffu);
 object->spatial.kind=object->draw.lighting_subject.flags;
 a->part_count=parts;*out=b;return 0;
}
int ssx3_grid_basic_replay_finish(struct ssx3_grid_basic_actor *b,const struct ssx3_grid_basic_replay_suffix *p)
{
 if(!b||!p||!b->base.object||!b->base.object->model||p->receipt_count>17)return EINVAL;
 struct ssx3_grid_class4_actor *a=&b->base;
 if(b->physics_receipt_borrowed||b->physics_started||b->physics_segments_active)return EBUSY;
 if(a->actor.process&&a->actor.process->physics_rate)return EBUSY;
 if(a->motions||a->part_world||a->part_velocity)return EBUSY;
 const struct ssx3_patch_model *model=&a->object->model->model;
 if(model->part_count<0||(size_t)model->part_count>model->part_capacity||(!model->parts&&model->part_count))return EINVAL;
 a->part_count=(size_t)model->part_count;
 if(a->part_count){if(a->part_count>SIZE_MAX/sizeof *a->motions||a->part_count>SIZE_MAX/sizeof *a->part_world||a->part_count>SIZE_MAX/sizeof *a->part_velocity)return EOVERFLOW;
  a->motions=calloc(a->part_count,sizeof *a->motions);a->part_world=calloc(a->part_count,sizeof *a->part_world);a->part_velocity=calloc(a->part_count,sizeof *a->part_velocity);
  if(!a->motions||!a->part_world||!a->part_velocity)return ENOMEM;}
 for(size_t i=0;i<a->part_count;i++)if(model->parts[i].secondary){int e=ssx3_grid_class4_motion_bind(&a->motions[i],model->parts[i].secondary);if(e)return e;}
 a->position_28=p->position;a->position_2c=p->previous_position;a->previous_30=p->previous_a;a->previous_34=p->previous_b;a->changed=1;
 b->motion.mode=p->mode;b->motion.enabled=p->enabled;b->motion.finished=p->finished;b->motion.delay=p->delay;b->motion.step=p->step;b->motion.lower=p->lower;b->motion.upper=p->upper;
 for(size_t i=0;i<a->part_count;i++)if(a->motions[i].secondary){int e=ssx3_grid_class4_motion_pose(&a->motions[i],a->position_2c,a->part_world[i]);if(e)return e;}
 if(p->receipt_count){
  memcpy(b->physics_receipt,p->receipts,p->receipt_count*sizeof p->receipts[0]);
  b->physics_receipt_count=p->receipt_count;b->physics_segments_active=1;
 }
 return 0;
}

static uint32_t class4_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void class4_put(unsigned char *p,uint32_t v)
{p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);}
static void class4_put_value(unsigned char *p,const void *v)
{uint32_t x;memcpy(&x,v,4);class4_put(p,x);}
static void class4_get_value(void *v,const unsigned char *p)
{uint32_t x=class4_word(p);memcpy(v,&x,4);}
int ssx3_grid_class4_replay_write(const struct ssx3_grid_class4_actor *a,const struct ssx3_grid_world *w,struct ssx3_replay_frame *f)
{
 if(!a||!w||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!a->actor.bound||a->actor.kind!=SSX3_GRID_ACTOR_CLASS4||a->actor.source_class!=4||!a->object||a->actor.object!=a->object)return EINVAL;
 if(a->actor.process&&a->actor.process->physics_rate&&!ssx3_grid_timing_writing(a->actor.process,f))return EBUSY;
 if(a->pending_controller||a->controller_error||a->update_failure)return EBUSY;
 unsigned char prefix[26]={0},tail[69]={0};class4_put(prefix,4u|((uint32_t)a->actor.source_flags<<16));class4_put(prefix+4,a->actor.source_id);
 class4_put(prefix+8,a->object->draw.lighting_subject.handle);class4_put(prefix+12,a->object->draw.lighting_subject.flags);
 class4_put_value(prefix+16,&a->countdown_1c);class4_put_value(prefix+20,&a->actor.draw_blend);prefix[24]=a->source_suppress_draw;prefix[25]=a->attachments!=NULL;
 class4_put_value(tail,&a->position_28);class4_put_value(tail+4,&a->position_2c);class4_put_value(tail+8,&a->previous_30);class4_put_value(tail+12,&a->previous_34);
 tail[16]=(uint8_t)a->changed;memcpy(tail+17,a->replay_padding_39,3);
 const void *fields[12]={&a->force_4c,&a->velocity_50,&a->scale_54,&a->mode_58,&a->lower_5c,&a->upper_60,&a->limit_64,&a->value_68,&a->value_6c,&a->value_70,&a->acceleration_74,&a->mask_78};
 for(unsigned i=0;i<12;i++)class4_put_value(tail+21+4*i,fields[i]);
 int e=ssx3_replay_frame_write(f,prefix,sizeof prefix);if(e)return e;
 if(a->attachments){e=ssx3_grid_replay_attachments_write(a->attachments,a->object,w,f);if(e)return e;}
 return ssx3_replay_frame_write(f,tail,sizeof tail);
}
static int class4_replay_begin(struct ssx3_grid_class4_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{
 if(!out||*out||!s||!s->world||!s->scene||!s->actors||!s->actors->changes||!s->render||!s->process||!s->script||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char prefix[26];int e=ssx3_replay_frame_read(f,prefix,sizeof prefix);if(e)return e;
 uint32_t type=class4_word(prefix),id=class4_word(prefix+4),selector=class4_word(prefix+8),flags=class4_word(prefix+12);
 if((type&0xffffu)!=4)return EINVAL;struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,selector);
 if(!object||!object->model)return ENODATA;if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 const struct ssx3_patch_model *model=&object->model->model;
 if(model->part_count<0||(size_t)model->part_count>model->part_capacity||(!model->parts&&model->part_count))return EINVAL;
 struct ssx3_grid_class4_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;a->part_count=(size_t)model->part_count;
 a->lifetime.references=1;a->lifetime.destroy=destroy;a->lifetime.owner=a;a->scene=s->scene;a->process=s->process;a->render=s->render;
 e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}a->object=object;
 e=ssx3_grid_actor_process_restore(s->actors,&a->actor,bucket,4,id);if(e){ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.lifetime=&a->lifetime;a->actor.kind=SSX3_GRID_ACTOR_CLASS4;a->actor.class4=a;a->actor.object=object;a->actor.bound=1;
 a->actor.source_flags=(uint16_t)(type>>16);class4_get_value(&a->countdown_1c,prefix+16);class4_get_value(&a->actor.draw_blend,prefix+20);a->source_suppress_draw=prefix[24];
 object->actor=&a->actor;uint32_t old=object->draw.lighting_subject.flags;object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);object->spatial.kind=object->draw.lighting_subject.flags;*out=a;
 stage->attached=prefix[25];
 if(stage->attached){e=ssx3_grid_replay_attachments_restore_begin(&a->attachments,&a->pending_controller,&a->actor,object,s,f,&stage->attachments);if(e)return e;}
 return 0;
}
static int class4_replay_finish(struct ssx3_grid_class4_actor *a,const struct ssx3_grid_script_actor_services *s,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{
 unsigned char tail[69];int e;const struct ssx3_patch_model *model=&a->object->model->model;
 if(stage->attached){e=ssx3_grid_replay_attachments_restore_finish(a->attachments,a->object,s,f,&stage->attachments);if(e)return e;}
 e=ssx3_replay_frame_read(f,tail,sizeof tail);if(e)return e;
 class4_get_value(&a->position_28,tail);class4_get_value(&a->position_2c,tail+4);class4_get_value(&a->previous_30,tail+8);class4_get_value(&a->previous_34,tail+12);
 a->changed=1;memcpy(a->replay_padding_39,tail+17,3);
 void *fields[12]={&a->force_4c,&a->velocity_50,&a->scale_54,&a->mode_58,&a->lower_5c,&a->upper_60,&a->limit_64,&a->value_68,&a->value_6c,&a->value_70,&a->acceleration_74,&a->mask_78};
 for(unsigned i=0;i<12;i++)class4_get_value(fields[i],tail+21+4*i);a->actor.source_flags|=1u;
 if(a->part_count){if(a->part_count>SIZE_MAX/sizeof *a->motions||a->part_count>SIZE_MAX/sizeof *a->part_world||a->part_count>SIZE_MAX/sizeof *a->part_velocity)return EOVERFLOW;
  a->motions=calloc(a->part_count,sizeof *a->motions);a->part_world=calloc(a->part_count,sizeof *a->part_world);a->part_velocity=calloc(a->part_count,sizeof *a->part_velocity);
  if(!a->motions||!a->part_world||!a->part_velocity)return ENOMEM;}
 for(size_t i=0;i<a->part_count;i++)if(model->parts[i].secondary){e=ssx3_grid_class4_motion_bind(&a->motions[i],model->parts[i].secondary);if(e)return e;
  e=ssx3_grid_class4_motion_pose(&a->motions[i],a->position_2c,a->part_world[i]);if(e)return e;}
 return 0;
}
int ssx3_grid_class4_replay_restore_begin(struct ssx3_grid_class4_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{
 if(!stage)return EINVAL;if(s&&s->actors&&s->actors->physics_rate)return EBUSY;if(stage->stage)return stage->error?stage->error:EBUSY;stage->stage=1;
 int e=class4_replay_begin(out,s,bucket,f,stage);if(e)return stage->error=e;stage->stage=2;return 0;
}
int ssx3_grid_class4_replay_restore_finish(struct ssx3_grid_class4_actor *a,const struct ssx3_grid_script_actor_services *s,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{
 if(!a||!a->object||!a->object->model||!s||!f||!stage)return EINVAL;if(s->actors&&s->actors->physics_rate)return EBUSY;if(stage->error)return stage->error;if(stage->stage!=2)return EINVAL;stage->stage=3;
 int e=class4_replay_finish(a,s,f,stage);if(e)return stage->error=e;stage->stage=4;return 0;
}
int ssx3_grid_class4_replay_restore(struct ssx3_grid_class4_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f)
{
 struct ssx3_grid_replay_actor_stage stage={0};int e=ssx3_grid_class4_replay_restore_begin(out,s,bucket,f,&stage);if(e)return e;
 return ssx3_grid_class4_replay_restore_finish(*out,s,f,&stage);
}
