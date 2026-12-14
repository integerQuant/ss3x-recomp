#ifndef SSX3_NATIVE_RENDERER_INITIAL_RASTER_H
#define SSX3_NATIVE_RENDERER_INITIAL_RASTER_H
struct ssx3_renderer;
/* The source's remaining point/raster services must also be joined at the
 * actual device initialization point; this only initializes named fields. */
int ssx3_renderer_initialize_sampler_fields(struct ssx3_renderer *);
void ssx3_renderer_initialize_raster_fields(struct ssx3_renderer *);
#endif
