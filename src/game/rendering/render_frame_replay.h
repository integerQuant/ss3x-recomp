#ifndef SSX3_NATIVE_RENDER_FRAME_REPLAY_H
#define SSX3_NATIVE_RENDER_FRAME_REPLAY_H
#include "rendering/render_frame_version.h"
struct ssx3_native_render_frame_replay;
/* MAIN owns the stable slot, frame and returned output loans. A timeout keeps
 * the exact submitted operation for finish; close retires only owned work. */
enum ssx3_vk_status ssx3_native_render_frame_replay_create(struct ssx3_native_render_frame_replay **,struct ssx3_vk_context *,struct ssx3_native_render_frame_version *,struct ssx3_vk_runtime_pipeline_cache **);
enum ssx3_vk_status ssx3_native_render_frame_replay_execute(struct ssx3_native_render_frame_replay *);
enum ssx3_vk_status ssx3_native_render_frame_replay_finish(struct ssx3_native_render_frame_replay *);
/* True only for a sealed frame containing actual draw work. */
int ssx3_native_render_frame_replay_has_draw(const struct ssx3_native_render_frame_replay *);
/* True after an admitted operation failed terminally, including an invariant BUSY. */
int ssx3_native_render_frame_replay_failed(const struct ssx3_native_render_frame_replay *);
/* Results belong to this actual redraw and are available only after its fence. */
enum ssx3_vk_status ssx3_native_render_frame_replay_visibility(struct ssx3_native_render_frame_replay *,unsigned,uint64_t *,unsigned *);
enum ssx3_vk_status ssx3_native_render_frame_replay_visibility_at(struct ssx3_native_render_frame_replay *,unsigned,unsigned,uint64_t *,unsigned *);
enum ssx3_vk_status ssx3_native_render_frame_replay_output_borrow(struct ssx3_native_render_frame_replay *,struct ssx3_vk_image **);
void ssx3_native_render_frame_replay_output_release(struct ssx3_native_render_frame_replay *,struct ssx3_vk_image *);
enum ssx3_vk_status ssx3_native_render_frame_replay_close(struct ssx3_native_render_frame_replay **);
#endif
