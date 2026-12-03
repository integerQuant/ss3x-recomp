#include "native_audio_frontend_rate.h"
#include <stdint.h>
#include <limits.h>
#include <string.h>
#include <xmmintrin.h>
/* Same integer ratio and saturated source step as native_music_rate/19A030. */
int ssx3_audio_frontend_rate_open(struct ssx3_audio_frontend_rate *s,
 struct ssx3_audio_frontend_voice *voice,unsigned channel,uint16_t output_rate,uint16_t pitch)
{
 if(!s||s->voice||!voice||!voice->bank||channel>=voice->channels||(voice->active_rate_mask&(1u<<channel))||!output_rate)return 0;
 uint32_t ratio=((uint32_t)voice->sample_rate<<16)/output_rate;
 uint32_t step=(ratio*(uint32_t)pitch)>>12;if(step>0x40000u)step=0x40000u;
 *s=(struct ssx3_audio_frontend_rate){.voice=voice,.channel=channel,.step=step};voice->active_rate_mask|=(uint8_t)(1u<<channel);return 1;
}
static int overlaps(const void *a,size_t an,const void *b,size_t bn)
{uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;if(!an||!bn)return 0;if(x>UINTPTR_MAX-an||y>UINTPTR_MAX-bn)return 1;return x<y+bn&&y<x+an;}
int ssx3_audio_frontend_rate_pull(struct ssx3_audio_frontend_rate *s,size_t count,
 float *output,float *scratch,size_t capacity,size_t *produced)
{
 if(!s||!s->voice||!s->voice->bank||!output||!scratch||!produced||count>INT32_MAX)return 0;
 *produced=0;if((uint64_t)s->step*count+s->phase>UINT32_MAX)return 0;
 uint32_t span=(s->phase+s->step*(uint32_t)count)>>16;
 size_t needed=s->step==0x10000u?count+4:(size_t)span+4;
 if(capacity<needed||needed>SIZE_MAX/sizeof(float)||count>SIZE_MAX/sizeof(float))return 0;
 size_t input_bytes=needed*sizeof(float),output_bytes=count*sizeof(float);
 if(overlaps(output,output_bytes,scratch,input_bytes)||overlaps(output,output_bytes,s,sizeof *s)||
    overlaps(scratch,input_bytes,s,sizeof *s)||
    overlaps(output,output_bytes,s->voice->bank->source.bytes,s->voice->bank->source.size)||
    overlaps(scratch,input_bytes,s->voice->bank->source.bytes,s->voice->bank->source.size))return 0;
 size_t offset=s->initialized?4:0,got=0;
 if(s->initialized)memcpy(scratch,s->history,sizeof s->history);
 if(needed>offset){
  if(ssx3_native_eaxa_channel_pull(&s->voice->channel[s->channel],scratch+offset,
       needed-offset,capacity-offset,&got)!=SSX3_NATIVE_EAXA_OK)return 0;
  /* Source 19A030 pads the tail of a nonempty short source block. */
  if(got&&got<needed-offset)memset(scratch+offset+got,0,(needed-offset-got)*sizeof(float));
 }
 if(s->step==0x10000u){
  if(!got){memset(s->history,0,sizeof s->history);s->initialized=1;return 1;}
  memcpy(output,scratch,count*sizeof(float));memcpy(s->history,scratch+count,sizeof s->history);
  s->initialized=1;*produced=count;return 1;
 }
 if(needed>offset&&!got){memset(s->history,0,sizeof s->history);s->initialized=1;return 1;}
 uint32_t position=s->phase<<16,whole=0,fractional_step=s->step<<16,integer_step=s->step>>16;
 const __m128 scale=_mm_set_ss(0x1p-31f);
 for(size_t i=0;i<count;i++){
  __m128 a=_mm_load_ss(scratch+whole),b=_mm_load_ss(scratch+whole+1);
  __m128 f=_mm_cvtsi32_ss(_mm_setzero_ps(),(int)(position>>1));
  f=_mm_mul_ss(f,scale);b=_mm_sub_ss(b,a);b=_mm_mul_ss(b,f);a=_mm_add_ss(a,b);_mm_store_ss(output+i,a);
  uint32_t old=position;position+=fractional_step;whole+=integer_step+(position<old);
 }
 s->phase=(whole<<16)|(position>>16);memcpy(s->history,scratch+whole,sizeof s->history);s->phase&=0xffffu;
 s->initialized=1;*produced=count;return 1;
}

void ssx3_audio_frontend_rate_close(struct ssx3_audio_frontend_rate *s)
{if(s&&s->voice){s->voice->active_rate_mask&=(uint8_t)~(1u<<s->channel);memset(s,0,sizeof *s);}}
