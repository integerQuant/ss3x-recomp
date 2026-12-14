#ifndef SSX3_NATIVE_TEXTURE_DECODE_H
#define SSX3_NATIVE_TEXTURE_DECODE_H
#include "runtime/vulkan/images.h"
#include "rendering/renderer/renderer.h"
/* Packed image bytes are consumed only here. The returned immutable native
 * levels own all pixels; no serialized offset or Xbox address reaches a draw. */
struct ssx3_decoded_image {
 struct ssx3_vk_image_level levels[14];
 uint32_t width,height,level_count;
 enum ssx3_game_texture_kind kind;
 unsigned char *sample_pixels;
 size_t sample_bytes;
};
enum ssx3_image_decode_result {SSX3_IMAGE_DECODED,SSX3_IMAGE_DECODE_ARGUMENT,
 SSX3_IMAGE_DECODE_FORMAT,SSX3_IMAGE_DECODE_BOUNDS,SSX3_IMAGE_DECODE_ALLOCATION};
enum ssx3_image_decode_result ssx3_native_texture_decode(struct ssx3_decoded_image *,const void *,size_t);
/* Decode one admitted native-format level. `swizzled` is used only at the
 * asset/update boundary for an original Morton-ordered uncompressed input. */
enum ssx3_image_decode_result ssx3_native_texture_decode_level(enum ssx3_game_texture_kind,
 uint32_t width,uint32_t height,const void *,size_t,int swizzled,struct ssx3_vk_image_level *);
void ssx3_native_decoded_image_close(struct ssx3_decoded_image *);
#endif
