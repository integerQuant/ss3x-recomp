#ifndef SSX3_NATIVE_GRID_METADATA_PARENT_H
#define SSX3_NATIVE_GRID_METADATA_PARENT_H
#include <stddef.h>
#include <stdint.h>
#include "grid/resources/metadata.h"
struct ssx3_grid_descriptor;
struct ssx3_world_section_maps;
struct ssx3_grid_metadata_retired;
struct ssx3_grid_metadata_slot {uint16_t state,borrowed;int32_t request;int failure;struct ssx3_grid_metadata *value;};
/* Typed 1A6120 owner embedded in the eventual 1A2570 parent. Detached bodies
 * remain actual owned data until the objects borrowing their nodes retire. */
struct ssx3_grid_metadata_parent {
 struct ssx3_grid_world *world;const struct ssx3_grid_descriptor *descriptor;
 struct ssx3_world_section_maps *maps;
 struct ssx3_grid_metadata_slot *slots;size_t count;
 struct ssx3_grid_metadata_retired *retired;
};
int ssx3_grid_metadata_parent_open(struct ssx3_grid_metadata_parent *,struct ssx3_grid_world *,const struct ssx3_grid_descriptor *,struct ssx3_world_section_maps *);
int ssx3_grid_metadata_parent_resize(struct ssx3_grid_metadata_parent *,size_t);
int ssx3_grid_metadata_parent_publish(struct ssx3_grid_metadata_parent *,unsigned,const void *,size_t);
/* 1A2680 chooses the actual metadata slot from the object's logical handle.
 * Native ownership and lane admission precede the direct selection load. */
int ssx3_grid_metadata_parent_select(const struct ssx3_grid_metadata_parent *,const struct ssx3_grid_object *,unsigned lane,uint32_t *);
/* 166940 -> 1A5A50: drop the selected real metadata slot. */
int ssx3_grid_metadata_parent_remove(struct ssx3_grid_metadata_parent *,unsigned);
int ssx3_grid_metadata_parent_collect(struct ssx3_grid_metadata_parent *);
int ssx3_grid_metadata_parent_close(struct ssx3_grid_metadata_parent *);
#endif
