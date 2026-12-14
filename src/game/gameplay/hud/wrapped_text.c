#include "gameplay/hud/wrapped_text.h"
#include "gameplay/hud/notice.h"
#include "gameplay/hud/layout.h"
#include "rendering/fonts/font_resource.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
static const uint16_t *wide_wrap(struct ssx3_native_font_instance *font,float scale,
 const uint16_t *text,float limit,uint16_t out[50])
{
 uint32_t shadow_bits;float shadow;
 memcpy(&shadow_bits,&font->shadow_x,4);shadow_bits&=UINT32_C(0x7fffffff);memcpy(&shadow,&shadow_bits,4);
 limit=ssx3_native_original_sub_f32(limit,shadow);
 if(ssx3_native_original_compare_f32(limit,0.0f)==SSX3_NUM_LESS)limit=0.0f;
 float width=0.0f,carry=0.0f;size_t i=0;int last=-1;
 while(text[i]&&i<49){
  uint16_t ch=text[i];
  if(ch==' '){
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(width,limit);
   if(order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL)goto split;
   if(i&&text[i-1]!=' ')last=(int)i-1;
  }
  const struct ssx3_native_glyph *g=ssx3_native_font_find_glyph(&font->asset->lookup,ch);
  if(g){
   float edge=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32((int)g->width+g->offset_x),scale);
   width=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
    ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(edge),carry),width));
   carry=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(
    ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(g->advance),scale),edge));
  }
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(width,limit);
  if((order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL)&&last<0){out[i]=0;return text+i;}
  out[i]=ch;++i;
 }
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(width,limit);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){out[i]=0;return NULL;}
split:
 if(last<0){out[i]=0;return text+i;}
 out[last+1]=0;const uint16_t *next=text+last+1;while(*next==' ')++next;return next;
}
static float aligned(float position,float extent,int alignment)
{
 if(alignment<0)return position;
 double offset=ssx3_native_pc24_load_extended(extent);
 if(!alignment)offset=ssx3_native_pc24_mul_extended(offset,0.5f);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(offset,position));
}
int ssx3_hud_wrapped_text_draw(struct ssx3_hud_notice *h,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,struct ssx3_native_font_resource *resource,
 const struct ssx3_hud_layout *layouts,unsigned index,const uint16_t *text,
 unsigned mirror,float bounds[4])
{
 if(!h||!r||!banks||!r->current_draw_state||!layouts||index>=80)return EINVAL;
 if(!resource||!resource->constructed||!h->fe_font||!h->fe_font->constructed)return ENODATA;
 const struct ssx3_hud_layout *layout=&layouts[index];
 struct ssx3_native_font_instance *font=&resource->style,*wrap_font=&h->fe_font->style;
 wrap_font->scale_x=ssx3_native_original_mul_f32(layout->scale[0],wrap_font->base_scale_x);
 wrap_font->scale_y=ssx3_native_original_mul_f32(layout->scale[1],wrap_font->base_scale_y);
 uint16_t lines[5][50];unsigned count=0;int e=0;
 float limit=layouts[29].size[0]<0?0:ssx3_native_original_i32_f32(layouts[29].size[0]);
 while(text){
  if(count==5){e=EOVERFLOW;goto done;}
  const uint16_t *next=wide_wrap(wrap_font,wrap_font->scale_x,text,limit,lines[count++]);
  if(next==text){e=EOVERFLOW;goto done;}
  text=next;
 }
 memcpy(font->color,layout->color,sizeof font->color);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|
  ((uint32_t)(int32_t)layout->sort<<26);
 float line_height=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(resource->data.line_height),layout->scale[1]),font->base_scale_y));
 float total=ssx3_native_original_mul_f32(ssx3_native_original_u32_f32(count),line_height);
 float y=aligned(ssx3_native_original_i32_f32(layout->position[1]),total,layout->vertical);
 if(bounds){bounds[0]=65536;bounds[1]=y;bounds[2]=0;bounds[3]=total;}
 for(unsigned i=0;i<count;i++){
  float width=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,lines[i],NULL,0);
  float x=ssx3_native_original_i32_f32(layout->position[0]);int horizontal=layout->horizontal;
  if(mirror&1u){x=ssx3_native_original_sub_f32(640,x);if(!(mirror&2u))horizontal=-horizontal;}
  x=aligned(x,width,horizontal);
  ssx3_native_font_draw16(r,banks,font,x,y,lines[i]);
  if(bounds){
   if(ssx3_native_original_compare_f32(x,bounds[0])==SSX3_NUM_LESS)bounds[0]=x;
   if(ssx3_native_original_compare_f32(width,bounds[2])==SSX3_NUM_GREATER)bounds[2]=width;
  }
  y=ssx3_native_original_add_f32(y,line_height);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
 }
done:
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 return e;
}
