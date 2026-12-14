#include "scene/patches/lighting.h"
#include "scene/mesh/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
#include <xmmintrin.h>

/* 1360F0 after selecting the live scene entry. Byte conversion /128 is
 * exact for all 0..255, including the source's intermediate F32 stores. */
void ssx3_native_patch_tint(const struct ssx3_patch_tint_source *source,
 const float fallback_argb[4],float live_color_scale,float out[4])
{
 if(source->preferred_rgba) {
  memcpy(&out[0],&source->preferred_rgba[3],sizeof(float));
  for(unsigned i=0;i<3;i++)memcpy(&out[i+1],&source->preferred_rgba[i],sizeof(float));
 } else if(source->fallback_rgb) {
  float values[4]={1.0f,(float)source->fallback_rgb[0]*0.0078125f,
    (float)source->fallback_rgb[1]*0.0078125f,(float)source->fallback_rgb[2]*0.0078125f};
  float scalar=ssx3_native_original_load_store_f32(live_color_scale);
  __m128 v=_mm_loadu_ps(values),s=_mm_set1_ps(scalar);
  __asm__ volatile ("mulps %1, %0" : "+x"(v) : "x"(s));
  _mm_storeu_ps(out,v);
 } else memcpy(out,fallback_argb,4*sizeof(float));
}

/* 1B4650: each x87 product is stored to binary32 before the next one.
 * Operand order is preserved for NaNs and the observable exception flags. */
void ssx3_native_patch_lighting_tint(struct ssx3_quadratic_lighting *light,
 const float tint_argb[4])
{
 for(unsigned row=0;row<10;row++) {
  float *v=row==0?light->constant:row<=3?light->squared[row-1]:
           row<=6?light->cross_xy_zx_yz[row-4]:light->linear[row-7];
  unsigned factor_first=(row==0 || (row&1u))?13u:4u;
  for(unsigned lane=0;lane<4;lane++) {
   float tint=tint_argb[(lane+1u)&3u];
   v[lane]=(factor_first&(1u<<lane))?
      ssx3_native_original_mul_f32(tint,v[lane]):
      ssx3_native_original_mul_f32(v[lane],tint);
  }
 }
}
