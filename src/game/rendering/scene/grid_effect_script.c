#include "rendering/scene/grid_effect_groups.h"
#include "grid/actors/script_actor_ops.h"
#include "rendering/scene/wscript_actor_parameters.h"
#include "grid/world/world.h"
#include "grid/objects/dynamic_object_pool.h"
#include "grid/objects/object.h"
#include <errno.h>
#include <string.h>
int ssx3_grid_script_effect_group_open(const struct ssx3_grid_script_actor_services *s,const struct ssx3_wscript_105_parameters *p)
{
 if(!s||!s->effect_groups||!p)return ENODATA;
 struct ssx3_grid_effect_descriptor descriptor;memcpy(&descriptor,p->preset,sizeof descriptor);
 if(p->slot_index<0)return ERANGE;
 return ssx3_grid_effect_groups_open_slot(s->effect_groups,(unsigned)p->slot_index,&descriptor,p->capacity);
}
int ssx3_grid_script_effect_group_change(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,int32_t group,int32_t selector,int32_t remove)
{
 if(!s||!s->world||!s->effect_groups)return ENODATA;
 struct ssx3_grid_object *o=current;
 if(selector!=-1){uint32_t key;memcpy(&key,&selector,4);unsigned category=(uint8_t)key;size_t index=key>>8;
  if(category==0x80&&(!s->object_pool||!s->object_pool->slots))return ENODATA;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:category<s->world->category_count?s->world->categories[category]:NULL;
  o=s->object_pool&&category==s->object_pool->category?ssx3_grid_dynamic_object_find(s->object_pool,key):
   c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;}
 if(!o)return 0;if(group<0)return ERANGE;
 return remove?ssx3_grid_effect_groups_remove(s->effect_groups,(unsigned)group,o->draw.lighting_subject.handle):
  ssx3_grid_effect_groups_add(s->effect_groups,(unsigned)group,o->draw.lighting_subject.handle);
}
