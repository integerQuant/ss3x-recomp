#ifndef SSX3_NATIVE_RENDERER_RESOURCES_H
#define SSX3_NATIVE_RENDERER_RESOURCES_H
#include <stddef.h>
struct ssx3_renderer_owner;
struct ssx3_renderer;
int ssx3_renderer_texture_target_pools_open(struct ssx3_renderer *);
void ssx3_renderer_texture_target_pools_close(struct ssx3_renderer *);
int ssx3_renderer_quad_pools_open(struct ssx3_renderer *);
void ssx3_renderer_quad_pools_close(struct ssx3_renderer *);
/* The renderer owns 64 palette pages, each containing 256 live matrices.
 * These functions are called at resource initialization and destruction;
 * queued consumers must be retired before close. */
int ssx3_renderer_palette_storage_open(struct ssx3_renderer_owner *);
void ssx3_renderer_palette_storage_close(struct ssx3_renderer_owner *);
/* Pages grow only when real native influences require more than 256 matrices. */
int ssx3_renderer_palette_reserve(struct ssx3_renderer_owner *,unsigned page,size_t count);
/* A producer admits a page once, then writes the real renderer backing. */
float (*ssx3_renderer_palette_page(struct ssx3_renderer_owner *,unsigned page))[16];
#endif
