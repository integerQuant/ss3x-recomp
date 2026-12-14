#include "frontend/scenes/lighting.h"
#include "services/numeric/renderer_numeric.h"
#include <stddef.h>
void ssx3_menu_lighting_accumulate(struct ssx3_quadratic_lighting *dst,
 const struct ssx3_quadratic_lighting *src,float scale,const float tint_argb[4])
{
 float tint[4];
 for(unsigned i=0;i<4;i++)tint[i]=ssx3_native_original_mul_f32(scale,tint_argb[i]);
 /* Source storage is ARGB, whereas coefficients are RGBA. */
 const unsigned channel[4]={1,2,3,0};
 for(size_t row=0;row<10;row++) {
  float *d=row==0?dst->constant:row<4?dst->squared[row-1]:
    row<7?dst->cross_xy_zx_yz[row-4]:dst->linear[row-7];
  const float *s=row==0?src->constant:row<4?src->squared[row-1]:
    row<7?src->cross_xy_zx_yz[row-4]:src->linear[row-7];
  for(unsigned c=0;c<4;c++)
   d[c]=ssx3_native_original_mul_add_f32(tint[channel[c]],s[c],d[c]);
 }
}

void ssx3_menu_lighting_add_alpha(struct ssx3_quadratic_lighting *dst,
 const struct ssx3_quadratic_lighting *src,float scale)
{
 for(size_t row=0;row<10;row++) {
  float *d=row==0?dst->constant:row<4?dst->squared[row-1]:
    row<7?dst->cross_xy_zx_yz[row-4]:dst->linear[row-7];
  const float *s=row==0?src->constant:row<4?src->squared[row-1]:
    row<7?src->cross_xy_zx_yz[row-4]:src->linear[row-7];
  d[3]=ssx3_native_original_mul_add_f32(scale,s[3],d[3]);
 }
}
