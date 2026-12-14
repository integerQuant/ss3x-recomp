#ifndef SSX3_NATIVE_HUD_READY_PHASE_H
#define SSX3_NATIVE_HUD_READY_PHASE_H
#include "services/numeric/renderer_numeric.h"
static inline void ssx3_hud_ready_phase_advance(float *phase,float period)
{
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(*phase,0.0f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){*phase=0.0f;return;}
 float step=ssx3_native_original_div_f32(0x1.111112p-6f,period);
 *phase=ssx3_native_original_add_f32(step,*phase);
 if(ssx3_native_original_compare_f32(*phase,1.0f)==SSX3_NUM_GREATER){
  double value=ssx3_native_pc24_load_extended(*phase);
  do{value=ssx3_native_pc24_sub_memory_extended(value,1.0f);}
  while(ssx3_native_pc24_compare_registers(value,1.0)==SSX3_NUM_GREATER);
  *phase=ssx3_native_pc24_store_extended(value);
 }
}
#endif
