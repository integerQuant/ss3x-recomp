#include "scene/particles/selection.h"
#include "frontend/scenes/particles.h"
#include "scene/particles/noise.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>

int ssx3_menu_particle_select(struct ssx3_menu_particle_effect *effect,float distance,
 struct ssx3_particle_noise *noise,uint32_t *rng,uint8_t *selected)
{
 if(!effect||!effect->preset||!noise||!rng||!selected)return 0;
 const struct ssx3_menu_particle_preset *p=effect->preset;
 uint8_t enabled=0;
 if(!effect->manually_suppressed) {
  double near_limit=ssx3_native_pc24_mul_pair_extended(p->distance_limits[0],0x1.bc71c8p+4f);
  enum ssx3_numeric_order near=ssx3_native_pc24_compare_registers(near_limit,ssx3_native_pc24_load_extended(distance));
  if(near==SSX3_NUM_LESS||near==SSX3_NUM_EQUAL) {
   double far_limit=ssx3_native_pc24_mul_pair_extended(p->distance_limits[1],0x1.bc71c8p+4f);
   enum ssx3_numeric_order far=ssx3_native_pc24_compare_registers(far_limit,ssx3_native_pc24_load_extended(distance));
   enabled=(far==SSX3_NUM_EQUAL||far==SSX3_NUM_GREATER);
  }
 }
 enum ssx3_numeric_order threshold=ssx3_native_original_compare_f32(p->visibility_threshold,0x1.fae148p-1f);
 if(threshold==SSX3_NUM_LESS) {
  uint32_t bits=(*rng*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff);
  bits|=UINT32_C(0x3f800000);*rng=bits;
  float random_float;memcpy(&random_float,&bits,sizeof random_float);
  double fraction=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(random_float),1.0f);
  enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(fraction,ssx3_native_pc24_load_extended(p->visibility_threshold));
  if(order==SSX3_NUM_GREATER)enabled=0;
 }
 threshold=ssx3_native_original_compare_f32(p->orientation_threshold,0x1.fae148p-1f);
 if(threshold==SSX3_NUM_LESS) {
  effect->selection_phase=ssx3_native_original_mul_add_f32(p->orientation_scale,0x1.111112p-6f,effect->selection_phase);
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(effect->selection_phase,4.0f);
  if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER)
   effect->selection_phase=ssx3_native_original_sub_f32(effect->selection_phase,4.0f);
  float sampled;
  if(!ssx3_particle_noise_three(noise,effect->selection_phase,&sampled))return 0;
  double shifted=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(sampled),1.0f);
  float normalized=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(shifted,2.0f));
  order=ssx3_native_original_compare_f32(normalized,p->orientation_threshold);
  if(order==SSX3_NUM_GREATER)enabled=0;
 }
 *selected=enabled;return 1;
}
