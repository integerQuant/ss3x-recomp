#include "audio/effects/lowpass.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
struct ssx3_audio_lowpass { float history,previous_weight,input_weight; };
void ssx3_audio_lowpass_close(struct ssx3_audio_lowpass **p)
{if(p){free(*p);*p=NULL;}}
int ssx3_audio_lowpass_set(struct ssx3_audio_lowpass **p,uint16_t rate,int32_t cutoff)
{
 if(!p||!rate)return EINVAL;
 /* Original retains the quotient and integer product until the one F32
  * store, then 19A0D0 compares that stored ratio with one. */
 double denominator=ssx3_native_pc24_mul_extended((double)rate,0.5f);
 double reciprocal=ssx3_native_pc24_divide_reverse_memory(denominator,1.0f);
 double scaled=ssx3_native_pc24_mul_registers(reciprocal,(double)cutoff);
 float normalized=ssx3_native_pc24_store_extended(scaled);
 if(ssx3_native_original_compare_f32(normalized,1.0f)!=SSX3_NUM_LESS){ssx3_audio_lowpass_close(p);return 0;}
 if(!*p){*p=calloc(1,sizeof **p);if(!*p)return ENOMEM;}
 float frequency=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended((double)rate,normalized));
 int32_t rounded=_mm_cvtss_si32(_mm_set_ss(frequency));
 uint32_t bits=(uint32_t)rounded<<7;int32_t numerator;memcpy(&numerator,&bits,sizeof numerator);
 double twice=ssx3_native_pc24_add_registers((double)numerator,(double)numerator);
 double ratio=ssx3_native_pc24_divide_memory(twice,(float)((uint32_t)rate<<8));
 float input=ssx3_native_pc24_store_extended(ratio);
 float previous=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(1.0,ratio));
 (*p)->input_weight=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_mul_extended(256.0,input),0x1p-8f));
 (*p)->previous_weight=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_mul_extended(256.0,previous),0x1p-8f));
 return 0;
}
void ssx3_audio_lowpass_process(struct ssx3_audio_lowpass *p,float *samples,size_t count)
{
 if(!p||!samples||!count)return;
 double history=p->history;
 for(size_t i=0;i<count;i++){
  double previous=ssx3_native_pc24_mul_extended(history,p->previous_weight);
  double incoming=ssx3_native_pc24_mul_pair_extended(samples[i],p->input_weight);
  history=ssx3_native_pc24_add_registers(previous,incoming);
  samples[i]=ssx3_native_pc24_store_extended(history);
 }
 p->history=ssx3_native_pc24_store_extended(history);
}
