#include "native_graphics_owner.h"
#include <stdint.h>
#include <string.h>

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
 const struct ssx3_graphics_material_inputs material={0};
 command->slot->available=0;
 if(!ssx3_graphics_draw_begin_material(r->graphics,&request,&material))return 0;
 /* Publish only the actual result produced after the ordinary GPU fence.
  * Native close/discard alone never manufactures an available count. The
  * game's stored counter is intentionally 32-bit, like its source report. */
 if(!r->graphics->visibility_available)return 0;
 uint32_t samples=(uint32_t)r->graphics->visibility_samples;
 if(!ssx3_graphics_draw_close(r->graphics))return 0;
 command->slot->samples=samples;command->slot->available=1;
 return 1;
}
