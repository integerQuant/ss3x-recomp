#ifndef SSX3_NATIVE_MESH_SHADER_H
#define SSX3_NATIVE_MESH_SHADER_H
#include <stdint.h>
/* Admitted decoded mesh data: the original source has a CMP normal and S1 UV
 * at its asset boundary. palette_row preserves the original FLOAT1 operand;
 * source admission establishes that its floored row names four palette rows. */
struct ssx3_vk_mesh_vertex {
    float position[3], normal[3], uv[2], palette_row, morph_delta[3];
};
/* Source palette has up to 32 matrices. Rows are in their original per-part
 * upload order; lighting is the renderer-owned ten-vector capture. */
struct ssx3_vk_mesh_uniforms {
    float palette_rows[128][4];
    float lighting_constant[4], lighting_squared[3][4];
    float lighting_cross_xy_zx_yz[3][4], lighting_linear[3][4];
    float projected_normal_rows[2][4];
    float final_transform[4][4];
    float viewport_scale[4], viewport_bias[4];
};
#endif
