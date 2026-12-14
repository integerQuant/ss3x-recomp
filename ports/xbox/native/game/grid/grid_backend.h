#ifndef SSX3_NATIVE_GRID_BACKEND_H
#define SSX3_NATIVE_GRID_BACKEND_H
#include <stdint.h>
/* 1A7520 resets the actual process-shared backend context at construction. */
struct ssx3_grid_backend_range {float distance,weight;uint16_t mode;int16_t index;};
struct ssx3_grid_backend_context {
 uint32_t kind,flags;
 int32_t first,second;
 struct ssx3_grid_backend_range ranges[24];
};
void ssx3_grid_backend_context_initialize(struct ssx3_grid_backend_context *);
#endif
