#ifndef SSX3_NATIVE_GRID_AVALANCHE_RESOURCE_H
#define SSX3_NATIVE_GRID_AVALANCHE_RESOURCE_H
#include "native_world_resource_slots.h"
struct ssx3_avalanche_owner;
struct ssx3_grid_avalanche_resource {unsigned char *bytes;size_t size;};
struct ssx3_grid_avalanche_load {struct ssx3_world_resource_pending pending;struct ssx3_grid_avalanche_resource *owner;int error;};
int ssx3_grid_avalanche_resource_load(struct ssx3_grid_avalanche_load *,struct ssx3_avalanche_owner *,struct ssx3_world_resource_collection *,struct ssx3_world_resource_uses *,uint32_t,const void *,size_t);
int ssx3_grid_avalanche_resource_load_close(struct ssx3_grid_avalanche_load *,struct ssx3_avalanche_owner *);
int ssx3_grid_avalanche_resource_retire(struct ssx3_avalanche_owner *,struct ssx3_world_resource_collection *,struct ssx3_world_resource_uses *,uint32_t);
#endif
