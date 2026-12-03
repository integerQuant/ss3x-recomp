#ifndef SSX3_NATIVE_FRAME_PACKET_H
#define SSX3_NATIVE_FRAME_PACKET_H
#include "gpu_vulkan_runtime_draw.h"
/* Owned Source-side draw data, admitted before its producer's stack or
 * mutable geometry can be reused. Image owners are held by the frame. */
struct ssx3_native_frame_packet;
int ssx3_native_frame_packet_create(struct ssx3_native_frame_packet **,const struct ssx3_vk_runtime_draw_request *);
const struct ssx3_vk_runtime_draw_request *ssx3_native_frame_packet_request(const struct ssx3_native_frame_packet *);
void ssx3_native_frame_packet_destroy(struct ssx3_native_frame_packet **);
#endif
