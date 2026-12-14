#include "gameplay/hud/music_draw.h"
#include "gameplay/hud/notice.h"
#include "gameplay/hud/layout.h"
#include "rendering/fonts/font_resource.h"
#include "frontend/ui/textures.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/commands/strip_producer.h"
#include <errno.h>
#include <string.h>
static float align(float position,float extent,int mode)
{
 if(mode<0)return position;
 double offset=ssx3_native_pc24_mul_pair_extended(extent,1);
 if(!mode)offset=ssx3_native_pc24_mul_extended(offset,0.5f);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(offset,position));
}
int ssx3_hud_music_draw(struct ssx3_hud_notice *h,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_hud_layout *layouts,unsigned single)
{
 if(!h||!h->process||!r||!r->owner||!r->current_draw_state||!banks||!layouts)return EINVAL;
 if(!r->owner->viewport_limit_initialized||!h->hud_font||!h->hud_font->constructed||
    !h->fe_font||!h->fe_font->constructed)return ENODATA;
 if(h->source_3a4<0||h->source_3a4>5)return EOVERFLOW;
 const struct ssx3_hud_layout *layout=&layouts[60];
 struct ssx3_hud_notice_process *p=h->process;
 float inverse=ssx3_native_original_div_f32(1,r->owner->viewport_factors[1]);
 float sx=layout->scale[0],sy=ssx3_native_original_mul_f32(layout->scale[1],inverse);
 float width=h->source_3ac,height=ssx3_native_original_mul_f32(h->source_3b0,inverse);
 float x=align(ssx3_native_original_i32_f32(layout->position[0]),width,layout->horizontal);
 float y=align(ssx3_native_original_i32_f32(layout->position[1]),height,layout->vertical);
 if(ssx3_native_original_compare_f32(h->source_194,1)==SSX3_NUM_LESS){
  float q=ssx3_native_original_sub_f32(1,h->source_194);q=ssx3_native_original_mul_f32(q,q);
  if(single){
   double offset=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(width),x),p->source_2fba90);
   offset=ssx3_native_pc24_mul_extended(offset,q);
   x=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(offset,x));
  }else{
   double offset=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(p->source_2fba94),480),y);
   y=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(offset,q),y);
  }
 }
 const float widths[3]={42,ssx3_native_original_sub_f32(width,56),14};
 float bottom=ssx3_native_original_add_f32(height,y),left=x;
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|
  ((uint32_t)(int32_t)layout->sort<<26);
 for(unsigned i=0;i<3;i++){
  const struct ssx3_ui_texture_element *t=h->texture_slots[20+i];if(!t)return ENODATA;
  float right=ssx3_native_original_add_f32(left,widths[i]);
  float u0=t->coordinate[1],v0=t->coordinate[0],u1=t->coordinate[2],v1=t->coordinate[3];
  struct ssx3_native_strip_vertex vertices[4]={
   {u0,v0,128,128,128,128,{left,y,0}},{u1,v0,128,128,128,128,{right,y,0}},
   {u0,v1,128,128,128,128,{left,bottom,0}},{u1,v1,128,128,128,128,{right,bottom,0}}};
  uint16_t selector=(uint16_t)(uint32_t)t->texture_selector;
  memcpy(&r->current_draw_state->texture_id[0],&selector,sizeof selector);
  ssx3_native_produce_strip(r,banks,4,vertices);left=right;
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 }
 struct ssx3_native_font_instance *heading=&h->hud_font->style,*body=&h->fe_font->style;
 heading->scale_x=ssx3_native_original_mul_f32(sx,heading->base_scale_x);
 heading->scale_y=ssx3_native_original_mul_f32(sy,heading->base_scale_y);
 float body_y=ssx3_native_original_mul_f32(sy,p->source_2fbadc);
 float body_x=ssx3_native_original_mul_f32(sx,p->source_2fbadc);
 body->scale_x=ssx3_native_original_mul_f32(body_x,body->base_scale_x);
 body->scale_y=ssx3_native_original_mul_f32(body_y,body->base_scale_y);
 heading->shadow_x=heading->shadow_y=body->shadow_x=body->shadow_y=0;
 y=ssx3_native_original_add_f32(y,p->source_2fbaa4);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|
  ((uint32_t)((int32_t)layout->sort+2)<<26);
 int e=0;
 for(int32_t i=0;i<h->source_3a4;i++){
  struct ssx3_native_font_instance *font=body;unsigned color=1;
  if(i>h->source_3a8)color=2;else if(!i){font=heading;color=0;}
  memcpy(font->color,p->music_colors[color],sizeof font->color);
  font->color[0]=ssx3_native_original_mul_f32(font->color[0],h->source_198);
  struct ssx3_hud_music_line *line=&h->music_lines[i];
  float text_x;
  if(layout->horizontal<0)text_x=ssx3_native_original_add_f32(x,p->source_2fbaa0);
  else if(!layout->horizontal){
   double offset=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(width,line->width),0.5f);
   text_x=ssx3_native_pc24_add_store(offset,x);
  }else text_x=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(
   ssx3_native_pc24_sub_extended(x,p->source_2fbaa0),line->width));
  ssx3_native_font_draw8(r,banks,font,text_x,y,(const uint8_t *)line->text);
  y=ssx3_native_original_mul_add_f32(inverse,line->height,y);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
 }
 heading->shadow_x=heading->shadow_y=body->shadow_x=body->shadow_y=2;
 return e;
}
