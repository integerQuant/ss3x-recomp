#ifndef SSX3_NATIVE_RENDERER_INITIAL_CAMERA_H
#define SSX3_NATIVE_RENDERER_INITIAL_CAMERA_H
#include <stddef.h>
struct ssx3_renderer_owner;
struct ssx3_native_view_matrix_stack;
/* Backing capacity comes from the actual native renderer allocation owner;
 * the real display reset must have committed the selected mode first. */
int ssx3_renderer_initialize_camera(struct ssx3_renderer_owner *,
 struct ssx3_native_view_matrix_stack *,float (*view_backing)[16],size_t capacity);
#endif
