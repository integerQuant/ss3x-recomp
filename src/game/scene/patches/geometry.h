#ifndef SSX3_NATIVE_PATCH_GEOMETRY_H
#define SSX3_NATIVE_PATCH_GEOMETRY_H
#include <stdint.h>
struct ssx3_native_frame_packet_arena;
struct ssx3_patch_command;
struct ssx3_patch_strip;
struct ssx3_patch_stream_selection;
struct ssx3_vk_patch_vertex;
struct ssx3_vk_runtime_draw_request;
struct ssx3_patch_bounds {float low[4],high[4];};
int ssx3_patch_outside_view(const struct ssx3_patch_bounds *,const struct ssx3_vk_runtime_draw_request *);
struct ssx3_native_patch_geometry {
 const struct ssx3_patch_bounds *bounds;
 struct ssx3_vk_patch_vertex *vertices;
 const uint16_t *indices;
 uint32_t vertex_count;
 uint32_t skipped_vertices;
 unsigned borrowed;
};
/* Copies native source values at the actual draw admission. The caller owns
 * the result until the Vulkan request has copied it, including on failure. */
int ssx3_native_patch_geometry_copy(struct ssx3_native_patch_geometry *,
 const struct ssx3_patch_command *,const struct ssx3_patch_strip *,
 const struct ssx3_patch_stream_selection *);
int ssx3_native_patch_geometry_prepare(struct ssx3_native_patch_geometry *,struct ssx3_native_frame_packet_arena *,
 struct ssx3_vk_patch_vertex **scratch,uint32_t *scratch_cap,
 const struct ssx3_patch_command *,const struct ssx3_patch_strip *,
 const struct ssx3_patch_stream_selection *);
void ssx3_native_patch_geometry_close(struct ssx3_native_patch_geometry *);
#endif
