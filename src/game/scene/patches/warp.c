#include "scene/patches/warp.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/internal.h"
#include <string.h>
static float degrees_factor(void)
{uint32_t b=0x3c8efa35u;float x;memcpy(&x,&b,4);return x;}
int ssx3_patch_warp_update(struct ssx3_patch_warp *warp,uint32_t sequence,
 const float identity[16],const float axis[3])
{
 int32_t signed_frame;memcpy(&signed_frame,&sequence,4);
 float frame=ssx3_native_original_i32_f32(signed_frame);
 for(int32_t i=0;i<8;i++) {
  float phase=ssx3_native_original_div_f32(ssx3_native_original_i32_f32(i),8.0f);
  float rate=ssx3_native_original_i32_f32(warp->time_frequency_integer);
  float primary_phase=ssx3_native_original_mul_div_add_f32(rate,frame,600.0f,phase);
  float primary_sine=ssx3_native_original_sin_f32(primary_phase);
  float amplitude=ssx3_native_original_mul_add_f32(warp->amplitude_primary,primary_sine,warp->base_primary);
  float secondary_phase=ssx3_native_original_mul_div_add_f32(warp->secondary_phase_frequency,frame,600.0f,phase);
  float secondary_sine=ssx3_native_original_sin_f32(secondary_phase);
  float spatial_phase=ssx3_native_original_mul_div_add_f32(warp->spatial_frequency,phase,600.0f,secondary_sine);
  float spatial_sine=ssx3_native_original_sin_f32(spatial_phase);
  float secondary=ssx3_native_original_mul_f32(warp->amplitude_secondary,spatial_sine);
  float rotation_phase=ssx3_native_original_mul_div_add_f32(warp->rotation_frequency,frame,600.0f,phase);
  float rotation_sine=ssx3_native_original_sin_f32(rotation_phase);
  float rotation_angle=ssx3_native_original_mul_f32(warp->amplitude_rotation,rotation_sine);
  float rotation[16],local[16];memcpy(local,identity,sizeof local);
  if(!ssx3_native_matrix_axis_angle(rotation,axis,rotation_angle))return 0;
  ssx3_native_matrix_multiply(local,rotation);
  float *out=warp->matrices[i];memcpy(out,identity,16*sizeof(float));
  float a=ssx3_native_original_mul_f32(warp->angle_primary,degrees_factor());
  float sine=ssx3_native_original_sin_f32(a);
  out[8]=ssx3_native_original_mul_add_f32(sine,amplitude,out[8]);
  a=ssx3_native_original_mul_f32(warp->angle_primary,degrees_factor());
  float cosine=ssx3_native_original_cos_f32(a);
  out[9]=ssx3_native_original_mul_add_f32(cosine,amplitude,out[9]);
  a=ssx3_native_original_mul_f32(warp->angle_secondary,degrees_factor());
  sine=ssx3_native_original_sin_f32(a);
  local[2]=ssx3_native_original_mul_add_f32(sine,secondary,local[2]);
  a=ssx3_native_original_mul_f32(warp->angle_secondary,degrees_factor());
  cosine=ssx3_native_original_cos_f32(a);
  local[6]=ssx3_native_original_mul_add_f32(cosine,secondary,local[6]);
  float result[16];ssx3_matrix_multiply(result,out,local);memcpy(out,result,sizeof result);
 }
 return 1;
}
