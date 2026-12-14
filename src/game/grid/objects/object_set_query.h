#ifndef SSX3_NATIVE_GRID_OBJECT_SET_QUERY_H
#define SSX3_NATIVE_GRID_OBJECT_SET_QUERY_H
#include "scene/spatial/spatial_query.h"
#include <stddef.h>
struct ssx3_grid_metadata_parent;
struct ssx3_grid_object;
/* 1B730/1B670/1B190/1B590 over the retained World tree. The caller owns
 * the boxes, result storage and all returned objects for this synchronous
 * query; it then transfers the resulting real object set to its owner. */
int ssx3_grid_object_set_query(const struct ssx3_scene_spatial_root roots[8],
 const struct ssx3_scene_spatial_box *,size_t,
 const struct ssx3_grid_metadata_parent *,struct ssx3_grid_object **,size_t,size_t *);
#endif
