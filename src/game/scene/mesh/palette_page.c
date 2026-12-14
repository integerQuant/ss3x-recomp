#include "scene/mesh/palette_page.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/resources.h"
#include "services/numeric/renderer_numeric.h"
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
static __m128 mul(__m128 a,__m128 b){__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 add(__m128 a,__m128 b){__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}
static float weight(int16_t value)
{
 float n=ssx3_native_original_i32_f32(value);
 return ssx3_native_original_div_f32(n,100.0f);
}
int ssx3_renderer_mesh_palette_build(struct ssx3_renderer *r,
 const float (*source)[16],size_t source_count,
 const struct ssx3_mesh_influence_view *views,size_t count,
 int packed_algorithm,int non_temporal_variant)
{
 if(!r||!r->owner||(!views&&count)||count>1024||(!source&&source_count)||
    !r->mesh_palettes||r->mesh_palette_count<64)return 0;
 /* Admission is once per operation. No source matrix is invented for the
  * packed branch's unused slots, which genuinely fetch palette element 0. */
 if(count && packed_algorithm && (!source||!source_count))return 0;
 for(size_t i=0;i<count;i++) {
  const struct ssx3_mesh_influence_view *v=&views[i];
  if(v->count<0||v->count>3||(size_t)v->count>v->admitted_count||
     (v->count&&!v->values))return 0;
  for(int32_t j=0;j<v->count;j++)if(v->values[j].palette>=source_count)return 0;
 }
 uint32_t bits=r->mesh_palette_selector+1u;
 bits&=0x8000003fu;
 if(bits&0x80000000u)bits=((bits-1u)|0xffffffc0u)+1u;
 int32_t page;memcpy(&page,&bits,sizeof page);
 r->mesh_palette_selector=bits;
 if(page<0||page>=64)return 0;
 if(!ssx3_renderer_palette_reserve(r->owner,(unsigned)page,count))return 0;
 float (*destination)[16]=ssx3_renderer_palette_page(r->owner,(unsigned)page);
 if(!destination)return 0;
 for(size_t i=0;i<count;i++) {
  const struct ssx3_mesh_influence_view *v=&views[i];__m128 rows[4];
  if(!packed_algorithm) {
   rows[0]=rows[1]=rows[2]=rows[3]=_mm_setzero_ps();
   for(int32_t j=0;j<v->count;j++) {
    float w=ssx3_native_original_load_store_f32(weight(v->values[j].value));
    __m128 scale=_mm_set1_ps(w),products[4];
    const float *matrix=source[v->values[j].palette];
    for(unsigned k=0;k<4;k++)products[k]=mul(_mm_loadu_ps(matrix+k*4),scale);
    for(unsigned k=0;k<4;k++)rows[k]=add(rows[k],products[k]);
   }
  } else {
   float scales[3]={0.0f,0.0f,0.0f};unsigned indices[3]={0,0,0};
   for(int32_t j=0;j<v->count;j++) {
    float w=weight(v->values[j].value);uint32_t bits;
    memcpy(&bits,&w,sizeof bits);bits=(bits&0xffffff00u)|v->values[j].palette;
    memcpy(&scales[j],&bits,sizeof bits);indices[j]=v->values[j].palette;
   }
   if(!non_temporal_variant)for(unsigned j=0;j<3;j++)
    scales[j]=ssx3_native_original_load_store_f32(scales[j]);
   __m128 products[3][4];
   for(unsigned j=0;j<3;j++) {
    __m128 scale=_mm_set1_ps(scales[j]);
    for(unsigned k=0;k<4;k++)products[j][k]=mul(_mm_loadu_ps(source[indices[j]]+k*4),scale);
   }
   for(unsigned k=0;k<4;k++)rows[k]=add(add(products[0][k],products[1][k]),products[2][k]);
   if(non_temporal_variant) {
    float last[4];_mm_storeu_ps(last,rows[3]);last[3]=1.0f;rows[3]=_mm_loadu_ps(last);
   }
  }
  _MM_TRANSPOSE4_PS(rows[0],rows[1],rows[2],rows[3]);
  for(unsigned k=0;k<4;k++)_mm_storeu_ps(destination[i]+k*4,rows[k]);
 }
 r->mesh_palettes[(unsigned)page].count=count;
 return 1;
}
