#include "rendering/startup/graphics_owner.h"
#include "rendering/scene/occlusion.h"
#include <stdint.h>
#include <string.h>

float ssx3_native_occlusion_density(const struct ssx3_vk_runtime_draw_request *q,unsigned samples)
{
 float x=q->canvas_x_scale?q->canvas_x_scale:q->projection_x_scale?q->projection_x_scale:1.0f;
 float width=q->logical_width?(float)q->logical_width:(float)q->width;
 float height=q->logical_height?(float)q->logical_height:(float)q->height;
 return (q->viewport.width*x/width)*(q->viewport.height/height)*(float)samples;
}
float ssx3_native_occlusion_fraction(const struct ssx3_game_query_slot *slot,int32_t pixels)
{
 if(pixels<=0||!(slot->samples_per_pixel>0.0f))return 0.0f;
 float count=ssx3_native_original_u32_f32(slot->samples);
 float denominator=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(pixels),slot->samples_per_pixel);
 if(count>=denominator)return 1.0f;
 return ssx3_native_original_div_f32(count,denominator);
}

/* Original 1CC890 consumes four 24-byte source strides. Program30 reads
 * only XYZ and BGRA at +16; no UV or input W is consumed. Bounds and owner
 * admission cover the whole copy before the native GPU operation begins. */
int ssx3_renderer_submit_occlusion(struct ssx3_renderer *r,
 const struct ssx3_occlusion_command *command)
{
 if(!r || !command || !command->slot)return 0;
 int32_t bank=r->frame_number%3;
 if(bank<0 || !r->quad_streams[bank])return 0;
 const struct ssx3_native_stream *source=r->quad_streams[bank];
 uint64_t offset=(uint64_t)command->first_vertex*24u;
 if(!source->bytes || offset>source->size || 92u>source->size-offset)return 0;
 struct ssx3_vk_occlusion_vertex vertices[4];
 const unsigned char *bytes=source->bytes+(size_t)offset;
 for(unsigned i=0;i<4;i++) {
  memcpy(vertices[i].position,bytes+i*24u,12);
  memcpy(&vertices[i].color_bgra,bytes+i*24u+16,4);
 }
 struct ssx3_vk_runtime_draw_request request={0};
 if(!ssx3_renderer_draw_request(r,&request))return 0;
 request.vertices=vertices;request.vertex_count=4;
 request.vertex_layout=SSX3_VK_VERTEX_OCCLUSION;
 request.fragment_kind=SSX3_VK_FRAGMENT_OCCLUSION;
 request.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
 request.measure_visibility=1;
 if(!ssx3_graphics_queue_occlusion(r->graphics,&request,command->slot))return 0;
 command->slot->samples_per_pixel=ssx3_native_occlusion_density(&request,r->graphics->target_samples);
 return 1;
}
