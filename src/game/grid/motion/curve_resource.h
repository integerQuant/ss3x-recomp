#ifndef SSX3_GRID_CURVE_RESOURCE_H
#define SSX3_GRID_CURVE_RESOURCE_H
#include "scene/spatial/spatial_query.h"
#include "rendering/commands/quad_batch_producer.h"
#include <stdint.h>
struct ssx3_scene_spatial_owner;
struct ssx3_grid_curve_shape {uint32_t source_size,flags;float minimum[3],maximum[3];int32_t count;struct ssx3_native_sphere_particle *rows;struct ssx3_native_sphere_particle_group draw;};
struct ssx3_grid_curve_part {int32_t parent;struct ssx3_grid_curve_shape *shape;const float *transform;float matrix[16];};
struct ssx3_grid_curve_resource {struct ssx3_scene_spatial_lifetime lifetime;int32_t part_count;size_t capacity;struct ssx3_grid_curve_part *parts;unsigned ready;struct ssx3_native_sphere_group_ref draw_first;struct ssx3_native_sphere_group_collection draw;};
struct ssx3_grid_curve_instance {struct ssx3_scene_spatial_item spatial;struct ssx3_scene_spatial_lifetime lifetime;struct ssx3_scene_spatial_box box;float transform[16],vector[4];uint32_t source_60,source_80,source_88,source_8c;struct ssx3_grid_curve_resource *curve;unsigned registered,removal_started,ready;struct ssx3_native_sphere_object draw;};
int ssx3_grid_curve_resource_open(struct ssx3_grid_curve_resource **,const void *,size_t,const float [16]);
void ssx3_grid_curve_resource_close(struct ssx3_grid_curve_resource **);
int ssx3_grid_curve_instance_open(struct ssx3_grid_curve_instance **,const void *,size_t,struct ssx3_grid_curve_resource *,struct ssx3_scene_spatial_owner *);
int ssx3_grid_curve_instance_close(struct ssx3_grid_curve_instance **,struct ssx3_scene_spatial_owner *);
#endif
