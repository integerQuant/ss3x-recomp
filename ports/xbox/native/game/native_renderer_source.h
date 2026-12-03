#ifndef SSX3_NATIVE_RENDERER_SOURCE_H
#define SSX3_NATIVE_RENDERER_SOURCE_H
struct ssx3_renderer;
struct ssx3_native_execution_manager;
int ssx3_renderer_is_source(const struct ssx3_renderer *);
/* The genuine process loop slot outlives the renderer. Source clears it when
 * the joined manager is retired; no worker may outlive that transfer. */
int ssx3_renderer_bind_source_execution(struct ssx3_renderer *,struct ssx3_native_execution_manager **);
int ssx3_renderer_source_call(struct ssx3_renderer *,void (*operation)(void *),void *,int *native_error);
#endif
