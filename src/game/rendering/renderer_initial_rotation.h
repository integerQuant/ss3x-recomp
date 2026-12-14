#ifndef SSX3_NATIVE_RENDERER_INITIAL_ROTATION_H
#define SSX3_NATIVE_RENDERER_INITIAL_ROTATION_H
struct ssx3_renderer_owner;
/* Called at the real initialization point after the pool and stream owners
 * are established. A failed mapping leaves the actual partial state owned. */
int ssx3_renderer_initialize_rotations(struct ssx3_renderer_owner *);
#endif
