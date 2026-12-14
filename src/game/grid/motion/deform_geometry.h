#ifndef SSX3_NATIVE_GRID_DEFORM_GEOMETRY_H
#define SSX3_NATIVE_GRID_DEFORM_GEOMETRY_H
#include <stddef.h>
#include <stdint.h>
#include "grid/resources/record12.h"
#include "physics/world/world_mesh_contact.h"
struct ssx3_grid_object_quad;
struct ssx3_grid_deform_segments;
struct ssx3_render_world;struct ssx3_scene_spatial_box;
/* Native ownership of the generated 1E0FB0 strip; vertices and planes later
 * change through the owning class-5 actor's real motion operations. */
struct ssx3_grid_deform_geometry {
 size_t points,triangles,partition_count;
 float (*vertices)[4],(*planes)[4],(*uv)[2],(*color)[4];
 struct ssx3_world_generated_triangle *indices;
 struct ssx3_grid_collision_partition *partitions;
};
int ssx3_grid_deform_geometry_count(int32_t);
int ssx3_grid_deform_geometry_open(struct ssx3_grid_deform_geometry *,
 const struct ssx3_grid_object_quad *,int32_t count);
/* 1E17D0 transfers the actual strip midpoint into each owned segment and
 * produces the two distinct edge vectors used by class 5. */
int ssx3_grid_deform_geometry_seed(const struct ssx3_grid_deform_geometry *,
 struct ssx3_grid_deform_segments *,float edge20[4],float edge30[4]);
int ssx3_grid_deform_geometry_update(struct ssx3_grid_deform_geometry *,
 const struct ssx3_grid_deform_segments *,const float edge20[4],const float edge30[4],
 const float root[16],const struct ssx3_render_world *,struct ssx3_scene_spatial_box *,float *packed_positions);
void ssx3_grid_deform_geometry_close(struct ssx3_grid_deform_geometry *);
#endif
