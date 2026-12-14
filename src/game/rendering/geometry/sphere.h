#ifndef SSX3_NATIVE_SPHERE_H
#define SSX3_NATIVE_SPHERE_H
#include <stdint.h>
#include "runtime/vulkan/runtime_draw.h"
struct ssx3_renderer;
struct ssx3_native_sphere {
 struct ssx3_vk_sphere_vertex *vertices;
 uint32_t count;
};
/* Shared process geometry used by the live quad-batch effect. The owner keeps
 * the backing through all queued readers and actual draw input transfers. */
int ssx3_renderer_sphere_initialize(struct ssx3_renderer *);
/* Only after all consumers have relinquished this CPU backing. */
void ssx3_native_sphere_close(struct ssx3_native_sphere *);
#endif
