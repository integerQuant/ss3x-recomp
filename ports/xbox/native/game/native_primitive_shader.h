#ifndef SSX3_NATIVE_PRIMITIVE_SHADER_H
#define SSX3_NATIVE_PRIMITIVE_SHADER_H
#include <stddef.h>
#include <stdint.h>

/* 1CD5D0 admits a 28-byte attribute span at each original 24-byte
 * stride. The decoder copies that overlapping input to independent vertices
 * before the real draw consumes it. Color is the original BGRA8 word. */
struct ssx3_vk_screen_quad_vertex {
    float position[4];
    uint32_t color_bgra;
    float uv[2];
};
int ssx3_native_screen_quad_decode(struct ssx3_vk_screen_quad_vertex out[4],
 const void *backing,size_t backing_size,uint32_t first_vertex);

/* 1CC670's 24-byte first stream has F32 xyz, BGRA8 and F32 uv.
 * Its second stream has zero stride: one source object supplies the UV
 * offset and four transform rows to every vertex. */
struct ssx3_vk_mesh_strip_vertex {
    float position[3];
    uint32_t color_bgra;
    float uv[2];
};
struct ssx3_vk_mesh_strip_uniforms {
    float uv_offset[4];
    float transform[4][4];
    float alpha;
    float reserved[3];
};
/* 1CC6E0 combines three admitted streams: F32 xyz, BGRA8 and normalized
 * signed-short UV. The vertex owns their decoded values after the copy. */
struct ssx3_vk_indexed_strip_vertex {
    float position[3];
    uint32_t color_bgra;
    int16_t uv[2];
};
int ssx3_native_indexed_strip_decode(struct ssx3_vk_indexed_strip_vertex *,
 size_t count,const void *positions,size_t position_bytes,
 const void *colors,size_t color_bytes,const void *uv,size_t uv_bytes);
struct ssx3_vk_indexed_strip_uniforms {
    float transform[4][4];
    float depth_offset[4];
    float uv_scales[4];
};
#endif
