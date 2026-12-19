#include "rendering/renderer/clear.h"
#include "runtime/render/image_version.h"

#include <math.h>
#include <string.h>

static enum ssx3_vk_status remember(struct ssx3_native_image_clear *work,
                                    enum ssx3_vk_status status)
{
    if (work->failed && !work->failure_status) work->failure_status = status;
    if (status && !work->first_failure.status) {
        if (work->context->error.status == status)
            work->first_failure = work->context->error;
        else work->first_failure.status = status;
    }
    return status;
}

static int image_ready(struct ssx3_vk_context *context, struct ssx3_vk_image *image)
{
    return image && image->original_self == image && image->owner == context &&
           image->image && image->view && image->memory &&
           (image->usage & VK_IMAGE_USAGE_TRANSFER_DST_BIT);
}

static enum ssx3_vk_status transition(struct ssx3_vk_context *context,
                                      struct ssx3_vk_image *image)
{
    /* Unknown layout can be discarded only after begin has admitted a clear
     * of every level/aspect and the previous command owner has really retired. */
    VkImageLayout old = image->layout_known ? image->layout : VK_IMAGE_LAYOUT_UNDEFINED;
    return ssx3_vk_image_barrier(context, image, old,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        old == VK_IMAGE_LAYOUT_UNDEFINED ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT :
                                          VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        old == VK_IMAGE_LAYOUT_UNDEFINED ? 0 : VK_ACCESS_MEMORY_READ_BIT |
                                              VK_ACCESS_MEMORY_WRITE_BIT,
        VK_ACCESS_TRANSFER_WRITE_BIT);
}

enum ssx3_vk_status ssx3_native_image_clear_finish(struct ssx3_native_image_clear *work)
{
    if (!work || !work->context || !work->active) return SSX3_VK_ARGUMENT;
    struct ssx3_vk_context *context = work->context;
    if (!pthread_equal(context->creator, pthread_self())) return SSX3_VK_THREAD;
    if (work->complete) return SSX3_VK_OK;
    if (work->failed) return work->failure_status;
    if (!work->submitted || work->attempt != context->attempted ||
        work->submission != context->submitted) return SSX3_VK_BUSY;
    enum ssx3_vk_status status = SSX3_VK_OK;
    if (context->command_state == SSX3_VK_PENDING)
        status = ssx3_vk_command_wait(context, SSX3_VK_WAIT_NS);
    if (status) {
        if (status != SSX3_VK_TIMEOUT) work->failed = 1;
        return remember(work, status);
    }
    if (context->command_state != SSX3_VK_IDLE ||
        context->completed < work->submission) return SSX3_VK_NOT_READY;
    if (work->color) {
        work->color->layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        work->color->layout_known = 1;
        if (work->color->resolve) { work->color->resolve->layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; work->color->resolve->layout_known = 1; }
    }
    if (work->depth) {
        work->depth->layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        work->depth->layout_known = 1;
        if (work->depth->resolve) { work->depth->resolve->layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; work->depth->resolve->layout_known = 1; }
    }
    work->complete = 1;
    work->command_owned = 0;
    return SSX3_VK_OK;
}

enum ssx3_vk_status ssx3_native_image_clear_submit(struct ssx3_vk_context *context,
    struct ssx3_native_image_clear *work, struct ssx3_vk_image *color,
    unsigned level, struct ssx3_vk_image *depth,
    const ssx3_native_graphics_clear *request)
{
    if (!context || context->original_self != context || !work || work->active ||
        !request || (request->aspects & ~(SSX3_CLEAR_COLOR | SSX3_CLEAR_DEPTH |
                                         SSX3_CLEAR_STENCIL))) return SSX3_VK_ARGUMENT;
    if (!pthread_equal(context->creator, pthread_self())) return SSX3_VK_THREAD;
    if ((request->aspects & SSX3_CLEAR_COLOR) &&
        (!image_ready(context, color) || color->aspect != VK_IMAGE_ASPECT_COLOR_BIT ||
         level >= color->levels)) return SSX3_VK_ARGUMENT;
    if ((request->aspects & (SSX3_CLEAR_DEPTH | SSX3_CLEAR_STENCIL)) && depth &&
        (!image_ready(context, depth) || depth == color || depth->levels != 1 ||
         !(depth->aspect & VK_IMAGE_ASPECT_DEPTH_BIT))) return SSX3_VK_ARGUMENT;
    struct ssx3_vk_image *selected_color = request->aspects & SSX3_CLEAR_COLOR ? color : NULL;
    VkImageAspectFlags depth_aspects = 0;
    /* 228110 strips depth/stencil clear bits when no depth target is bound.
     * This is the original effect, not a synthetic resource or completion. */
    if (depth) {
        if (request->aspects & SSX3_CLEAR_DEPTH) depth_aspects |= VK_IMAGE_ASPECT_DEPTH_BIT;
        if (request->aspects & SSX3_CLEAR_STENCIL) depth_aspects |= VK_IMAGE_ASPECT_STENCIL_BIT;
        depth_aspects &= depth->aspect;
    }
    struct ssx3_vk_image *selected_depth = depth_aspects ? depth : NULL;
    if ((depth_aspects & VK_IMAGE_ASPECT_DEPTH_BIT) &&
        (!isfinite(request->depth) || request->depth < 0 || request->depth > 1))
        return SSX3_VK_ARGUMENT;
    if (selected_color && !selected_color->layout_known &&
        (selected_color->levels != 1 || level != 0)) return SSX3_VK_NOT_READY;
    if (selected_depth && !selected_depth->layout_known &&
        depth_aspects != selected_depth->aspect) return SSX3_VK_NOT_READY;
    if (selected_color && selected_color->resolve && (!image_ready(context, selected_color->resolve) || (!selected_color->resolve->layout_known && (selected_color->levels != 1 || level != 0)))) return SSX3_VK_NOT_READY;
    if (selected_depth && selected_depth->resolve && (!image_ready(context, selected_depth->resolve) || (!selected_depth->resolve->layout_known && depth_aspects != selected_depth->aspect))) return SSX3_VK_NOT_READY;
    if (context->device_lost) return SSX3_VK_DEVICE_LOST;
    if (context->closing || !context->device) return SSX3_VK_NOT_READY;
    if ((selected_color || selected_depth) &&
        (context->command_state != SSX3_VK_IDLE || context->submission_in_use))
        return SSX3_VK_BUSY;
    if (selected_color) {enum ssx3_vk_status s=ssx3_native_render_image_version_invalidate(selected_color);if(s)return s;}
    if (selected_depth) {enum ssx3_vk_status s=ssx3_native_render_image_version_invalidate(selected_depth);if(s)return s;}
    *work = (struct ssx3_native_image_clear){
        .context = context, .color = selected_color, .depth = selected_depth,
        .active = 1
    };
    if (!selected_color && !selected_depth) {
        work->complete = 1;
        return SSX3_VK_OK;
    }
    /* MAIN serialized admission above acquired the idle command lifecycle.
     * Even a partial native begin failure belongs to this clear for disposal;
     * a refused busy admission never acquires another operation's command. */
    work->command_owned = 1;
    enum ssx3_vk_status status = ssx3_vk_command_begin(context);
    if (status) { work->failed = 1; return remember(work, status); }
    if (selected_color) {
        status = transition(context, selected_color);
        if (status) { work->failed = 1; return remember(work, status); }
        VkClearColorValue value = {.float32 = {
            request->rgba[0] / 255.0f, request->rgba[1] / 255.0f,
            request->rgba[2] / 255.0f, request->rgba[3] / 255.0f
        }};
        VkImageSubresourceRange range = {VK_IMAGE_ASPECT_COLOR_BIT, level, 1, 0, 1};
        vkCmdClearColorImage(context->command, selected_color->image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &value, 1, &range);
        if (selected_color->resolve) {
            status = transition(context, selected_color->resolve);
            if (status) { work->failed = 1; return remember(work, status); }
            vkCmdClearColorImage(context->command, selected_color->resolve->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &value, 1, &range);
        }
    }
    if (selected_depth) {
        status = transition(context, selected_depth);
        if (status) { work->failed = 1; return remember(work, status); }
        float actual_depth = depth_aspects & VK_IMAGE_ASPECT_DEPTH_BIT ? request->depth : 1.0f;
        if ((depth_aspects & VK_IMAGE_ASPECT_DEPTH_BIT) &&
            selected_depth->depth_encoding == SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32) {
            uint32_t value = (uint32_t)floor((double)request->depth * 16777215.0 + 0.5);
            actual_depth = (float)((double)value / 16777215.0);
        }
        VkClearDepthStencilValue value = {actual_depth, request->stencil};
        VkImageSubresourceRange range = {depth_aspects, 0, 1, 0, 1};
        vkCmdClearDepthStencilImage(context->command, selected_depth->image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &value, 1, &range);
        if (selected_depth->resolve) {
            status = transition(context, selected_depth->resolve);
            if (status) { work->failed = 1; return remember(work, status); }
            vkCmdClearDepthStencilImage(context->command, selected_depth->resolve->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &value, 1, &range);
        }
    }
    uint64_t before = context->attempted;
    status = ssx3_vk_command_submit(context, 0, NULL, NULL, 0, NULL);
    if (context->attempted != before) work->attempt = context->attempted;
    if (status) {
        if (context->command_state == SSX3_VK_PENDING ||
            context->command_state == SSX3_VK_POISONED) {
            if (selected_color) { selected_color->layout_known = 0; if (selected_color->resolve) selected_color->resolve->layout_known = 0; }
            if (selected_depth) { selected_depth->layout_known = 0; if (selected_depth->resolve) selected_depth->resolve->layout_known = 0; }
        }
        work->failed = 1;
        return remember(work, status);
    }
    work->submitted = 1; work->submission = context->submitted;
    if (selected_color) { selected_color->layout_known = 0; if (selected_color->resolve) selected_color->resolve->layout_known = 0; }
    if (selected_depth) { selected_depth->layout_known = 0; if (selected_depth->resolve) selected_depth->resolve->layout_known = 0; }
    return SSX3_VK_OK;
}

enum ssx3_vk_status ssx3_native_image_clear_begin(struct ssx3_vk_context *context,
    struct ssx3_native_image_clear *work, struct ssx3_vk_image *color,
    unsigned level, struct ssx3_vk_image *depth,
    const ssx3_native_graphics_clear *request)
{
    enum ssx3_vk_status status=ssx3_native_image_clear_submit(context,work,color,level,depth,request);
    return status?status:ssx3_native_image_clear_finish(work);
}

enum ssx3_vk_status ssx3_native_image_clear_close(struct ssx3_native_image_clear *work)
{
    if (!work) return SSX3_VK_ARGUMENT;
    if (!work->active) return SSX3_VK_OK;
    struct ssx3_vk_context *context = work->context;
    if (!pthread_equal(context->creator, pthread_self())) return SSX3_VK_THREAD;
    if (work->command_owned && context->submission_in_use &&
        work->attempt != context->attempted)
        return SSX3_VK_BUSY;
    if (work->command_owned) {
        enum ssx3_vk_status status = ssx3_vk_retire_for_cleanup(context);
        if (status) return remember(work, status);
    }
    memset(work, 0, sizeof *work);
    return SSX3_VK_OK;
}
