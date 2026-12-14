#include "gameplay/hud/draw.h"
#include "gameplay/hud/layout.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/layout.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/fonts/font_resource.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

int ssx3_hud_notice_draw_clock(struct ssx3_hud_notice *h,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->process||!h->game||!h->game->views||!r||!banks||!h->hud_font||!h->hud_font->constructed||!h->source_430)return EINVAL;
 const struct ssx3_hud_layout *layout=&scope->layouts[26];
 const float *color=layout->color;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(h->source_3d0,0.5f);
 if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER)color=h->process->clock_color;
 float x=ssx3_native_original_i32_f32(layout->position[0]);
 float y=ssx3_native_original_i32_f32(layout->position[1]);
 float scale_x=layout->scale[0],scale_y=layout->scale[1];
 int fractions=(h->hud_flags&8u)!=0;
 float n=fractions?4.0f:3.0f;
 struct ssx3_native_font_instance *font=&h->hud_font->style;
 float height=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(h->hud_font->data.line_height),font->base_scale_y);
 double sep=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(h->source_16c),ssx3_native_pc24_load_extended(4.0f));
 double gaps=ssx3_native_pc24_sub_extended(n,1.0f);
 gaps=ssx3_native_pc24_mul_registers(gaps,sep);
 double width=ssx3_native_pc24_mul_pair_extended(n,h->source_170);
 width=ssx3_native_pc24_add_registers(width,gaps);
 float size[2]={ssx3_native_pc24_store_extended(width),height};
 for(unsigned i=0;i<2;i++){
  int align=i?layout->vertical:layout->horizontal;float scale=i?scale_y:scale_x;
  float *pos=i?&y:&x;
  if(align>=0){double v=ssx3_native_pc24_mul_pair_extended(scale,size[i]);
   if(!align)v=ssx3_native_pc24_mul_extended(v,0.5f);
   *pos=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,*pos));
  }
 }
 font->scale_x=ssx3_native_original_mul_f32(scale_x,font->base_scale_x);
 font->scale_y=ssx3_native_original_mul_f32(scale_y,font->base_scale_y);
 memcpy(font->color,color,sizeof font->color);
 double digit=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(h->source_170),ssx3_native_pc24_load_extended(2.0f));
 float digit_step=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(digit,scale_x));
 double separator=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(h->source_16c),ssx3_native_pc24_load_extended(2.0f));
 float separator_step=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(separator,scale_x));
 float one_offset=ssx3_native_original_mul_f32(scale_x,h->source_178);
 int32_t values[3]={h->source_17c,h->source_180,h->source_184};char text[3][4];
 for(unsigned i=0;i<3;i++){int len=snprintf(text[i],sizeof text[i],"%02d",values[i]);if(len<0||len>=4)return EOVERFLOW;}
 for(unsigned i=0;i<3;i++){
  if(i){ssx3_native_font_draw8(r,banks,font,x,y,(const uint8_t *)h->source_430);
   if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
   x=ssx3_native_original_add_f32(x,separator_step);
  }
  float adjustment=0;
  if(text[i][0]=='1')adjustment=ssx3_native_original_add_f32(one_offset,0);
  if(text[i][1]=='1')adjustment=ssx3_native_original_add_f32(adjustment,one_offset);
  float draw_x=ssx3_native_original_add_f32(x,adjustment);
  ssx3_native_font_draw8(r,banks,font,draw_x,y,(const uint8_t *)text[i]);
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
  x=ssx3_native_original_add_f32(x,digit_step);
 }
 if(fractions){char decimal[16];int len=snprintf(decimal,sizeof decimal,".%02d",h->source_188);
  if(len<0||(size_t)len>=sizeof decimal)return EOVERFLOW;
  ssx3_native_font_draw8(r,banks,font,x,y,(const uint8_t *)decimal);
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 }
 return 0;
}
