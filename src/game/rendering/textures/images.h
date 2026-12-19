#ifndef SSX3_NATIVE_RENDERER_IMAGES_H
#define SSX3_NATIVE_RENDERER_IMAGES_H

#include "runtime/vulkan/images.h"

struct ssx3_native_texture;
struct ssx3_native_surface;
struct ssx3_native_target_change {
 struct ssx3_native_surface *color,*depth,*previous_color,*previous_depth;
 struct ssx3_native_texture *texture;
 struct ssx3_native_surface *next_color,*next_depth;
 uint32_t width,height,samples;
 unsigned acquired,released,switched,batch_clear,shadow_target;
};
int ssx3_native_surface_batch_clear(const struct ssx3_native_surface *);
enum ssx3_vk_status ssx3_native_targets_change(struct ssx3_vk_context *,struct ssx3_native_target_change *);

/* These operations run on the admitted Vulkan owner thread. The existing
 * graphics rendezvous transfers requests from the renderer to that owner.
 * A failed create can leave *out nonnull: it owns every partial Vulkan handle
 * and must be released. No caller data pointer survives the upload call. */
enum ssx3_vk_status ssx3_native_texture_create(struct ssx3_vk_context *,
    struct ssx3_native_texture **out, uint32_t width, uint32_t height,
    uint32_t level_count, VkImageUsageFlags,
    const struct ssx3_vk_image_level *levels_or_null);
/* Transitional default-target admission: transfer a real retained native
 * resource parent on success. The existing VkImage is borrowed, never copied
 * or destroyed here. The callback releases that parent on the same MAIN actor. */
typedef enum ssx3_vk_status (*ssx3_native_image_parent_release)(void *);
enum ssx3_vk_status ssx3_native_texture_adopt_image(struct ssx3_vk_context *,
    struct ssx3_native_texture **out, struct ssx3_vk_image *, void *retained_parent,
    ssx3_native_image_parent_release);
/* A real present changes the physical image behind an adopted logical
 * front/back buffer. Call once at serialized operation admission after GPU
 * users have joined; stable surface objects then refer directly to that image. */
enum ssx3_vk_status ssx3_native_texture_select_image(struct ssx3_native_texture *,struct ssx3_vk_image *);
enum ssx3_vk_status ssx3_native_texture_finish(struct ssx3_native_texture *);
enum ssx3_vk_status ssx3_native_texture_update_level(struct ssx3_native_texture *,
    unsigned level,const struct ssx3_vk_image_level *);
enum ssx3_vk_status ssx3_native_texture_retain(struct ssx3_native_texture *);
enum ssx3_vk_status ssx3_native_texture_release(struct ssx3_native_texture **);
enum ssx3_vk_status ssx3_native_texture_level_acquire(struct ssx3_native_texture *,
    unsigned level, struct ssx3_native_surface **out);
enum ssx3_vk_status ssx3_native_surface_retain(struct ssx3_native_surface *);
enum ssx3_vk_status ssx3_native_surface_release(struct ssx3_native_surface **);
/* Backend-only direct views while holding the actual image/surface owner. */
int ssx3_native_texture_has_upload_work(const struct ssx3_native_texture *);
unsigned ssx3_native_texture_references(const struct ssx3_native_texture *);
struct ssx3_vk_context *ssx3_native_texture_context(struct ssx3_native_texture *);
struct ssx3_vk_image *ssx3_native_texture_image(struct ssx3_native_texture *);
struct ssx3_vk_image *ssx3_native_surface_image(struct ssx3_native_surface *);
struct ssx3_native_texture *ssx3_native_surface_texture(struct ssx3_native_surface *);
VkImageView ssx3_native_surface_view(const struct ssx3_native_surface *);
unsigned ssx3_native_surface_level(const struct ssx3_native_surface *);
const struct ssx3_vk_error *ssx3_native_texture_error(const struct ssx3_native_texture *);

#endif
