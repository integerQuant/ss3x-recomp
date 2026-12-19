#ifndef SSX3_NATIVE_RENDERER_CLEAR_H
#define SSX3_NATIVE_RENDERER_CLEAR_H

#include "runtime/vulkan/images.h"
#include "startup/graphics.h"

/* Embedded in the graphics owner. Caller retains the actual selected color
 * and depth owners through normal completion or disposal. A timeout retains
 * this operation; finish waits its existing fence without recording again. */
struct ssx3_native_image_clear {
    struct ssx3_vk_context *context;
    struct ssx3_vk_image *color, *depth;
    uint64_t attempt, submission;
    unsigned active, command_owned, submitted, complete, failed;
    enum ssx3_vk_status failure_status;
    struct ssx3_vk_error first_failure;
};
enum ssx3_vk_status ssx3_native_image_clear_submit(struct ssx3_vk_context *,
    struct ssx3_native_image_clear *, struct ssx3_vk_image *, unsigned,
    struct ssx3_vk_image *, const ssx3_native_graphics_clear *);
enum ssx3_vk_status ssx3_native_image_clear_begin(struct ssx3_vk_context *,
    struct ssx3_native_image_clear *, struct ssx3_vk_image *color,
    unsigned color_level, struct ssx3_vk_image *depth,
    const ssx3_native_graphics_clear *);
enum ssx3_vk_status ssx3_native_image_clear_finish(struct ssx3_native_image_clear *);
enum ssx3_vk_status ssx3_native_image_clear_close(struct ssx3_native_image_clear *);

#endif
