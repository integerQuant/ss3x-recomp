#ifndef NATIVE_AUDIO_IMAGE_H
#define NATIVE_AUDIO_IMAGE_H
#include <stddef.h>
#include <stdint.h>
#include "runtime/audio/effect.h"
#include "runtime/audio/graph.h"
#define NATIVE_AUDIO_IMAGE_BYTES 0x3360u
#define NATIVE_AUDIO_PARAMETER_BYTES 0x8a8u
/* Native-owned initial parameter storage. The first 0x118 bytes include
 * original first-use initialization; later fields remain initial image data
 * and do not represent evolving effect internals.
 * Caller owns the returned result; no source pointers are retained. */
typedef struct {
 uint8_t parameters[NATIVE_AUDIO_PARAMETER_BYTES];
 native_audio_effect_config effect;
 native_audio_effect_route route;
} native_audio_image_result;
/* `original` is the independently authenticated immutable USA image supplied
 * by the resource owner. This candidate accepts only the exact original
 * image; its initial data is decoded from `image`. */
int native_audio_image_decode(const uint8_t *image,size_t image_bytes,
 const uint8_t *original,size_t original_bytes,native_audio_image_result *out);
#endif
