#ifndef SSX3_NATIVE_GRID_DYNAMIC_OBJECT_POOL_H
#define SSX3_NATIVE_GRID_DYNAMIC_OBJECT_POOL_H
#include "grid/objects/object.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_scene_spatial_owner;
struct ssx3_grid_dynamic_object_clone;
struct ssx3_grid_dynamic_object_slot {
 struct ssx3_grid_dynamic_object_clone *clone;
 int32_t next;unsigned used;
};
/* GameModule+88, Source CCC0B → 1D7730(0x80,64). The free list and
 * category-derived handles belong to the process, not a query cache. */
struct ssx3_grid_dynamic_object_pool {
 struct ssx3_grid_dynamic_object_slot *slots;size_t capacity;
 int32_t free_head;uint8_t category;unsigned danger_frame_borrowers;
};
int ssx3_grid_dynamic_object_pool_open(struct ssx3_grid_dynamic_object_pool *);
struct ssx3_grid_object *ssx3_grid_dynamic_object_find(struct ssx3_grid_dynamic_object_pool *,uint32_t);
int ssx3_grid_dynamic_object_pool_close(struct ssx3_grid_dynamic_object_pool *);
/* 1D6690 + 1D6790: allocate from the real free list and copy the live
 * object fields, retaining its actual model/material backing via source. */
int ssx3_grid_dynamic_object_clone(struct ssx3_grid_dynamic_object_pool *,
 struct ssx3_grid_object *,struct ssx3_grid_object **);
/* 1E7A50: clone zero keeps copied flags; later copies replace 0x40 with
 * 0x20 and clear the object's current-set membership bit. */
int ssx3_grid_dynamic_object_controller_clone(struct ssx3_grid_dynamic_object_pool *,
 struct ssx3_grid_object *,unsigned index,struct ssx3_grid_object **);
/* 1D6780: return the real slot only after its spatial and query owners end. */
int ssx3_grid_dynamic_object_release_continue(struct ssx3_grid_dynamic_object_pool *,struct ssx3_grid_object **,struct ssx3_scene_spatial_owner *,int *);
int ssx3_grid_dynamic_object_release(struct ssx3_grid_dynamic_object_pool *,
 struct ssx3_grid_object **,struct ssx3_scene_spatial_owner *);
size_t ssx3_grid_dynamic_object_source_loans(const struct ssx3_grid_dynamic_object_pool *,const struct ssx3_grid_object *);
int ssx3_grid_dynamic_object_clone_handle(struct ssx3_grid_dynamic_object_pool *,struct ssx3_grid_object *,uint32_t,struct ssx3_grid_object **);
#endif
