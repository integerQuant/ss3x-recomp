#ifndef SSX3_NATIVE_GRID_LIGHT_H
#define SSX3_NATIVE_GRID_LIGHT_H
#include "native_scene_light_weight.h"
#include "native_scene_light_region.h"
/* Kind 6 owns this allocation. Actual cached region queries borrow its
 * embedded light until they rebuild or close, including after tree removal. */
struct ssx3_grid_light {
 struct ssx3_scene_light light;
 struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_scene_spatial_box box;
 uint32_t flags;
 unsigned registered,removal_started,ready;
};
/* 1A6AB2/1A7120: publish the allocation to the caller before insertion so
 * that a later native tree-allocation failure retains its real cleanup owner. */
int ssx3_grid_light_open(struct ssx3_grid_light **,const void *,size_t,
 struct ssx3_scene_spatial_owner *);
/* 1A656A/1A7160 removes eligible lights, then drops this resource's ownership.
 * Query loans release the final allocation independently. */
int ssx3_grid_light_close(struct ssx3_grid_light **,struct ssx3_scene_spatial_owner *);
#endif
