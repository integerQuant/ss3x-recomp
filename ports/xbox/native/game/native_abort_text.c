#include "native_abort_text.h"
#include "native_renderer_numeric.h"
#include <emmintrin.h>
#include <stdint.h>
static const struct ssx3_native_glyph *glyph(const struct ssx3_native_abort_font *f,uint16_t code)
{
 if((int32_t)code<f->first)return 0;
 if((int32_t)code<=f->last)return &f->glyphs[(int32_t)code-f->first];
 size_t low=(size_t)(f->last-f->first),high=f->count;
 do {size_t m=(low+high)/2;const struct ssx3_native_glyph *g=&f->glyphs[m];
  if(code==g->codepoint)return g;if(code<g->codepoint)high=m;else low=m+1;
 } while(low<high);
 return 0;
}
static float f32(int32_t x){return ssx3_native_original_i32_f32(x);}
static float mul(float a,float b){return ssx3_native_original_mul_f32(a,b);}
static float add(float a,float b){return ssx3_native_original_add_f32(a,b);}
static float sub(float a,float b){return ssx3_native_original_sub_f32(a,b);}
static float muladd(float a,float b,float c){return ssx3_native_original_mul_add_f32(a,b,c);}
static float muladd2(float a,float b,float c,float d)
{double x=ssx3_native_pc24_mul_pair_extended(a,b);x=ssx3_native_pc24_add_memory_extended(x,c);return ssx3_native_pc24_add_store(x,d);}
static float min_floor(float old,float x)
{int32_t a=ssx3_float_to_game_int(old),b=ssx3_native_original_floor_i32_f32(x);return f32(a<b?a:b);}
static float max_ceil(float old,float x)
{int32_t a=ssx3_float_to_game_int(old),b=ssx3_native_original_ceil_i32_f32(x);return f32(a>b?a:b);}
void ssx3_abort_text_measure(const struct ssx3_native_abort_font *f,const struct ssx3_abort_text_style *s,const uint16_t *text,size_t n,float scale,float bounds[4])
{
 float sx=mul(scale,s->scale_x),sy=mul(scale,s->scale_y);for(unsigned i=0;i<4;i++)bounds[i]=0;
 float x=mul(f32(f->origin_x),sx),y=mul(f32(f->origin_y),sy);
 for(size_t i=0;i<n&&text[i];i++){
  if(text[i]=='#'){float k=ssx3_native_original_div_f32(scale,2);sx=mul(k,s->scale_x);sy=mul(k,s->scale_y);continue;}
  if(text[i]=='$'){sx=mul(scale,s->scale_x);sy=mul(scale,s->scale_y);continue;}
  const struct ssx3_native_glyph *g=glyph(f,text[i]);if(!g)continue;
  bounds[0]=min_floor(bounds[0],muladd(f32(g->offset_x),sx,x));
  bounds[1]=min_floor(bounds[1],muladd(f32((int)g->offset_y+g->height),sy,y));
  bounds[2]=max_ceil(bounds[2],muladd(f32((int)g->offset_x+g->width),sx,x));
  bounds[3]=max_ceil(bounds[3],muladd(f32(g->offset_y),sy,y));
  x=muladd(f32(g->advance),sx,x);
 }
 /* E959F stores width before height and performs the integer return
  * conversion even when the caller consumes only the bounds. */
 float width=sub(bounds[2],bounds[0]);
 double height=ssx3_native_pc24_sub_extended(bounds[3],bounds[1]);
 bounds[2]=width;bounds[3]=ssx3_native_pc24_store_extended(height);
 (void)ssx3_float_to_game_int(width);
}
static int draw_glyph(const struct ssx3_native_abort_font *f,const struct ssx3_abort_text_style *s,struct ssx3_immediate_quads *q,struct ssx3_native_texture *texture,const struct ssx3_native_glyph *g,float *x,float y,float scale,const float color[4])
{
 float sx=mul(scale,s->scale_x),sy=mul(scale,s->scale_y);
 *x=muladd2(f32(f->origin_x),sx,s->offset_x,*x);
 y=muladd2(f32(f->origin_y),sy,s->offset_y,y);
 float uv=ssx3_native_original_div_f32(1.0f,f32((int32_t)f->atlas_size));
 float u0=mul(f32(g->u),uv),v0=mul(f32(g->v),uv);
 float u1=mul(f32((int)g->u+g->width),uv),v1=mul(f32((int)g->v+g->height),uv);
 float halfw=ssx3_native_original_mul3_f32(f32(g->width),sx,0.5f);
 float halfh=ssx3_native_original_mul3_f32(f32(g->height),sy,0.5f);
 float cx=muladd2(f32(g->offset_x),sx,*x,halfw);
 float cy=muladd2(f32(g->offset_y),sy,halfh,y);
 /* EA0FA..EA132 retains two SSE basis products and two ordered
  * add/subtract stages, including their zero lanes and FP exceptions. */
 __m128 center=_mm_set_ps(1,0,cy,cx);
 __m128 dx=_mm_mul_ps(_mm_set_ps(0,0,0,1),_mm_set1_ps(halfw));
 __m128 dy=_mm_mul_ps(_mm_set_ps(0,0,1,0),_mm_set1_ps(halfh));
 float lo[4],hi[4];
 _mm_storeu_ps(lo,_mm_sub_ps(_mm_sub_ps(center,dx),dy));
 _mm_storeu_ps(hi,_mm_add_ps(_mm_add_ps(center,dx),dy));
 if(!ssx3_immediate_quads_add_textured(q,lo[0],lo[1],hi[0],hi[1],u0,v0,v1,u1,color,texture))return 0;
 *x=muladd(f32(g->advance),sx,*x);return 1;
}
int ssx3_abort_text_draw(struct ssx3_native_abort_font *f,const struct ssx3_abort_text_style *s,struct ssx3_immediate_quads *q,struct ssx3_native_texture *texture,const uint16_t *text,size_t n,float center_x,float center_y,float scale,const float color[4])
{
 if(!f||!f->glyphs||!f->atlas_rgba||!s||!q||!texture||!text||!color)return 0;
 size_t end=0,lines=0;while(end<n&&text[end]){if(text[end]=='\\')lines++;end++;}if(end==n)return 0;
 double shift_stage=ssx3_native_pc24_mul_pair_extended(f32((int32_t)lines),f32(f->line_height));
 shift_stage=ssx3_native_pc24_mul_extended(shift_stage,scale);
 float shift=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(shift_stage,0.5f));
 size_t start=0;uint32_t row=0;
 for(size_t i=0;i<=end;i++)if(i==end||text[i]=='\\'){
  size_t len=i-start;if(len>255)return 0;float bounds[4];ssx3_abort_text_measure(f,s,text+start,len,scale,bounds);
  float width=bounds[2];double half=ssx3_native_pc24_mul_pair_extended(width,0.5f);
  float x=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(half,center_x));
  uint32_t product=(uint32_t)f->line_height*row;double advance=ssx3_native_pc24_mul_pair_extended(f32((int32_t)product),scale);
  double baseline=ssx3_native_pc24_sub_extended(center_y,shift);float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(advance,baseline));
  float active=scale;for(size_t j=start;j<i;j++){
   if(text[j]=='#'){active=ssx3_native_original_div_f32(scale,2);continue;}
   if(text[j]=='$'){active=scale;continue;}
   const struct ssx3_native_glyph *g=glyph(f,text[j]);if(g&&!draw_glyph(f,s,q,texture,g,&x,y,active,color))return 0;
  }
  start=i+1;row++;
 }
 return 1;
}
