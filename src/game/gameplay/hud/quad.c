#include "gameplay/hud/quad.h"
#include "frontend/ui/textures.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/commands/strip_producer.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
int ssx3_hud_quad_draw(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_ui_texture_element *e,const float position[2],const float size[2],
 const float scale[2],const float color[4])
{
 if(!r||!banks||!r->current_draw_state)return EINVAL;
 if(!e)return 0;
 if(!position||!size||!scale||!color)return EINVAL;
 uint16_t selector=(uint16_t)(uint32_t)e->texture_selector;
 memcpy(&r->current_draw_state->texture_id[0],&selector,sizeof selector);
 int32_t alpha=(int32_t)ssx3_native_original_ui_color_128(color[0]);
 int32_t red=(int32_t)ssx3_native_original_ui_color_128(color[1]);
 int32_t green=(int32_t)ssx3_native_original_ui_color_128(color[2]);
 int32_t blue=(int32_t)ssx3_native_original_ui_color_128(color[3]);
 float right=ssx3_native_original_mul_add_f32(scale[0],size[0],position[0]);
 float bottom=ssx3_native_original_mul_add_f32(scale[1],size[1],position[1]);
 float u0=e->coordinate[1],u1=e->coordinate[2],v0=e->coordinate[0],v1=e->coordinate[3];
 struct ssx3_native_strip_vertex vertices[4]={
  {u0,v0,red,green,blue,alpha,{position[0],position[1],0}},
  {u1,v0,red,green,blue,alpha,{right,position[1],0}},
  {u0,v1,red,green,blue,alpha,{position[0],bottom,0}},
  {u1,v1,red,green,blue,alpha,{right,bottom,0}}};
 ssx3_native_produce_strip(r,banks,4,vertices);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
