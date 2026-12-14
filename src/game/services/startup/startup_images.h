#ifndef SSX3_NATIVE_STARTUP_IMAGES_H
#define SSX3_NATIVE_STARTUP_IMAGES_H
#include "rendering/textures/texture_table.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_renderer;
/* Process-owned selector publication. The renderer texture table owns the
 * actual images. The executable span is borrowed only during open. */
struct ssx3_native_startup_images {
 struct ssx3_renderer *renderer;
 int32_t loading_icon,language[4],partial_selector;
 unsigned published_mask,snapshot_complete;
 struct ssx3_texture_load_outcome failure;
};
enum ssx3_startup_images_result {
 SSX3_STARTUP_IMAGES_OK,SSX3_STARTUP_IMAGES_ARGUMENT,
 SSX3_STARTUP_IMAGES_FORMAT,SSX3_STARTUP_IMAGES_NOMEM,
 SSX3_STARTUP_IMAGES_TEXTURE,SSX3_STARTUP_IMAGES_CLEANUP
};
/* E1C70..E1DA1. Actor serializes renderer table use and publication. A failed
 * upload leaves the real partial texture in the renderer table for cleanup.
 * Mark-operation errors also return TEXTURE with failure.service.native_error;
 * created selectors remain owned and dependent startup is not admitted. */
enum ssx3_startup_images_result ssx3_native_startup_images_open(
 struct ssx3_native_startup_images *,struct ssx3_renderer *,const void *,size_t);
/* Original shutdown uses current renderer mark snapshot, not five synthetic
 * reference decrements. Call only after all consumers and callback actors have
 * stopped, before renderer destruction. Failure retains the owner for retry. */
enum ssx3_startup_images_result ssx3_native_startup_images_retire(struct ssx3_native_startup_images *);
/* Original consumers read the low signed 16 bits. Call after open publication. */
int ssx3_native_startup_image_icon(const struct ssx3_native_startup_images *,int16_t *);
int ssx3_native_startup_image_language(const struct ssx3_native_startup_images *,unsigned,int16_t *);
#endif
