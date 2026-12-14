#include "rendering/fonts/font_measure.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>

float ssx3_native_font_advance16(const struct ssx3_native_font *font,uint16_t code)
{
 const struct ssx3_native_glyph *glyph=ssx3_native_font_find_glyph(font,code);
 return glyph?ssx3_native_original_i32_f32(glyph->advance):0.0f;
}
float ssx3_native_font_advance8(const struct ssx3_native_font *font,uint8_t code)
{
 int8_t signed_code;memcpy(&signed_code,&code,sizeof code);
 return ssx3_native_font_advance16(font,(uint16_t)(int32_t)signed_code);
}
/* Original FCOMP selectors keep the old value only on a strict comparison.
 * Equal/unordered therefore selects the incoming stored bits. */
static float lower(float old,float next)
{return ssx3_native_original_compare_f32(old,next)==SSX3_NUM_LESS?old:next;}
static float upper(float old,float next)
{return ssx3_native_original_compare_f32(old,next)==SSX3_NUM_GREATER?old:next;}
float ssx3_native_font_measure16(const struct ssx3_native_font_instance *font,
 float scale_x,float scale_y,const uint16_t *text,float bounds[4],uint8_t use_advance)
{
 float local[4];if(!bounds)bounds=local;
 for(unsigned i=0;i<4;i++)bounds[i]=0.0f;
 float pen=0.0f;
 for(;*text;text++){
  const struct ssx3_native_glyph *glyph=ssx3_native_font_find_glyph(&font->asset->lookup,*text);
  if(!glyph)continue;
  float advance=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(glyph->advance),scale_x);
  float next=ssx3_native_original_mul_add_f32(ssx3_native_original_i32_f32(glyph->offset_x),scale_x,pen);
  bounds[0]=lower(bounds[0],next);
  next=ssx3_native_original_mul_add_f32(ssx3_native_original_i32_f32(glyph->offset_y),scale_y,0.0f);
  bounds[1]=lower(bounds[1],next);
  int32_t bottom=(int32_t)glyph->height+glyph->offset_y;
  next=ssx3_native_original_mul_add_f32(ssx3_native_original_i32_f32(bottom),scale_y,0.0f);
  bounds[3]=upper(bounds[3],next);
  if(!use_advance){
   int32_t right=(int32_t)glyph->width+glyph->offset_x;
   next=ssx3_native_original_mul_add_f32(ssx3_native_original_i32_f32(right),scale_x,pen);
  }else next=ssx3_native_original_add_f32(advance,pen);
  bounds[2]=upper(bounds[2],next);
  pen=ssx3_native_original_add_f32(advance,pen);
 }
 /* These are source additions, including negative left/top metrics. */
 float width=ssx3_native_original_add_f32(bounds[0],bounds[2]);
 float height=ssx3_native_original_add_f32(bounds[3],bounds[1]);
 bounds[2]=width;bounds[3]=height;
 float shadow=font->shadow_x;
 if(ssx3_native_original_compare_f32(shadow,0.0f)==SSX3_NUM_LESS){
  bounds[0]=ssx3_native_original_sub_f32(bounds[0],shadow);
  bounds[2]=ssx3_native_original_sub_f32(bounds[2],font->shadow_x);
 }else bounds[2]=ssx3_native_original_add_f32(width,font->shadow_x);
 shadow=font->shadow_y;
 if(ssx3_native_original_compare_f32(shadow,0.0f)==SSX3_NUM_LESS){
  bounds[1]=ssx3_native_original_sub_f32(bounds[1],shadow);
  bounds[3]=ssx3_native_original_sub_f32(bounds[3],font->shadow_y);
 }else bounds[3]=ssx3_native_original_add_f32(height,font->shadow_y);
 return ssx3_native_original_load_store_f32(bounds[2]);
}
