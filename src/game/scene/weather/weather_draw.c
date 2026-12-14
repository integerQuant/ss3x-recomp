#include "scene/weather/weather.h"
#include "rendering/startup/graphics_owner.h"
/* The Source operation lends its real effect-geometry view until the MAIN
 * draw admission copies the 32-byte vertices and semantic uniform block.
 * Its stage-3 texture is the actual selector copied by the producer. */
int ssx3_renderer_submit_weather(struct ssx3_renderer *r,const void *vertices,
 uint32_t count,const struct ssx3_vk_weather_point_uniforms *uniforms)
{
 if(!r || !r->graphics || !vertices || !count || !uniforms)return 0;
 struct ssx3_vk_runtime_draw_request request={0};
 if(!ssx3_renderer_draw_request(r,&request))return 0;
 request.vertices=vertices;request.vertex_count=count;
 request.vertex_layout=SSX3_VK_VERTEX_WEATHER;
 request.fragment_kind=SSX3_VK_FRAGMENT_WEATHER;
 request.weather_uniforms=uniforms;
 request.topology=VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
 const struct ssx3_graphics_material_inputs inputs={.count=1,.stage={3}};
 return ssx3_graphics_queue_draw(r->graphics,&request,&inputs);
}
