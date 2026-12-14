#include "gameplay/hud/draw.h"
#include "gameplay/hud/layout.h"
#include "gameplay/hud/font_wrap.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/layout.h"
#include "rendering/fonts/font_resource.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

int ssx3_hud_draw_wrapped_ascii(struct ssx3_hud_notice *h,unsigned view,const char *text,struct ssx3_native_font_resource *resource,unsigned row,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->views||!resource||!resource->constructed||row>=80||!text||!r||!r->current_draw_state||!banks)return EINVAL;
 const struct ssx3_hud_layout *layout=&scope->layouts[row];
 float width=layout->size[0]>=0?ssx3_native_original_i32_f32(layout->size[0]):0.0f;
 float ignored=layout->size[1]>=0?ssx3_native_original_i32_f32(layout->size[1]):0.0f;(void)ignored;
 float origin_x=ssx3_native_original_i32_f32(layout->position[0]);
 float origin_y=ssx3_native_original_i32_f32(layout->position[1]);
 struct ssx3_native_font_instance *font=&resource->style;
 font->scale_x=ssx3_native_original_mul_f32(layout->scale[0],font->base_scale_x);
 font->scale_y=ssx3_native_original_mul_f32(layout->scale[1],font->base_scale_y);
 char lines[5][50];unsigned count=0;const char *next=text;
 do{
  if(count>=5){font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;return EOVERFLOW;}
  const char *before=next;int e=ssx3_hud_font_wrap(font,font->scale_x,before,width,lines[count],sizeof lines[count],&next);
  if(e||next==before){font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;return e?e:ENOTSUP;}
  count++;
 }while(next);
 memcpy(font->color,layout->color,sizeof font->color);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 float height=ssx3_native_original_mul3_f32(ssx3_native_original_i32_f32(resource->data.line_height),layout->scale[1],font->base_scale_y);
 float total=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32((int32_t)count),height);
 float y=origin_y;
 if(layout->vertical>=0){double v=ssx3_native_pc24_load_extended(total);
  if(!layout->vertical)v=ssx3_native_pc24_mul_extended(v,0.5f);
  y=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,y));
 }
 int e=0;
 for(unsigned i=0;i<count;i++){
  uint16_t wide[50];size_t n=0;while(lines[i][n]){wide[n]=(uint8_t)lines[i][n];++n;}wide[n]=0;
  float measured=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,wide,NULL,0);
  float x=origin_x;int align=layout->horizontal;
  if(view&1u){x=ssx3_native_original_sub_f32(640.0f,origin_x);if(!(view&2u))align=-align;}
  if(align>=0){double v=ssx3_native_pc24_load_extended(measured);
   if(!align)v=ssx3_native_pc24_mul_extended(v,0.5f);
   x=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,x));
  }
  ssx3_native_font_draw8(r,banks,font,x,y,(const uint8_t *)lines[i]);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
  y=ssx3_native_original_add_f32(y,height);
 }
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 return e;
}

int ssx3_hud_notice_draw_effect_text(struct ssx3_hud_notice *h,unsigned view,const char *text,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!h)return EINVAL;
 return ssx3_hud_draw_wrapped_ascii(h,view,text,h->fe_font,29,r,banks,scope);
}
