#ifndef SSX3_NATIVE_GRID_OBJECT_QUAD_H
#define SSX3_NATIVE_GRID_OBJECT_QUAD_H
#include <stdint.h>
struct ssx3_grid_object;
struct ssx3_grid_object_quad {
 float position[4][3],uv[4][2],color[4][4];
};
/* 1C4250 reads the actual first four indices of the selected model part.
 * Its signed CPU conversions differ from the GPU's SNORM interpretation. */
int ssx3_grid_object_read_quad(const struct ssx3_grid_object *,int32_t part,
 struct ssx3_grid_object_quad *);
#endif
