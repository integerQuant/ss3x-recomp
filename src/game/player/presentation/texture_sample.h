#ifndef SSX3_NATIVE_PLAYER_TEXTURE_SAMPLE_H
#define SSX3_NATIVE_PLAYER_TEXTURE_SAMPLE_H
#include "rendering/renderer/renderer.h"
#include <stddef.h>
#include <stdint.h>
/* Native, admitted level-0 sampling backing. This owns no serialized address;
 * the real texture owner retains the supplied encoded pixel/block array. */
struct ssx3_player_texture_sample_data {
 const uint8_t *pixels;
 size_t size;
 uint32_t width,height;
 enum ssx3_game_texture_kind kind;
};
/* 1D3240 mode 1; errors report missing real backing or an unrepresentable
 * original access. NULL texture is the source's actual vacant-slot branch. */
int ssx3_player_texture_sample(const struct ssx3_player_texture_sample_data *,float u,float v,float out[4]);
struct ssx3_renderer;
int ssx3_player_renderer_sample_texture(struct ssx3_renderer *,int32_t selector,float u,float v,float out[4]);
#endif
