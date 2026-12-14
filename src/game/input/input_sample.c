#include "input/input_sample.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
_Static_assert(sizeof(_Atomic(uint32_t))==sizeof(uint32_t),"lock-free control representation");
_Static_assert(ATOMIC_INT_LOCK_FREE==2,"x64 32-bit atomics must be lock free");
static void put(struct ssx3_native_input_controls *out,unsigned i,float value)
{uint32_t bits;memcpy(&bits,&value,sizeof bits);atomic_store_explicit(&out->bits[i],bits,memory_order_relaxed);}
float ssx3_native_input_control_get(const struct ssx3_native_input_controls *in,unsigned i)
{uint32_t bits=atomic_load_explicit(&in->bits[i],memory_order_relaxed);float value;memcpy(&value,&bits,sizeof value);return value;}
void ssx3_native_input_calibration_default(struct ssx3_native_input_calibration c[24])
{
 for(unsigned i=0;i<24;i++){c[i].threshold=0.0f;c[i].minimum=0.0f;}
 for(unsigned i=8;i<14;i++){c[i].threshold=0.3f;c[i].minimum=0.001f;}
 for(unsigned i=16;i<24;i++)c[i].threshold=0.4f;
}
void ssx3_native_input_convert(const struct ssx3_native_controller_state *state,
 const struct ssx3_native_input_calibration calibration[24],struct ssx3_native_input_controls *out)
{
 for(unsigned i=0;i<8;i++)put(out,i,state->digital[i]?1.0f:0.0f);
 for(unsigned i=0;i<8;i++)put(out,8+i,ssx3_native_original_mul_f32((float)state->pressure[i],0.003921568859368563f));
 for(unsigned i=0;i<4;i++){
  int v=state->axis[i];put(out,16+2*i,v>0?ssx3_native_original_mul_f32((float)v,0x1p-15f):0.0f);
  put(out,17+2*i,v<0?ssx3_native_original_mul_f32((float)v,-0x1p-15f):0.0f);
 }
 for(unsigned i=0;i<24;i++){
  float value=ssx3_native_input_control_get(out,i),threshold=calibration[i].threshold;
  if(!ssx3_native_float_equal(value,0.0f)&&!ssx3_native_float_equal(threshold,0.0f)){
   float ratio=ssx3_native_original_input_calibrate(value,threshold);
   put(out,i,ssx3_native_original_compare_f32(ratio,calibration[i].minimum)==SSX3_NUM_GREATER?ratio:calibration[i].minimum);
  }
 }
}
