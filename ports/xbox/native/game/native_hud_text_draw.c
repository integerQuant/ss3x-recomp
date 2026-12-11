#include "native_hud_draw.h"
#include "native_gameplay_owner.h"
#include "native_game_view_layout.h"
#include "native_font_resource.h"
#include "native_renderer_internal.h"
#include "native_renderer_numeric.h"
#include "native_strip_producer.h"
#include "native_graphics_owner.h"
#include "native_widescreen.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

int ssx3_hud_text_draw(struct ssx3_hud_text *t,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const float position[2],const float scale[2],
 const float color[4],int horizontal,int vertical,unsigned sort)
{
 if(!t||!r||!r->current_draw_state||!banks||!position||!scale||!color||sort>63)return EINVAL;
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|(sort<<26);
 if(!t->piece_count)return 0;
 if(!t->font||!t->font->constructed)return ENODATA;
 struct ssx3_native_font_instance *font=&t->font->style;
 float shadow[4];memcpy(shadow,font->shadow_color,sizeof shadow);
 float shadow_alpha=ssx3_native_original_mul_f32(shadow[0],color[0]);
 float sy=ssx3_native_original_mul_f32(scale[1],t->scale_y);
 float sx=ssx3_native_original_mul_f32(scale[0],t->scale_x);
 font->scale_x=ssx3_native_original_mul_f32(sx,font->base_scale_x);
 font->scale_y=ssx3_native_original_mul_f32(sy,font->base_scale_y);
 memcpy(font->color,color,sizeof font->color);
 font->shadow_color[0]=shadow_alpha;
 float x=position[0],y=position[1];
 if(horizontal>=0){double w=ssx3_native_pc24_mul_pair_extended(scale[0],t->width);
  if(!horizontal)w=ssx3_native_pc24_mul_extended(w,0.5f);
  x=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(w,x));
 }
 if(vertical>=0){double height=ssx3_native_pc24_mul_pair_extended(scale[1],t->height);
  if(!vertical)height=ssx3_native_pc24_mul_extended(height,0.5f);
  y=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(height,y));
 }
 float text_y_offset=ssx3_native_original_mul_f32(scale[1],t->y_offset);
 double center=ssx3_native_pc24_mul_pair_extended(scale[1],t->height);
 center=ssx3_native_pc24_mul_extended(center,0.5f);
 float center_y=ssx3_native_pc24_add_store(center,y);
 int32_t a=(int32_t)ssx3_native_original_ui_color_128(color[0]);
 int32_t red=(int32_t)ssx3_native_original_ui_color_128(color[1]);
 int32_t green=(int32_t)ssx3_native_original_ui_color_128(color[2]);
 int32_t blue=(int32_t)ssx3_native_original_ui_color_128(color[3]);
 int e=0;
 for(unsigned i=0;i<t->piece_count;i++){
  struct ssx3_hud_text_piece *piece=&t->pieces[i];
  if(!(i&1u)){
   if(!piece->text){e=ENODATA;break;}
   if(*piece->text){
    float text_y=ssx3_native_original_add_f32(y,text_y_offset);
    ssx3_native_font_draw16(r,banks,font,x,text_y,piece->text);
    x=ssx3_native_original_mul_add_f32(scale[0],piece->width,x);
   }
  }else{
   struct ssx3_hud_button_asset *b=piece->button;if(!b){e=ENODATA;break;}
   float height=ssx3_native_original_mul_f32(scale[1],b->height);
   float width=ssx3_native_original_mul_f32(scale[0],b->width);
   float right=ssx3_native_original_add_f32(width,x);
   double half=ssx3_native_pc24_mul_pair_extended(height,0.5f);
   float top=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(half,center_y));
   float bottom=ssx3_native_original_add_f32(height,top);
   float u0=b->coordinate[0],v0=b->coordinate[1],u1=b->coordinate[2],v1=b->coordinate[3];
   struct ssx3_native_strip_vertex v[4]={
    {u0,v0,red,green,blue,a,{x,top,0}},{u1,v0,red,green,blue,a,{right,top,0}},
    {u0,v1,red,green,blue,a,{x,bottom,0}},{u1,v1,red,green,blue,a,{right,bottom,0}}};
   uint16_t selector=(uint16_t)(uint32_t)b->texture_selector;
   memcpy(&r->current_draw_state->texture_id[0],&selector,sizeof selector);
   ssx3_native_produce_strip(r,banks,4,v);x=right;
  }
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
 }
 memcpy(font->shadow_color,shadow,sizeof shadow);
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 return e;
}

int ssx3_hud_notice_draw_skip(struct ssx3_hud_notice *h,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks)
{
 if(!h||!r||!r->current_draw_state||!banks)return EINVAL;
 struct ssx3_hud_text *t=&h->text_objects[3];
 if(!t->font||!t->font->constructed)return ENODATA;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(h->source_c94,0.5f);
 double alpha=order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL?
  ssx3_native_pc24_load_extended(h->source_c94):ssx3_native_pc24_sub_extended(1.0f,h->source_c94);
 alpha=ssx3_native_pc24_mul_extended(alpha,1.0f);
 float color[4]={ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(alpha,alpha)),1,1,1};
 t->font->style.shadow_x=t->font->style.shadow_y=2.0f;
 float position[2]={620,460};const float scale[2]={0x1.666666p+0f,0x1.666666p+0f};
 if(r->graphics&&r->graphics->color_target==r->default_color_target){
  float margin=ssx3_widescreen_margin(r->graphics->default_width,r->graphics->default_height);
  if(margin>0.0f&&r->camera&&r->camera->projection==0.0f&&r->camera->vector[2]>0.0f)
   margin*=r->camera->vector[2]/640.0f;
  if(margin>0.0f){
   if(h->game&&h->game->views&&h->game->views->active_count==1)margin*=1.125f;
   position[0]+=margin;
  }
 }
 return ssx3_hud_text_draw(t,r,banks,position,scale,color,1,1,28);
}
