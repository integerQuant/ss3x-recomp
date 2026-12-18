#include "rendering/textures/images.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_native_surface {
    struct ssx3_native_texture *texture;
    VkImageView view;
    unsigned level, leases, separate_view;
};

struct ssx3_native_texture {
    struct ssx3_vk_context *context;
    struct ssx3_vk_image owned_image;
    struct ssx3_vk_image *image;
    void *parent;
    ssx3_native_image_parent_release release_parent;
    struct ssx3_vk_transfer upload;
    struct ssx3_vk_error first_failure;
    enum ssx3_vk_status upload_failure_status;
    unsigned references, closing, image_created, upload_pending, upload_failed;
    unsigned level_count;
    struct ssx3_native_surface levels[];
};

static enum ssx3_vk_status owner(const struct ssx3_native_texture *t)
{
    if (!t) return SSX3_VK_ARGUMENT;
    return pthread_equal(t->context->creator, pthread_self()) ?
        SSX3_VK_OK : SSX3_VK_THREAD;
}

static enum ssx3_vk_status remember(struct ssx3_native_texture *t,
                                    enum ssx3_vk_status status)
{
    if (status && !t->first_failure.status) {
        if (t->context->error.status == status)
            t->first_failure = t->context->error;
        else t->first_failure.status = status;
    }
    return status;
}

static VkFormat texture_format(struct ssx3_vk_context *c,const struct ssx3_vk_image_level *levels,
 uint32_t width,uint32_t height,uint32_t count,VkImageUsageFlags usage)
{
 if(!levels||levels->rgba||!levels->blocks)return VK_FORMAT_R8G8B8A8_UNORM;
 VkFormat format=levels->block_format;
 if(c->enabled_features.textureCompressionBC&&ssx3_vk_block_bytes(format)&&
    !(usage&(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT))){
  VkFormatProperties properties;
  vkGetPhysicalDeviceFormatProperties(c->physical,format,&properties);
  VkFormatFeatureFlags required=VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT|
   VK_FORMAT_FEATURE_TRANSFER_SRC_BIT|VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
  VkImageFormatProperties limits;
  if((properties.optimalTilingFeatures&required)==required&&
     vkGetPhysicalDeviceImageFormatProperties(c->physical,format,VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,
       usage,0,&limits)==VK_SUCCESS&&width<=limits.maxExtent.width&&height<=limits.maxExtent.height&&
     count<=limits.maxMipLevels&&(limits.sampleCounts&VK_SAMPLE_COUNT_1_BIT))return format;
 }
 if(c->profiling_enabled)++c->bc_fallbacks;
 return VK_FORMAT_R8G8B8A8_UNORM;
}

enum ssx3_vk_status ssx3_native_texture_create(struct ssx3_vk_context *context,
    struct ssx3_native_texture **out, uint32_t width, uint32_t height,
    uint32_t count, VkImageUsageFlags usage,
    const struct ssx3_vk_image_level *levels)
{
    if (!context || context->original_self != context || !out || *out ||
        !count || count > 14) return SSX3_VK_ARGUMENT;
    if (!pthread_equal(context->creator, pthread_self())) return SSX3_VK_THREAD;
    struct ssx3_native_texture *t = calloc(1, sizeof *t + count * sizeof *t->levels);
    if (!t) return SSX3_VK_NOMEM;
    t->context = context; t->references = 1; t->level_count = count;
    t->image = &t->owned_image;
    for (unsigned i = 0; i < count; ++i) {
        t->levels[i].texture = t; t->levels[i].level = i;
    }
    *out = t;
    usage |= VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
             VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    VkFormat format=texture_format(context,levels,width,height,count,usage);
    enum ssx3_vk_status status = ssx3_vk_image_open(context, t->image,
        width, height, count, format, usage,
        VK_IMAGE_ASPECT_COLOR_BIT, SSX3_VK_DEPTH_NONE);
    if (status) return remember(t, status);
    t->image_created = 1;
    if (!levels) return SSX3_VK_OK;
    status = ssx3_vk_image_upload_sampled(context, &t->upload, t->image, 0, count, levels);
    if (!status && context->profiling_enabled && ssx3_vk_block_bytes(format))
        ++context->bc_images[format==VK_FORMAT_BC1_RGBA_UNORM_BLOCK?0:format==VK_FORMAT_BC2_UNORM_BLOCK?1:2];
    if (status) {
        t->upload_pending = status == SSX3_VK_TIMEOUT && t->upload.submitted;
        t->upload_failed = !t->upload_pending;
        t->upload_failure_status = status;
        return remember(t, status);
    }
    return remember(t, ssx3_vk_transfer_close(context, &t->upload));
}

enum ssx3_vk_status ssx3_native_texture_adopt_image(struct ssx3_vk_context *context,
    struct ssx3_native_texture **out, struct ssx3_vk_image *image,
    void *parent, ssx3_native_image_parent_release release_parent)
{
    if (!context || context->original_self != context || !out || *out ||
        !parent || !release_parent || !image || image->original_self != image ||
        image->owner != context || !image->image || !image->view || !image->memory ||
        !image->levels || image->levels > 14) return SSX3_VK_ARGUMENT;
    if (!pthread_equal(context->creator, pthread_self())) return SSX3_VK_THREAD;
    unsigned count = image->levels;
    struct ssx3_native_texture *t = calloc(1, sizeof *t + count * sizeof *t->levels);
    if (!t) return SSX3_VK_NOMEM;
    t->context = context; t->references = 1; t->level_count = count;
    t->image = image; t->image_created = 1;
    t->parent = parent; t->release_parent = release_parent;
    for (unsigned i = 0; i < count; ++i) {
        t->levels[i].texture = t; t->levels[i].level = i;
    }
    *out = t;
    return SSX3_VK_OK;
}

enum ssx3_vk_status ssx3_native_texture_select_image(struct ssx3_native_texture *t,
 struct ssx3_vk_image *image)
{
 enum ssx3_vk_status status=owner(t);if(status)return status;
 if(!t->release_parent||t->closing||!t->image_created||t->level_count!=1||
  !image||image->original_self!=image||image->owner!=t->context||
  image->owner_cookie!=t->context->owner_cookie||!image->image||!image->view||!image->memory||
  image->levels!=1||image->width!=t->image->width||image->height!=t->image->height||
  image->format!=t->image->format||image->aspect!=t->image->aspect||image->samples!=t->image->samples)return SSX3_VK_ARGUMENT;
 if(t->image==image)return SSX3_VK_OK;
 if(t->context->command_state!=SSX3_VK_IDLE||t->context->submission_in_use)return SSX3_VK_BUSY;
 /* Adopted one-level surfaces borrow the actual image view. No owned view or
  * copy survives the real buffer rotation and no resource contents are made. */
 if(t->levels[0].separate_view)return SSX3_VK_ARGUMENT;
 t->image=image;t->levels[0].view=image->view;return SSX3_VK_OK;
}

enum ssx3_vk_status ssx3_native_texture_finish(struct ssx3_native_texture *t)
{
    enum ssx3_vk_status status = owner(t);
    if (status) return status;
    if (t->closing || !t->image_created) return SSX3_VK_NOT_READY;
    if (t->upload_failed) return t->upload_failure_status;
    if (t->upload_pending) {
        struct ssx3_vk_context *context = t->context;
        /* Only a normally accepted upload can complete here. Disposal after
         * failed/uncertain work never turns into successful initialization. */
        if (!t->upload.active || !t->upload.submitted ||
            t->upload.submission != context->submitted ||
            t->upload.attempt != context->attempted) return SSX3_VK_BUSY;
        if (context->command_state == SSX3_VK_PENDING) {
            status = ssx3_vk_command_wait(context, SSX3_VK_WAIT_NS);
            if (status) {
                if (status != SSX3_VK_TIMEOUT) {
                    t->upload_failed = 1; t->upload_failure_status = status;
                }
                return remember(t, status);
            }
        }
        if (context->command_state != SSX3_VK_IDLE ||
            context->completed < t->upload.submission) return SSX3_VK_NOT_READY;
        ssx3_vk_transfer_broadcast_complete(&t->upload);
        t->image->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        t->image->layout_known = 1;
        t->upload.active = 0; t->upload_pending = 0;
    }
    return remember(t, ssx3_vk_transfer_close(t->context, &t->upload));
}

enum ssx3_vk_status ssx3_native_texture_update_level(struct ssx3_native_texture *t,
 unsigned level,const struct ssx3_vk_image_level *pixels)
{
 enum ssx3_vk_status status=owner(t);if(status)return status;
 if(t->closing||!t->image_created)return SSX3_VK_NOT_READY;
 if(t->release_parent||level>=t->level_count||!pixels)return SSX3_VK_ARGUMENT;
 if(t->upload_failed)return t->upload_failure_status;
 if(ssx3_native_texture_has_upload_work(t))return SSX3_VK_BUSY;
 status=ssx3_vk_image_upload_sampled(t->context,&t->upload,t->image,level,1,pixels);
 if(status){
  t->upload_pending=status==SSX3_VK_TIMEOUT&&t->upload.submitted;
  t->upload_failed=!t->upload_pending;t->upload_failure_status=status;
  return remember(t,status);
 }
 return remember(t,ssx3_vk_transfer_close(t->context,&t->upload));
}

enum ssx3_vk_status ssx3_native_texture_retain(struct ssx3_native_texture *t)
{
    enum ssx3_vk_status status = owner(t);
    if (status) return status;
    if (t->closing || !t->references) return SSX3_VK_NOT_READY;
    if (t->references == UINT_MAX) return SSX3_VK_LIMIT;
    ++t->references;
    return SSX3_VK_OK;
}

enum ssx3_vk_status ssx3_native_texture_release(struct ssx3_native_texture **slot)
{
    if (!slot) return SSX3_VK_ARGUMENT;
    struct ssx3_native_texture *t = *slot;
    if (!t) return SSX3_VK_OK;
    enum ssx3_vk_status status = owner(t);
    if (status) return status;
    if (t->references > 1) {
        --t->references; *slot = NULL;
        return SSX3_VK_OK;
    }
    t->closing = 1;
    status = ssx3_vk_transfer_close(t->context, &t->upload);
    if (status) return remember(t, status);
    /* Every external draw must release its actual image lease after its
     * fence. The final release now owns all level views and image backing. */
    status = ssx3_vk_retire_for_cleanup(t->context);
    if (status) return remember(t, status);
    for (unsigned i = 0; i < t->level_count; ++i) {
        struct ssx3_native_surface *surface = &t->levels[i];
        if (surface->separate_view && surface->view) {
            vkDestroyImageView(t->context->device, surface->view, NULL);
            surface->view = VK_NULL_HANDLE;
        }
    }
    status = t->release_parent ? t->release_parent(t->parent) :
                                ssx3_vk_image_close(t->context, t->image);
    if (status) return remember(t, status);
    free(t); *slot = NULL;
    return SSX3_VK_OK;
}

enum ssx3_vk_status ssx3_native_texture_level_acquire(struct ssx3_native_texture *t,
    unsigned level, struct ssx3_native_surface **out)
{
    enum ssx3_vk_status status = owner(t);
    if (status) return status;
    if (!out || *out || level >= t->level_count) return SSX3_VK_ARGUMENT;
    if (!t->image_created || t->closing || t->upload_failed || t->upload_pending)
        return SSX3_VK_NOT_READY;
    struct ssx3_native_surface *surface = &t->levels[level];
    if (surface->leases == UINT_MAX || t->references == UINT_MAX) return SSX3_VK_LIMIT;
    if (!surface->view) {
        if (t->level_count == 1) surface->view = t->image->view;
        else {
            VkImageViewCreateInfo info = {
                .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .image = t->image->image, .viewType = VK_IMAGE_VIEW_TYPE_2D,
                .format = t->image->format,
                .subresourceRange = {t->image->aspect, level, 1, 0, 1}
            };
            VkImageView made = VK_NULL_HANDLE;
            VkResult result = vkCreateImageView(t->context->device, &info, NULL, &made);
            if (result != VK_SUCCESS)
                return remember(t, ssx3_vk_native_error(t->context, result,
                    "vkCreateImageView(native surface)", NULL));
            surface->view = made; surface->separate_view = 1;
        }
    }
    ++surface->leases; ++t->references; *out = surface;
    return SSX3_VK_OK;
}

enum ssx3_vk_status ssx3_native_surface_retain(struct ssx3_native_surface *surface)
{
    if (!surface) return SSX3_VK_ARGUMENT;
    struct ssx3_native_texture *t = surface->texture;
    enum ssx3_vk_status status = owner(t);
    if (status) return status;
    if (!surface->leases || t->closing) return SSX3_VK_NOT_READY;
    if (surface->leases == UINT_MAX || t->references == UINT_MAX)
        return SSX3_VK_LIMIT;
    ++surface->leases; ++t->references;
    return SSX3_VK_OK;
}

enum ssx3_vk_status ssx3_native_surface_release(struct ssx3_native_surface **slot)
{
    if (!slot) return SSX3_VK_ARGUMENT;
    struct ssx3_native_surface *surface = *slot;
    if (!surface) return SSX3_VK_OK;
    struct ssx3_native_texture *t = surface->texture;
    enum ssx3_vk_status status = owner(t);
    if (status) return status;
    if (!surface->leases) return SSX3_VK_ARGUMENT;
    --surface->leases;
    status = ssx3_native_texture_release(&t);
    if (status) { ++surface->leases; return status; }
    *slot = NULL;
    return SSX3_VK_OK;
}

int ssx3_native_texture_has_upload_work(const struct ssx3_native_texture *t)
{
    return t && (t->upload_pending || t->upload.active || t->upload.submitted ||
                 t->upload.attempt || t->upload.original_self);
}
unsigned ssx3_native_texture_references(const struct ssx3_native_texture *t)
{ return t?t->references:0; }
struct ssx3_vk_context *ssx3_native_texture_context(struct ssx3_native_texture *t)
{ return t->context; }
struct ssx3_vk_image *ssx3_native_texture_image(struct ssx3_native_texture *t)
{ return ssx3_vk_image_resolved(t->image); }
struct ssx3_vk_image *ssx3_native_surface_image(struct ssx3_native_surface *s)
{ return s->texture->image; }
struct ssx3_native_texture *ssx3_native_surface_texture(struct ssx3_native_surface *s)
{ return s?s->texture:NULL; }
VkImageView ssx3_native_surface_view(const struct ssx3_native_surface *s)
{ return s->view; }
unsigned ssx3_native_surface_level(const struct ssx3_native_surface *s)
{ return s->level; }
const struct ssx3_vk_error *ssx3_native_texture_error(const struct ssx3_native_texture *t)
{ return &t->first_failure; }

int ssx3_native_surface_batch_clear(const struct ssx3_native_surface *s)
{
 if(!s||!s->leases||s->level||!s->texture||owner(s->texture))return 0;
 const struct ssx3_native_texture *t=s->texture;
 const struct ssx3_vk_image *i=t->image;
 return i==&t->owned_image&&t->image_created&&!t->upload_failed&&!t->upload_pending&&!t->closing&&
  i->samples==VK_SAMPLE_COUNT_1_BIT&&!i->resolve&&i->layout_known&&i->layout!=VK_IMAGE_LAYOUT_UNDEFINED&&
  i->format==VK_FORMAT_R8G8B8A8_UNORM&&(i->usage&VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)&&(i->usage&VK_IMAGE_USAGE_TRANSFER_DST_BIT);
}
enum ssx3_vk_status ssx3_native_targets_change(struct ssx3_vk_context *context,struct ssx3_native_target_change *q)
{
 if(!context||context->original_self!=context||!q||q->next_color||q->next_depth||q->switched||q->acquired||q->released||
    (q->texture&&(q->color||q->depth)))return SSX3_VK_ARGUMENT;
 if(!pthread_equal(context->creator,pthread_self()))return SSX3_VK_THREAD;
 if(q->texture&&ssx3_native_texture_context(q->texture)!=context)return SSX3_VK_ARGUMENT;
 q->width=q->height=q->samples=q->batch_clear=0;
 struct ssx3_native_surface *slots[]={q->color,q->depth,q->previous_color,q->previous_depth};
 for(unsigned i=0;i<4;i++)if(slots[i]&&ssx3_native_texture_context(slots[i]->texture)!=context)return SSX3_VK_ARGUMENT;
 enum ssx3_vk_status e=SSX3_VK_OK;
 if(q->texture)e=ssx3_native_texture_level_acquire(q->texture,0,&q->next_color);
 else if(q->color){
  e=ssx3_native_surface_retain(q->color);
  if(!e)q->next_color=q->color;
 }
 if(e)return e;
 if(q->next_color){
  ++q->acquired;
  struct ssx3_vk_image *image=ssx3_native_surface_image(q->next_color);
  unsigned level=ssx3_native_surface_level(q->next_color);
  if(!image||image->owner!=context||level>=image->levels||level>=32)return SSX3_VK_ARGUMENT;
  q->width=image->width>>level;q->height=image->height>>level;q->samples=(uint32_t)image->samples;
  q->batch_clear=q->texture&&ssx3_native_surface_batch_clear(q->next_color);
  q->shadow_target=q->batch_clear&&q->next_color->view==image->view;
  if(!q->width)q->width=1;
  if(!q->height)q->height=1;
 }
 if(q->depth){
  e=ssx3_native_surface_retain(q->depth);if(e)return e;
  q->next_depth=q->depth;++q->acquired;
 }
 q->switched=1;
 if(q->previous_color){
  e=ssx3_native_surface_release(&q->previous_color);
  if(!q->previous_color)++q->released;
 }
 if(q->previous_depth){
  enum ssx3_vk_status depth=ssx3_native_surface_release(&q->previous_depth);
  if(!q->previous_depth)++q->released;
  if(!e)e=depth;
 }
 return e;
}
