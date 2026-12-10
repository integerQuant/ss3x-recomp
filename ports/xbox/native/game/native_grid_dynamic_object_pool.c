#include "native_grid_dynamic_object_pool.h"
#include "native_scene_light_region.h"
#include "native_grid_property.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
/* A cached spatial query can outlive the real pool owner. The clone keeps
 * its object and real source backing alive independently of the free list. */
struct ssx3_grid_dynamic_object_clone {
 struct ssx3_grid_object object;
 struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_grid_object *source;
};
static void destroy_clone(void *owner)
{
 struct ssx3_grid_dynamic_object_clone *clone=owner;
 struct ssx3_grid_object *o=&clone->object;
 if(o->property)ssx3_grid_property_entry_release(o->property);
 if(o->material)--o->material->object_references;
 if(o->model)--o->model->dependent_readers;
 ssx3_grid_object_query_release(clone->source);free(clone);
}
size_t ssx3_grid_dynamic_object_source_loans(const struct ssx3_grid_dynamic_object_pool *p,const struct ssx3_grid_object *object)
{
 if(!p||!p->slots||!object)return 0;size_t count=0;
 for(size_t i=0;i<p->capacity;i++)if(p->slots[i].used&&p->slots[i].clone&&p->slots[i].clone->source==object)++count;
 return count;
}
int ssx3_grid_dynamic_object_pool_open(struct ssx3_grid_dynamic_object_pool *p)
{
 if(!p||p->slots)return EINVAL;
 p->slots=calloc(64,sizeof *p->slots);if(!p->slots)return ENOMEM;
 p->danger_frame_borrowers=0;p->capacity=64;p->category=0x80;p->free_head=-1;
 for(size_t i=0;i<p->capacity;i++){p->slots[i].next=p->free_head;p->free_head=(int32_t)i;}
 return 0;
}
int ssx3_grid_dynamic_object_pool_close(struct ssx3_grid_dynamic_object_pool *p)
{
 if(p&&p->danger_frame_borrowers)return EBUSY;
 if(!p||!p->slots)return EINVAL;
 for(size_t i=0;i<p->capacity;i++)if(p->slots[i].used)return EBUSY;
 free(p->slots);memset(p,0,sizeof *p);return 0;
}
static int clone_at(struct ssx3_grid_dynamic_object_pool *p,
 struct ssx3_grid_object *source,struct ssx3_grid_object **out,int32_t wanted)
{
 if(p&&p->danger_frame_borrowers)return EBUSY;
 if(!p||!p->slots||!source||!out||*out||source->retired||!source->model)return EINVAL;
 if(p->free_head<0)return ENOMEM;
 int32_t previous=-1,index=p->free_head;
 if(wanted>=0){while(index>=0&&index!=wanted){previous=index;index=p->slots[index].next;}if(index<0)return EBUSY;}
 if(source->model->dependent_readers==SIZE_MAX||
    (source->material&&source->material->object_references==SIZE_MAX))return EOVERFLOW;
 struct ssx3_grid_dynamic_object_clone *clone=calloc(1,sizeof *clone);if(!clone)return ENOMEM;
 if(!ssx3_grid_object_query_retain(source)){free(clone);return EBUSY;}
 if(source->property&&!ssx3_grid_property_entry_retain(source->property)){
  ssx3_grid_object_query_release(source);free(clone);return EBUSY;
 }
 ++source->model->dependent_readers;
 if(source->material)++source->material->object_references;
 struct ssx3_grid_dynamic_object_slot *slot=&p->slots[index];
 if(previous<0)p->free_head=slot->next;else p->slots[previous].next=slot->next;slot->next=-1;slot->used=1;slot->clone=clone;
 clone->source=source;clone->lifetime=(struct ssx3_scene_spatial_lifetime){1,destroy_clone,clone};
 struct ssx3_grid_object *o=&clone->object;
 o->box=source->box;o->draw=source->draw;o->model=source->model;o->backend=source->backend;
 o->clone_source=source;o->draw.grid_owner=o;
 o->material=source->material;o->property=source->property;memcpy(o->center_radius,source->center_radius,sizeof o->center_radius);
 o->type=source->type;o->key=source->key;o->word94=source->word94;o->word9c=source->word9c;
 o->actor=source->actor;
 o->draw.lighting_subject.handle=((uint32_t)index<<8)|p->category;
 o->draw.lighting_subject.flags|=0x2000u;o->spatial.kind=o->draw.lighting_subject.flags;o->spatial.lifetime=&clone->lifetime;
 *out=o;return 0;
}
int ssx3_grid_dynamic_object_clone(struct ssx3_grid_dynamic_object_pool *p,struct ssx3_grid_object *source,struct ssx3_grid_object **out)
{return clone_at(p,source,out,-1);}
int ssx3_grid_dynamic_object_clone_handle(struct ssx3_grid_dynamic_object_pool *p,struct ssx3_grid_object *source,uint32_t handle,struct ssx3_grid_object **out)
{
 if(!p||(uint8_t)handle!=p->category||(handle>>8)>=p->capacity)return EINVAL;
 return clone_at(p,source,out,(int32_t)(handle>>8));
}
int ssx3_grid_dynamic_object_controller_clone(struct ssx3_grid_dynamic_object_pool *p,
 struct ssx3_grid_object *source,unsigned index,struct ssx3_grid_object **out)
{
 int e=ssx3_grid_dynamic_object_clone(p,source,out);if(e)return e;
 if(!index){(*out)->draw.lighting_subject.flags=source->draw.lighting_subject.flags;
  (*out)->spatial.kind=(*out)->draw.lighting_subject.flags;}
 else {uint32_t f=(*out)->draw.lighting_subject.flags;
  f=(f&~0x40u)|0x20u;f&=~0x100u;
  (*out)->draw.lighting_subject.flags=f;(*out)->spatial.kind=f;}
 return 0;
}
int ssx3_grid_dynamic_object_release_continue(struct ssx3_grid_dynamic_object_pool *p,
 struct ssx3_grid_object **object,struct ssx3_scene_spatial_owner *scene,int *pending)
{
 if(!pending)return EINVAL;*pending=0;if(p&&p->danger_frame_borrowers)return EBUSY;
 if(!p||!p->slots||!object||!*object||!scene)return EINVAL;
 size_t index;for(index=0;index<p->capacity;index++)if(p->slots[index].clone&&&p->slots[index].clone->object==*object)break;
 if(index==p->capacity||!p->slots[index].used)return EINVAL;
 struct ssx3_grid_dynamic_object_slot *slot=&p->slots[index];struct ssx3_grid_dynamic_object_clone *clone=slot->clone;struct ssx3_grid_object *o=&clone->object;
 if(o->registered){++scene->revision;if(!ssx3_scene_spatial_remove(scene->roots,&o->spatial,0,&o->box))return EIO;o->registered=0;}
 if(o->property_readers||o->query_readers)return EBUSY;
 *object=NULL;slot->clone=NULL;slot->used=0;slot->next=p->free_head;p->free_head=(int32_t)index;o->retired=1;o->actor=NULL;
 struct ssx3_grid_object *source=clone->source;clone->source=NULL;o->clone_source=NULL;ssx3_grid_object_query_release(source);
 ssx3_scene_spatial_lifetime_release(&clone->lifetime);return 0;
}

int ssx3_grid_dynamic_object_release(struct ssx3_grid_dynamic_object_pool *p,struct ssx3_grid_object **object,struct ssx3_scene_spatial_owner *scene)
{int pending=0;return ssx3_grid_dynamic_object_release_continue(p,object,scene,&pending);}

struct ssx3_grid_object *ssx3_grid_dynamic_object_find(struct ssx3_grid_dynamic_object_pool *p,uint32_t key)
{
 if(!p||!p->slots||(uint8_t)key!=p->category)return NULL;
 size_t i=key>>8;if(i>=p->capacity||!p->slots[i].used||!p->slots[i].clone)return NULL;
 return &p->slots[i].clone->object;
}
