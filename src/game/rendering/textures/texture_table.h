#ifndef SSX3_NATIVE_TEXTURE_TABLE_H
#define SSX3_NATIVE_TEXTURE_TABLE_H
#include "audio/process/sound_cancel_outcome.h"
#include "rendering/renderer/internal.h"
#include "runtime/vulkan/images.h"
#include "rendering/textures/texture_decode.h"
#include "startup/graphics.h"
#include "player/presentation/texture_sample.h"
/* The decoded image owner is admitted once at the asset/load boundary.
 * Ordinary image levels are RGBA8. Movies have an explicit native packed-pair
 * image: its storage width is half the logical game-pixel width. */
enum ssx3_texture_source_mode { SSX3_TEXTURE_SOURCE_UNESTABLISHED,
 SSX3_TEXTURE_SOURCE_OWNED, SSX3_TEXTURE_SOURCE_BORROWED };
struct ssx3_native_movie_image_owner;
struct ssx3_game_texture {
 size_t queued_readers, command_readers;
 int retirement_error;
 struct ssx3_game_texture *retired_next;
 uint32_t width,height,level_count;
 enum ssx3_game_texture_kind kind;
 enum ssx3_texture_source_mode source_mode;
 const char *source_name; /* 1D2C30 +24, caller-owned stable name. */
 struct ssx3_native_texture *image;
 struct ssx3_player_texture_sample_data sample;
 struct ssx3_native_movie_image_owner *movie_image;
};
struct ssx3_texture_load_outcome {
 enum ssx3_image_decode_result decode;
 enum ssx3_vk_status native_status;
 ssx3_native_graphics_outcome service;
 struct ssx3_vk_error native_error;
};
void ssx3_renderer_texture_table_initialize(struct ssx3_renderer *);
/* Records the actual static Source label on an admitted texture; this does
 * not imply any additional name lookup or transfer of string ownership. */
int ssx3_renderer_texture_set_source_name(struct ssx3_renderer *,int32_t,const char *);
/* errno result; worker calls retain all actual Source-side effects. */
int ssx3_renderer_texture_marks_reset(struct ssx3_renderer *);
int ssx3_renderer_texture_marks_snapshot(struct ssx3_renderer *);
/* desired_id<0 selects the original dynamic ID allocator. A failure can leave
 * a partial object at result_id; that exact slot remains cleanup authority. */
int ssx3_renderer_texture_create_rgba(struct ssx3_renderer *,int32_t desired_id,
 uint32_t width,uint32_t height,uint32_t levels,enum ssx3_game_texture_kind,VkImageUsageFlags,
 const struct ssx3_vk_image_level *,int32_t *result_id,struct ssx3_texture_load_outcome *);
/* Source-only movie allocation. Its two real CPU banks outlive all queued
 * consumers; result_id retains cleanup authority after partial failure. */
int ssx3_renderer_texture_create_movie(struct ssx3_renderer *,
 struct ssx3_native_movie_image_owner *,uint32_t width,uint32_t height,
 int32_t *result_id,struct ssx3_texture_load_outcome *);
/* Decode on the calling loader; Source publishes the native image. Decoded
 * bytes and output slots stay borrowed until the real Source call returns. */
int ssx3_renderer_texture_load_art(struct ssx3_renderer *,int32_t desired_id,
 const void *,size_t,int32_t *,struct ssx3_texture_load_outcome *,const char *group,const char *slot,const char *digest,char pixels[65]);
int ssx3_renderer_texture_load_packed(struct ssx3_renderer *,int32_t desired_id,
 enum ssx3_texture_source_mode,const void *packed_image,size_t bytes,int32_t *result_id,struct ssx3_texture_load_outcome *);
/* Commit the owner's selector on Source together with any allocated image,
 * even when a subsequent upload/wait/rendezvous returns a native error. */
int ssx3_renderer_texture_load_packed_publish(struct ssx3_renderer *,int32_t desired_id,
 enum ssx3_texture_source_mode,const void *,size_t,int32_t *result_id,int32_t *publication,
 struct ssx3_texture_load_outcome *);
int ssx3_renderer_texture_update_packed(struct ssx3_renderer *,unsigned selector,
 const void *image,size_t bytes,struct ssx3_texture_load_outcome *);
int ssx3_renderer_texture_finish(struct ssx3_renderer *,unsigned);
int ssx3_renderer_texture_update_level0(struct ssx3_renderer *,unsigned,
 const struct ssx3_vk_image_level *);
int ssx3_renderer_texture_remove(struct ssx3_renderer *,unsigned);
/* Marshal the same actual removal to the renderer Source owner. */
int ssx3_renderer_texture_remove_on_source(struct ssx3_renderer *,unsigned,int *native_error);
/* Source-serialized command admission. Missing selectors may be published
 * later, as in the original; a present image cannot retire before consumption. */
int ssx3_renderer_texture_retain_reader(struct ssx3_renderer *,int32_t,
 struct ssx3_game_texture **);
void ssx3_renderer_texture_release_reader(struct ssx3_game_texture **);
int ssx3_renderer_texture_capture_command(struct ssx3_renderer *,int32_t,struct ssx3_game_texture **);
void ssx3_renderer_texture_release_command(struct ssx3_game_texture **);
int ssx3_renderer_texture_reap_retired(struct ssx3_renderer *);
int ssx3_renderer_texture_cleanup_snapshot(struct ssx3_renderer *);
int ssx3_renderer_texture_table_close(struct ssx3_renderer *);
/* 1C2880: remove the live native stream selection and all four texture
 * bindings. Submitted draws retain their independent copies/leases/fences.
 * Cleanup remains available after an earlier graphics failure. */
int ssx3_renderer_clear_bindings(struct ssx3_renderer *);
/* Original availability predicate includes allocator-published dynamic slots;
 * an actual image operation separately admits an owned texture object. */
int ssx3_renderer_texture_selector_present(const struct ssx3_renderer *,int32_t);
int ssx3_renderer_texture_remove_continue(struct ssx3_renderer *,unsigned,struct ssx3_sound_cancel_outcome *);
int ssx3_renderer_texture_remove_on_source_continue(struct ssx3_renderer *,unsigned,struct ssx3_sound_cancel_outcome *);
#endif
