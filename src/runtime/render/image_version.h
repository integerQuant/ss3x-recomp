#ifndef SSX3_NATIVE_RENDER_IMAGE_VERSION_H
#define SSX3_NATIVE_RENDER_IMAGE_VERSION_H
#include "runtime/vulkan/images.h"
/* A GPU-owned immutable copy. Source remains borrowed through the actual copy
 * fence; the resulting image remains owned until version_close succeeds. */
struct ssx3_native_render_image_version;
enum ssx3_vk_status ssx3_native_render_image_version_open(struct ssx3_vk_context *,struct ssx3_native_render_image_version **,struct ssx3_vk_image *);
enum ssx3_vk_status ssx3_native_render_image_version_finish(struct ssx3_native_render_image_version *);
struct ssx3_vk_image *ssx3_native_render_image_version_image(struct ssx3_native_render_image_version *);
enum ssx3_vk_status ssx3_native_render_image_version_close(struct ssx3_native_render_image_version **);
/* The real image owner calls this before an upload, target write or close. */
enum ssx3_vk_status ssx3_native_render_image_version_invalidate(struct ssx3_vk_image *);
#endif
