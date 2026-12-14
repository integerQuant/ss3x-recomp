#include "gameplay/hud/font_wrap.h"
#include "rendering/fonts/font_draw.h"
#include "rendering/fonts/glyph_producer.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

static int at_least(float a,float b)
{
 enum ssx3_numeric_order c=ssx3_native_original_compare_f32(a,b);
 return c==SSX3_NUM_GREATER||c==SSX3_NUM_EQUAL;
}
int ssx3_hud_font_wrap(const struct ssx3_native_font_instance *f,float scale,const char *input,float width,char *out,size_t capacity,const char **next)
{
 if(!f||!f->asset||!input||!out||capacity<2||!next)return EINVAL;
 uint32_t bits;memcpy(&bits,&f->shadow_x,4);bits&=UINT32_C(0x7fffffff);
 float shadow;memcpy(&shadow,&bits,4);
 width=ssx3_native_original_sub_f32(width,shadow);
 if(ssx3_native_original_compare_f32(width,0)==SSX3_NUM_LESS)width=0;
 const char *start=input;size_t count=0;ptrdiff_t last_space=-1;
 float pen=0.0f,correction=0.0f;
 while(*input){
  unsigned char ch=(unsigned char)*input;
  if(ch==' '){
   if(at_least(pen,width))goto split;
   if(count&&start[count-1]!=' ')last_space=(ptrdiff_t)count-1;
  }
  const struct ssx3_native_glyph *g=ssx3_native_font_find_glyph(&f->asset->lookup,ch);
  if(g){
   float visible=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32((int32_t)g->width+g->offset_x),scale);
   double sum=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(visible),correction);
   pen=ssx3_native_pc24_add_store(sum,pen);
   double advance=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(g->advance),scale);
   correction=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(advance,visible));
  }
  if(at_least(pen,width)&&last_space<0){out[count]=0;*next=input;return 0;}
  out[count++]=(char)ch;++input;
  if(count==capacity-1)break;
 }
 if(!at_least(pen,width)){out[count]=0;*next=NULL;return 0;}
split:
 out[last_space+1]=0;input=start+last_space+1;
 while(*input==' ')++input;
 *next=input;return 0;
}
