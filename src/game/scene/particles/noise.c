#include "scene/particles/noise.h"
#include "services/numeric/renderer_numeric.h"
#include <stdint.h>

void ssx3_particle_noise_initialize(struct ssx3_particle_noise *noise)
{
#include "scene/particles/noise_defaults.inc"
 noise->frequency=160.0f;
}
/* 11EC10 returns the interpolant on the FP stack; do not narrow the sum
 * before 11EC70's following multiplication by the live octave amplitude. */
static int sample(const struct ssx3_particle_noise *noise,float input,double *out)
{
 float scaled=ssx3_native_original_mul_f32(noise->frequency,input);
 int32_t integer=ssx3_float_to_game_int(scaled);
 int32_t index=integer%160;
 if(index<0)return 0;
 float whole=ssx3_native_original_i32_f32(integer);
 float fraction=ssx3_native_original_sub_f32(scaled,whole);
 double inverse=ssx3_native_pc24_sub_extended(1.0f,fraction);
 double left=ssx3_native_pc24_mul_extended(inverse,noise->samples[index]);
 double right=ssx3_native_pc24_mul_pair_extended(fraction,noise->samples[index+1]);
 *out=ssx3_native_pc24_add_registers(left,right);
 return 1;
}
void ssx3_particle_process_inputs_initialize(struct ssx3_particle_process_inputs *process)
{
 ssx3_particle_noise_initialize(&process->noise);
 process->lcg_state=UINT32_C(0x047ccb19);
}
int ssx3_particle_noise_three(const struct ssx3_particle_noise *noise,float input,float *out)
{
 if(!noise||!out)return 0;
 float sum=0.0f,frequency=1.0f,amplitude=1.0f,weighted=0.0f;
 for(unsigned i=0;i<3;i++) {
  float position=ssx3_native_original_mul_f32(frequency,input);
  double value;
  if(!sample(noise,position,&value))return 0;
  weighted=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(value,amplitude));
  sum=ssx3_native_original_add_f32(weighted,sum);
  frequency=ssx3_native_original_add_f32(frequency,frequency);
  amplitude=ssx3_native_original_mul_f32(amplitude,0.5f);
 }
 *out=ssx3_native_original_add_f32(weighted,sum);
 return 1;
}
