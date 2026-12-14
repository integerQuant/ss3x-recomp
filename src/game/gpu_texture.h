#ifndef SSX3_GPU_TEXTURE_H
#define SSX3_GPU_TEXTURE_H
#include <stddef.h>
#include <stdint.h>
enum ssx3_gpu_texture_layout { SSX3_GPU_TEXTURE_MORTON = 1, SSX3_GPU_TEXTURE_LINEAR = 2 };
struct ssx3_gpu_texture_geometry {
    unsigned layout;
    uint32_t width, height, depth;
    unsigned texel_bytes;
    size_t row_pitch, slice_pitch;
};
enum ssx3_gpu_texture_result {
    SSX3_GPU_TEXTURE_OK, SSX3_GPU_TEXTURE_ARGUMENT, SSX3_GPU_TEXTURE_UNSUPPORTED,
    SSX3_GPU_TEXTURE_GEOMETRY, SSX3_GPU_TEXTURE_PITCH, SSX3_GPU_TEXTURE_OVERFLOW,
    SSX3_GPU_TEXTURE_SPAN, SSX3_GPU_TEXTURE_OVERLAP, SSX3_GPU_TEXTURE_COORDINATE
};
/* Dormant raw containers only: power-of-two axes, combined log2<=30, texels
 *1/2/3/4bytes. Morton interleaves active X,Y,Z bits; pitches must be0.
 * Linear row/slice pitches must contain nonoverlapping complete rows/slices
 * and be multiples of texel_bytes. No named format/DXT/mip/cube inference.
 * Byte copying supports unaligned buffers; caller owns actual extents/lifetime. */
enum ssx3_gpu_texture_result ssx3_gpu_texture_offset(
    const struct ssx3_gpu_texture_geometry *, uint32_t x, uint32_t y, uint32_t z,
    size_t source_bytes, size_t *offset);
/* Produce tightly packed linear XYZ rows. Check complete input/output extents,
 * pointer overflow and overlap before any write; preserve all output on failure.
 * Extent arguments describe actual native buffers, not device addresses/views. */
enum ssx3_gpu_texture_result ssx3_gpu_texture_copy_linear(
    const struct ssx3_gpu_texture_geometry *, const void *source, size_t source_bytes,
    void *destination, size_t destination_bytes);
/* Decode packed Y0,U,Y1,V 4:2:2, limited-range BT.601, into RGBA8.
 * Bounds and overlap are checked before publication; row pitch is in bytes. */
enum ssx3_gpu_texture_result ssx3_gpu_texture_yuy2_rgba(
    uint32_t width,uint32_t height,size_t row_pitch,const void *source,size_t source_bytes,
    void *destination,size_t destination_bytes);
#endif
