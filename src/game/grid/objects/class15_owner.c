#include "grid/objects/class15_owner.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/actors/actor_process.h"
#include "grid/class4/activation.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "services/numeric/renderer_numeric.h"
#include "replay/replay_frames.h"
#include "replay/grid_replay_object.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static void destroy(void *owner)
{
 struct ssx3_grid_class15_actor *a=owner;
 ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 if(a->object)ssx3_grid_object_query_release(a->object);
 free(a);
}
int ssx3_grid_class15_open(struct ssx3_grid_class15_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_class15_parameters *p)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->render||!object||!object->model||object->actor||!p)return EINVAL;
 struct ssx3_grid_class15_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.destroy=destroy;a->lifetime.owner=a;
 int e;
 if(!ssx3_grid_object_query_retain(object)){free(a);return EBUSY;}
 a->object=object;a->render=s->render;*out=a;
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,15);if(e)goto fail;
 a->actor.lifetime=&a->lifetime;a->actor.kind=SSX3_GRID_ACTOR_CLASS15;a->actor.class15=a;
 a->actor.object=object;a->actor.bound=1;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){
  e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto fail;
 }
 a->magnitude=p->magnitude;a->step[0]=p->step[0];a->step[1]=p->step[1];
 for(unsigned i=0;i<8;i++)a->flags[i]=(uint8_t)p->flags[i];
 uint32_t f=(object->draw.lighting_subject.flags&~2u)|4u;
 object->draw.lighting_subject.flags=f;object->spatial.kind=f;return 0;
 fail:*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
/* 1DD490 wraps once after each original F32 update. */
int ssx3_grid_class15_frame(struct ssx3_grid_class15_actor *a)
{
 if(!a||!a->actor.bound)return EINVAL;
 for(unsigned i=0;i<2;i++)a->angle[i]=ssx3_native_original_add_f32(a->step[i],a->angle[i]);
 for(unsigned i=0;i<2;i++){
  float value=a->angle[i];
  enum ssx3_numeric_order high=ssx3_native_original_compare_f32(value,1.0f);
  enum ssx3_numeric_order low=ssx3_native_original_compare_f32(value,-1.0f);
  if(high==SSX3_NUM_GREATER)value=ssx3_native_original_sub_f32(value,1.0f);
  else if(low==SSX3_NUM_LESS)value=ssx3_native_original_add_f32(value,1.0f);
  a->angle[i]=value;
 }
 return 0;
}
int ssx3_grid_class15_close(struct ssx3_grid_class15_actor **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_grid_class15_actor *a=*slot;int admission=ssx3_grid_actor_retire_admit(&a->actor);if(admission)return admission;
 ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 struct ssx3_grid_object *object=a->object;a->object=NULL;ssx3_grid_object_query_release(object);
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return 0;
}
int ssx3_grid_script_create_class15(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_class15_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;
 struct ssx3_grid_object *object=current;
 if(p->target!=-1){uint32_t selector;memcpy(&selector,&p->target,4);unsigned category=(unsigned char)selector;size_t index=selector>>8;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:
   category<s->world->category_count?s->world->categories[category]:NULL;
  object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;}
 if(!object)return 0;
 if(object->actor){struct ssx3_grid_actor *old=object->actor;
  if(old->source_class==6||old->source_class==9||old->source_class==22||old->source_class==15)return 0;
  int e=ssx3_grid_actor_retire(old);if(e)return e;}
 struct ssx3_grid_class15_actor *a=NULL;return ssx3_grid_class15_open(&a,s,object,p);
}

static void class15_word(unsigned char *p,uint32_t value)
{p[0]=(unsigned char)value;p[1]=(unsigned char)(value>>8);p[2]=(unsigned char)(value>>16);p[3]=(unsigned char)(value>>24);}
static uint32_t class15_read_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void class15_scalar(unsigned char *p,const void *value)
{uint32_t bits;memcpy(&bits,value,4);class15_word(p,bits);}
static void class15_read_scalar(void *out,const unsigned char *p)
{uint32_t bits=class15_read_word(p);memcpy(out,&bits,4);}
int ssx3_grid_class15_replay_write(const struct ssx3_grid_class15_actor *a,struct ssx3_replay_frame *f)
{
 if(!a||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!a->actor.bound||a->actor.source_class!=15||a->actor.kind!=SSX3_GRID_ACTOR_CLASS15)return EINVAL;
 if(!a->object||a->actor.object!=a->object||a->object->actor!=&a->actor||a->object->retired)return ENODATA;
 unsigned char record[60]={0};class15_word(record,15u|((uint32_t)a->actor.source_flags<<16));class15_word(record+4,a->actor.source_id);
 class15_word(record+8,a->object->draw.lighting_subject.handle);class15_word(record+12,a->object->draw.lighting_subject.flags);
 class15_scalar(record+16,&a->magnitude);memcpy(record+20,a->flags,8);
 for(unsigned i=0;i<2;i++){class15_scalar(record+44+4*i,&a->step[i]);class15_scalar(record+52+4*i,&a->angle[i]);}
 return ssx3_replay_frame_write(f,record,sizeof record);
}
int ssx3_grid_class15_replay_restore(struct ssx3_grid_class15_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f)
{
 if(!out||*out||!s||!s->world||!s->actors||!s->actors->changes||!s->render||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(bucket!=1||s->world->closing)return EBUSY;
 unsigned char record[60];int e=ssx3_replay_frame_read(f,record,sizeof record);if(e)return e;
 uint32_t type=class15_read_word(record);if((type&0xffffu)!=15)return EINVAL;
 struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,class15_read_word(record+8));
 if(!object||!object->model)return ENODATA;if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 struct ssx3_grid_class15_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.destroy=destroy;a->lifetime.owner=a;
 if(!ssx3_grid_object_query_retain(object)){free(a);return EBUSY;}a->object=object;a->render=s->render;
 e=ssx3_grid_actor_process_restore(s->actors,&a->actor,bucket,15,class15_read_word(record+4));if(e){ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.lifetime=&a->lifetime;a->actor.kind=SSX3_GRID_ACTOR_CLASS15;a->actor.class15=a;a->actor.object=object;a->actor.bound=1;
 a->actor.source_flags=(unsigned short)(type>>16);object->actor=&a->actor;
 uint32_t old=object->draw.lighting_subject.flags,flags=class15_read_word(record+12);
 object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);object->spatial.kind=object->draw.lighting_subject.flags;
 class15_read_scalar(&a->magnitude,record+16);memcpy(a->flags,record+20,8);
 for(unsigned i=0;i<2;i++){class15_read_scalar(&a->step[i],record+44+4*i);class15_read_scalar(&a->angle[i],record+52+4*i);}
 *out=a;return 0;
}
