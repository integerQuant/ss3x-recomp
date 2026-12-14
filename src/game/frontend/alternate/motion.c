#include "frontend/alternate/motion.h"
#include "services/numeric/renderer_numeric.h"
/* 6EB50 stages the source float stores, FRNDINT/FCOM floor and FSIN at the
 * actual update point. Reachable angles begin at zero and are reduced on
 * every iteration, so the floor-to-native-int conversion is exact. */
static float wrap(float angle)
{
 const float inverse=0x1.45f306p-3f, turn=0x1.921fb6p+2f;
 float turns=ssx3_native_original_mul_add_f32(angle,inverse,0.5f);
 int32_t integral=ssx3_native_original_floor_i32_f32(turns);
 float whole=ssx3_native_original_i32_f32(integral);
 double product=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(whole),turn);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(product,angle));
}
void ssx3_native_alt_frontend_motion_update(struct ssx3_native_alt_frontend_motion *o)
{
 if(!o)return;
 for(unsigned i=0;i<2;i++){
  float s1=ssx3_native_original_sin_f32(o->angle[3]);
  float s0=ssx3_native_original_sin_f32(o->angle[2]);
  float x=ssx3_native_original_mul_f32(ssx3_native_original_add_f32(s0,0x1.e66666p+0f),0x1.0624dep-5f);
  float y=ssx3_native_original_mul_f32(ssx3_native_original_add_f32(s1,0x1.e66666p+0f),0x1.0624dep-5f);
  o->angle[2]=ssx3_native_original_add_f32(o->angle[2],0x1.47ae14p-8f);
  o->angle[3]=ssx3_native_original_add_f32(o->angle[3],0x1.26e978p-7f);
  o->angle[0]=ssx3_native_original_add_f32(x,o->angle[0]);
  o->angle[1]=ssx3_native_original_add_f32(y,o->angle[1]);
  o->angle[2]=wrap(o->angle[2]);o->angle[3]=wrap(o->angle[3]);
  o->angle[0]=wrap(o->angle[0]);o->angle[1]=wrap(o->angle[1]);
  o->cursor=(o->cursor+1u)&63u;
  o->positions[o->cursor][0]=ssx3_native_original_mul_add_f32(ssx3_native_original_sin_f32(o->angle[0]),20.0f,550.0f);
  o->positions[o->cursor][1]=ssx3_native_original_mul_add_f32(ssx3_native_original_sin_f32(o->angle[1]),20.0f,420.0f);
 }
}
