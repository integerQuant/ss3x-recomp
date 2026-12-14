#ifndef SSX3_NATIVE_MESH_SECONDARY_SHADER_H
#define SSX3_NATIVE_MESH_SECONDARY_SHADER_H
/* Native uniform snapshot for the untextured whole-mesh draw. Palette rows
 * are copied from the live selected renderer page at the draw boundary. */
struct ssx3_vk_mesh_secondary_uniforms {
 float palette_rows[128][4];
 float final_transform[4][4];
 float viewport_scale[4], viewport_bias[4];
 float color_rgba[4];
};
#endif
