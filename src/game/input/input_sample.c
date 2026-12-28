#include "input/input_sample.h"
#include "input/poll.h"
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
void ssx3_native_pad_publish(struct ssx3_native_pad_history *h,const struct ssx3_native_controller_state *state,uint64_t at)
{
 h->samples[h->next]=(struct ssx3_native_pad_report){*state,at};
 h->next=(h->next+1)%SSX3_INPUT_POLL_CAPACITY;
 if(h->count<SSX3_INPUT_POLL_CAPACITY)++h->count;
}
int ssx3_native_pad_read(const struct ssx3_native_pad_history *h,uint64_t after,uint64_t cutoff,
 struct ssx3_native_pad_window *out)
{
 *out=(struct ssx3_native_pad_window){0};
 if(!cutoff||cutoff<after)return 0;
 const struct ssx3_native_pad_report *newer=NULL;
 for(unsigned n=0;n<h->count;n++){
  unsigned index=(h->next+SSX3_INPUT_POLL_CAPACITY-1-n)%SSX3_INPUT_POLL_CAPACITY;
  const struct ssx3_native_pad_report *s=&h->samples[index];
  if(s->end_ns>cutoff)continue;
  if(!newer)out->last=*s;
  else if(after){
   for(unsigned i=0;i<8;i++)if(!out->last.state.digital[i]&&newer->state.digital[i]&&!s->state.digital[i]){
    out->last.state.digital[i]=1;out->taps|=1u<<i;
   }
   for(unsigned i=0;i<6;i++)if(!out->last.state.pressure[i]&&newer->state.pressure[i]&&!s->state.pressure[i]){
    out->last.state.pressure[i]=newer->state.pressure[i];out->taps|=1u<<(i+8);
   }
  }
  if(!after||s->end_ns<=after)break;
  ++out->polls;newer=s;
 }
 return out->last.end_ns!=0;
}
