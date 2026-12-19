#ifndef SSX3_NATIVE_FRAME_PACKET_H
#define SSX3_NATIVE_FRAME_PACKET_H
#include "runtime/vulkan/runtime_draw.h"
/* Owned Source-side draw data, admitted before its producer's stack or
 * mutable geometry can be reused. Image owners are held by the frame. */
struct ssx3_native_frame_packet;
struct ssx3_native_frame_packet_slab;
struct ssx3_native_frame_packet_arena {
 struct ssx3_native_frame_packet_slab *head;
 struct ssx3_native_frame_packet_slab *current;
 struct ssx3_geometry_cache *geometry;
 uint64_t geometry_bytes,reused_bytes,patch_bytes,patch_reused;
 unsigned geometry_initialized;
};
int ssx3_native_frame_packet_create(struct ssx3_native_frame_packet **,const struct ssx3_vk_runtime_draw_request *);
int ssx3_native_frame_packet_create_arena(struct ssx3_native_frame_packet_arena *,struct ssx3_native_frame_packet **,const struct ssx3_vk_runtime_draw_request *);
int ssx3_native_frame_packet_append_glyph(struct ssx3_native_frame_packet_arena *,struct ssx3_native_frame_packet *,const struct ssx3_vk_runtime_draw_request *);
void ssx3_native_frame_packet_arena_reset(struct ssx3_native_frame_packet_arena *);
void ssx3_native_frame_packet_arena_close(struct ssx3_native_frame_packet_arena *);
const struct ssx3_vk_runtime_draw_request *ssx3_native_frame_packet_request(const struct ssx3_native_frame_packet *);
void ssx3_native_frame_packet_destroy(struct ssx3_native_frame_packet **);
#endif
