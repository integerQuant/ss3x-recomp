#ifndef SSX3_GPU_TEXTURE_DECODE_H
#define SSX3_GPU_TEXTURE_DECODE_H
#include <stddef.h>
enum ssx3_gpu_dxt_format { SSX3_GPU_DXT1 = 1, SSX3_GPU_DXT3 = 3, SSX3_GPU_DXT5 = 5 };
enum ssx3_gpu_decode_result {
    SSX3_GPU_DECODE_OK, SSX3_GPU_DECODE_ARGUMENT, SSX3_GPU_DECODE_UNSUPPORTED,
    SSX3_GPU_DECODE_STRIDE, SSX3_GPU_DECODE_OVERFLOW, SSX3_GPU_DECODE_SPAN,
    SSX3_GPU_DECODE_OVERLAP
};
/* Dormant pinned-xemu semantics for one copied native4x4 block. Explicit
 * format is a caller contract, not inferred from bytes or guest texture state.
 * Little-endian DXT1=8bytes, DXT3/5=16bytes; RGBA8 output four16byte rows.
 * row_stride>=16 and divisible by4. Actual complete provided buffer extents
 * must not overlap or wrap. Every failure preserves all destination bytes.
 * Byte reads/copies support unaligned native buffers; caller owns lifetime.
 * No DXT2/4/premultiplication, texture addressing/mips/device/frame admission
 * or original-console rounding claim; only the pinned primary decoder profile. */
enum ssx3_gpu_decode_result ssx3_gpu_texture_decode_block(
    unsigned format, const void *block, size_t block_bytes,
    void *rgba, size_t rgba_bytes, size_t row_stride);
/* Bounded pinned-xemu 2D subset: width/height >=4, both multiples of4.
 * The source is a packed row-major grid of complete blocks; output must use
 * the proved packed RGBA8 row_stride == width*4. No source pitch, cropping,
 * partial edge blocks, sub4 dimensions, depth, mips or cubes are admitted.
 * Caller owns stable native buffers covering provided extents. Full image
 * geometry/extents/overlap are checked before ANY write; denial preserves all
 * output. The single-block decoder and its source-profile rounding are reused. */
enum ssx3_gpu_decode_result ssx3_gpu_texture_decode_2d(
    unsigned format, size_t width, size_t height,
    const void *blocks, size_t block_bytes,
    void *rgba, size_t rgba_bytes, size_t row_stride);
/* Additive pinned-primary edge profile: logical width/height positive, packed
 * complete row-major ceil(width/4)*ceil(height/4) source blocks. Decode each
 * real full4x4 block through the unchanged block helper, then copy only actual
 * in-bounds pixels. Supports sub4/edge logical images without inventing padded
 * source bytes. Output packed RGBA8, stride==width*4; all span/overflow/overlap
 * preflight before writes. Existing decode_2d restrictions stay unchanged. */
enum ssx3_gpu_decode_result ssx3_gpu_texture_decode_2d_edges(
    unsigned format, size_t width, size_t height,
    const void *blocks, size_t block_bytes,
    void *rgba, size_t rgba_bytes, size_t row_stride);
#endif
