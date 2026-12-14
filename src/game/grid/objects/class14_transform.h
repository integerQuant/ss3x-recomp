#ifndef SSX3_NATIVE_GRID_CLASS14_TRANSFORM_H
#define SSX3_NATIVE_GRID_CLASS14_TRANSFORM_H
#include <stddef.h>
struct ssx3_grid_object;struct ssx3_grid_class14_motion;
/* 1DDA30: real actor root and model hierarchy, with object translation scale. */
int ssx3_grid_class14_compose(const struct ssx3_grid_object *,const struct ssx3_grid_class14_motion *,const float root[16],float (*parts)[16],size_t count);
#endif
