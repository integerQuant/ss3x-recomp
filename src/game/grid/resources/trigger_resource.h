#ifndef SSX3_NATIVE_GRID_TRIGGER_RESOURCE_H
#define SSX3_NATIVE_GRID_TRIGGER_RESOURCE_H
#include "scene/assets/world_resource_slots.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_player_course_trigger;struct ssx3_gameplay_world;
struct ssx3_grid_trigger_resource {void *bytes;size_t size;};
struct ssx3_grid_trigger_load {struct ssx3_world_resource_pending pending;struct ssx3_grid_trigger_resource *owner;int error;};
int ssx3_grid_trigger_resource_load(struct ssx3_grid_trigger_load *,struct ssx3_player_course_trigger *,struct ssx3_gameplay_world *,struct ssx3_world_resource_collection *,struct ssx3_world_resource_uses *,uint32_t,const void *,size_t);
int ssx3_grid_trigger_resource_load_close(struct ssx3_grid_trigger_load *);
int ssx3_grid_trigger_resource_retire(struct ssx3_world_resource_collection *,struct ssx3_world_resource_uses *,uint32_t);
#endif
