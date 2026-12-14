#include "gameplay/hud/draw.h"
#include "gameplay/hud/layout.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "gameplay/views/layout.h"
#include "services/game/game_configuration.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/fonts/font_resource.h"
#include "rendering/fonts/font_measure.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int ssx3_hud_draw_layout_text(struct ssx3_hud_notice *h,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope,struct ssx3_native_font_resource *resource,unsigned index,
 const char *text,uint8_t mirror,const float *scale_adjust,const float *offset,
 const float *color_override,float *output,int horizontal,int vertical)
{
 if(!scope||!h||!h->game||!h->game->views||!r||!r->current_draw_state||!banks||!resource||!resource->constructed||!text||index>=80)return EINVAL;
 const struct ssx3_hud_layout *layout=&scope->layouts[index];
 struct ssx3_native_font_instance *font=&resource->style;
 float x=ssx3_native_original_i32_f32(layout->position[0]);
 float y=ssx3_native_original_i32_f32(layout->position[1]);
 float sx=layout->scale[0],sy=layout->scale[1];
 if(scale_adjust){sx=ssx3_native_original_mul_f32(sx,scale_adjust[0]);sy=ssx3_native_original_mul_f32(sy,scale_adjust[1]);}
 font->scale_x=ssx3_native_original_mul_f32(sx,font->base_scale_x);
 font->scale_y=ssx3_native_original_mul_f32(sy,font->base_scale_y);
 uint16_t wide[256];size_t n=0;
 while(text[n]){if(n>=255)return EOVERFLOW;wide[n]=(uint8_t)text[n];++n;}wide[n]=0;
 float bounds[4];(void)ssx3_native_font_measure16(font,font->scale_x,font->scale_y,wide,bounds,0);
 float size[2]={bounds[2],bounds[3]};float *pos[2]={&x,&y};
 if(horizontal==127)horizontal=layout->horizontal;
 if(vertical==127)vertical=layout->vertical;
 if(mirror&1u){x=ssx3_native_original_sub_f32(640.0f,x);if(!(mirror&2u))horizontal=-horizontal;}
 for(unsigned i=0;i<2;i++){
  int align=i?vertical:horizontal;
  if(align>=0){double extent=ssx3_native_pc24_load_extended(size[i]);
   if(!align)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   *pos[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,*pos[i]));
  }
 }
 if(offset){x=ssx3_native_original_add_f32(x,offset[0]);y=ssx3_native_original_add_f32(y,offset[1]);}
 if(output){output[0]=x;output[1]=y;output[2]=size[0];output[3]=size[1];}
 const float *color=color_override?color_override:layout->color;
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 memcpy(font->color,color,sizeof font->color);
 font->shadow_color[0]=color[0];font->shadow_color[1]=font->shadow_color[2]=font->shadow_color[3]=0;
 ssx3_native_font_draw8(r,banks,font,x,y,(const uint8_t *)text);
 font->shadow_color[0]=1;font->shadow_color[1]=font->shadow_color[2]=font->shadow_color[3]=0;
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}

int ssx3_hud_currency_format(struct ssx3_hud_notice *h,int32_t value,char out[32])
{
 if(!h->configuration||!h->game->process->frontend||!h->game->process->frontend->services)return ENODATA;
 int present=0,e=ssx3_game_services_kind_access(h->game->process->frontend->services,4,&present);if(e)return e;
 unsigned language=(h->configuration->current.flags>>22)&7u;
 char separator=language==0?',':language==2?'.':' ';int prefix=language!=1&&language!=3;
 uint32_t magnitude=value<0?0u-(uint32_t)value:(uint32_t)value;int32_t signed_magnitude;memcpy(&signed_magnitude,&magnitude,4);
 char raw[16];int len=snprintf(raw,sizeof raw,"%d",signed_magnitude);if(len<0||(size_t)len>=sizeof raw)return EOVERFLOW;
 size_t n=0,length=(size_t)len;if(prefix){out[n++]='$';out[n++]=' ';}if(value<0)out[n++]='-';
 for(size_t i=0;i<length;i++){if(i&&(length-i)%3==0)out[n++]=separator;out[n++]=raw[i];}
 if(!prefix){out[n++]=' ';out[n++]='$';}out[n]=0;return 0;
}

int ssx3_hud_notice_draw_mission_banner(struct ssx3_hud_notice *h,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!h||!h->game||!h->game->process||!h->game->views||!h->process||!h->hud_font||!h->hud_font->constructed||!r||!r->current_draw_state||!banks)return EINVAL;
 float alpha=1.0f;
 if(ssx3_native_original_compare_f32(h->source_3c0,h->process->source_2fb9fc)==SSX3_NUM_GREATER){
  double a=ssx3_native_pc24_sub_extended(h->source_3c0,h->process->source_2fb9fc);
  a=ssx3_native_pc24_divide_memory(a,h->process->source_2fb9fc);
  alpha=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(a,1.0f));
 }
 double mix=ssx3_native_pc24_sub_extended(1.0f,h->process->source_2fba00);
 mix=ssx3_native_pc24_mul_extended(mix,h->source_3c0);
 float factor=ssx3_native_pc24_add_store(mix,h->process->source_2fba00);
 const struct ssx3_hud_layout *layout=scope->layouts;
 float color[4];memcpy(color,layout[58].color,sizeof color);
 color[0]=ssx3_native_original_mul_f32(color[0],alpha);
 float scale[2]={factor,factor};
 int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,58,"MISSION SUCCESS",0,scale,NULL,color,NULL,127,127);if(e)return e;
 if(h->source_3c8>0){
  memcpy(color,layout[59].color,sizeof color);
  color[0]=ssx3_native_original_mul_f32(color[0],alpha);
  char text[32];e=ssx3_hud_currency_format(h,h->source_3c8,text);if(e)return e;
  e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,59,text,0,scale,NULL,color,NULL,127,127);
 }
 return e;
}
