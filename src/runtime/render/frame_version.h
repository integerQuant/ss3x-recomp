#ifndef SSX3_NATIVE_RENDER_FRAME_VERSION_H
#define SSX3_NATIVE_RENDER_FRAME_VERSION_H
#include "runtime/render/image_version.h"
#include "rendering/frames/frame_packet.h"
struct ssx3_native_render_frame_version;
struct ssx3_native_render_frame_operation;
struct ssx3_native_render_frame_resource;
enum ssx3_native_render_frame_operation_kind {SSX3_RENDER_FRAME_INVALID=-1,SSX3_RENDER_FRAME_CLEAR,SSX3_RENDER_FRAME_DRAW,SSX3_RENDER_FRAME_QUERY,SSX3_RENDER_FRAME_ANTIALIAS};
struct ssx3_native_render_frame_clear {unsigned aspects;uint8_t rgba[4];float depth;uint8_t stencil;};
struct ssx3_native_render_frame_antialias {unsigned mode;uint32_t viewport[4];};
struct ssx3_native_render_frame_image_info {uint32_t width,height,levels;VkFormat format;VkImageUsageFlags usage;VkImageAspectFlags aspect;unsigned depth_encoding;int undefined;VkSampleCountFlagBits samples;};
/* MAIN owns the frame and admits actual operations in GPU execution order.
 * Source images remain borrowed until capture_finish/abort has retired copies.
 * Each distinct content version has one immutable initial image. Operations
 * share its stable resource identity; replay must use a separate working image
 * per identity, applying ordered target writes before subsequent reads. */
enum ssx3_vk_status ssx3_native_render_frame_version_open(struct ssx3_native_render_frame_version **,struct ssx3_vk_context *);
enum ssx3_vk_status ssx3_native_render_frame_capture_draw(struct ssx3_native_render_frame_version *,const struct ssx3_vk_runtime_draw_target *,const struct ssx3_vk_runtime_draw_request *const *,unsigned);
enum ssx3_vk_status ssx3_native_render_frame_capture_clear(struct ssx3_native_render_frame_version *,const struct ssx3_vk_runtime_draw_target *,const struct ssx3_native_render_frame_clear *);
enum ssx3_vk_status ssx3_native_render_frame_capture_antialias(struct ssx3_native_render_frame_version *,struct ssx3_vk_image *,unsigned,const uint32_t [4]);
enum ssx3_vk_status ssx3_native_render_frame_capture_finish(struct ssx3_native_render_frame_version *);
enum ssx3_vk_status ssx3_native_render_frame_capture_commit(struct ssx3_native_render_frame_version *,unsigned);
enum ssx3_vk_status ssx3_native_render_frame_capture_abort(struct ssx3_native_render_frame_version *);
/* Call before admitting an external upload/mutation or releasing/rebinding
 * the owner, after earlier frame work has retired. Existing operations retain
 * their version; the next admission captures the actual resulting content. */
enum ssx3_vk_status ssx3_native_render_frame_external_write(struct ssx3_native_render_frame_version *,struct ssx3_vk_image *);
/* Resolve the actual presented image before present admission; may wait for
 * its genuine snapshot. No later operation is admitted after this succeeds. */
enum ssx3_vk_status ssx3_native_render_frame_prepare_output(struct ssx3_native_render_frame_version *,struct ssx3_vk_image *);
const struct ssx3_native_render_frame_resource *ssx3_native_render_frame_output(const struct ssx3_native_render_frame_version *);
/* Image-owner mutation/release boundary: detach every live frame identity. */
void ssx3_native_render_frame_image_detach(struct ssx3_vk_image *);
int ssx3_native_render_frame_version_seal(struct ssx3_native_render_frame_version *);
/* MAIN-owned replay borrows the sealed operation and image owners. */
enum ssx3_vk_status ssx3_native_render_frame_version_borrow(struct ssx3_native_render_frame_version *);
void ssx3_native_render_frame_version_release(struct ssx3_native_render_frame_version *);
struct ssx3_vk_context *ssx3_native_render_frame_version_context(struct ssx3_native_render_frame_version *);
/* MAIN-only move between two admitted stable owner slots. The caller checks
 * the candidate is sealed and both slots belong to this actor before the
 * irreversible present; the publication commit is then just this pointer move. */
void ssx3_native_render_frame_version_swap(struct ssx3_native_render_frame_version **,struct ssx3_native_render_frame_version **);
const struct ssx3_native_render_frame_operation *ssx3_native_render_frame_first(const struct ssx3_native_render_frame_version *);
const struct ssx3_native_render_frame_operation *ssx3_native_render_frame_next(const struct ssx3_native_render_frame_operation *);
enum ssx3_native_render_frame_operation_kind ssx3_native_render_frame_kind(const struct ssx3_native_render_frame_operation *);
unsigned ssx3_native_render_frame_draw_count(const struct ssx3_native_render_frame_operation *);
const struct ssx3_vk_runtime_draw_request *ssx3_native_render_frame_draw(const struct ssx3_native_render_frame_operation *,unsigned);
const struct ssx3_native_render_frame_resource *ssx3_native_render_frame_resource(const struct ssx3_native_render_frame_operation *,unsigned);
struct ssx3_vk_image *ssx3_native_render_frame_resource_initial(const struct ssx3_native_render_frame_resource *);
int ssx3_native_render_frame_resource_info(const struct ssx3_native_render_frame_resource *,struct ssx3_native_render_frame_image_info *);
const struct ssx3_native_render_frame_clear *ssx3_native_render_frame_clear_value(const struct ssx3_native_render_frame_operation *);
const struct ssx3_native_render_frame_antialias *ssx3_native_render_frame_antialias_value(const struct ssx3_native_render_frame_operation *);
int ssx3_native_render_frame_color_level(const struct ssx3_native_render_frame_operation *,uint32_t *);
enum ssx3_vk_status ssx3_native_render_frame_version_close(struct ssx3_native_render_frame_version **);
#endif
