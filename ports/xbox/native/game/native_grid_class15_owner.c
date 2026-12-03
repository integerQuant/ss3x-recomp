#include "native_grid_class15_owner.h"
#include "native_grid_script_actor_ops.h"
#include "native_grid_actor_process.h"
#include "native_grid_class4_activation.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_renderer_numeric.h"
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
