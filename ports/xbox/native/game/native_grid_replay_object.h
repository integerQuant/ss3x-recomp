#ifndef SSX3_NATIVE_GRID_REPLAY_OBJECT_H
#define SSX3_NATIVE_GRID_REPLAY_OBJECT_H
#include "native_grid_world.h"
#include "native_grid_dynamic_object_pool.h"
static inline struct ssx3_grid_object *ssx3_grid_replay_object(struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool *pool,uint32_t handle)
{
 if(!world)return NULL;unsigned category=(unsigned char)handle;size_t index=handle>>8;
 if(pool&&category==pool->category)return ssx3_grid_dynamic_object_find(pool,handle);
 struct ssx3_world_resource_collection *c=category==255?world->shared:category<world->category_count?world->categories[category]:NULL;
 return c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
}
#endif
