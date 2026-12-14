#ifndef SSX3_GRID_SPATIAL_MARKER_H
#define SSX3_GRID_SPATIAL_MARKER_H
#include "scene/spatial/spatial_query.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_scene_spatial_owner;
struct ssx3_grid_spatial_marker_tuning {float radius[3],query_radius[3],depth_cutoff;};
extern struct ssx3_grid_spatial_marker_tuning ssx3_grid_spatial_marker_tuning;
/* Kind7 owns the original type8 spatial record. Cached queries borrow this
 * allocation across the real resource removal. */
struct ssx3_grid_spatial_marker {
 struct ssx3_scene_spatial_item spatial;
 struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_scene_spatial_box box;
 uint32_t flags;float color[3],position[3],visibility[2];uint32_t source_48,source_4c;
 unsigned registered,removal_started,ready;
};
int ssx3_grid_spatial_marker_open(struct ssx3_grid_spatial_marker **,const void *,size_t,
 struct ssx3_scene_spatial_owner *);
int ssx3_grid_spatial_marker_close(struct ssx3_grid_spatial_marker **,struct ssx3_scene_spatial_owner *);
#endif
