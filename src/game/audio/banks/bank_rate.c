#include "audio/banks/bank_rate.h"
#include "audio/music/voice.h"
#include "services/numeric/renderer_numeric.h"
#include <stdint.h>
#include <limits.h>
#include <string.h>
#include <xmmintrin.h>
/* Same integer ratio and saturated source step as native_music_rate/19A030. */
int ssx3_audio_bank_rate_open(struct ssx3_audio_bank_rate *s,
 struct ssx3_audio_bank_voice *voice,unsigned channel,uint16_t output_rate,uint16_t pitch)
{
 if(!s||s->voice||!voice||!voice->bank||channel>=voice->channels||(voice->active_rate_mask&(1u<<channel))||!output_rate)return 0;
 uint32_t ratio=((uint32_t)voice->sample_rate<<16)/output_rate;
 uint32_t step=(ratio*(uint32_t)pitch)>>12;if(step>0x40000u)step=0x40000u;
 *s=(struct ssx3_audio_bank_rate){.voice=voice,.channel=channel,.step=step};voice->active_rate_mask|=(uint8_t)(1u<<channel);return 1;
}
static int overlaps(const void *a,size_t an,const void *b,size_t bn)
{uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;if(!an||!bn)return 0;if(x>UINTPTR_MAX-an||y>UINTPTR_MAX-bn)return 1;return x<y+bn&&y<x+an;}
int ssx3_audio_bank_rate_set(struct ssx3_audio_bank_rate *s,uint16_t output_rate,uint16_t pitch)
{
 if(!s||!s->voice||!s->voice->bank||!output_rate)return 0;
 uint32_t ratio=((uint32_t)s->voice->sample_rate<<16)/output_rate;
 uint32_t step=(ratio*(uint32_t)pitch)>>12;
 s->step=step>UINT32_C(0x40000)?UINT32_C(0x40000):step;return 1;
}
static uint32_t hardware_frequency(uint16_t source,uint16_t pitch)
{
 /* 192DE9: PC24 FILD/FIMUL/FMUL, truncation, then actual DS bounds. */
 double product=ssx3_native_pc24_mul_registers((double)source,(double)pitch);
 double scaled=ssx3_native_pc24_mul_extended(product,0x1p-12f);
 uint32_t frequency=ssx3_native_pc24_integer_low_word(scaled);
 if(frequency<188)frequency=188;else if(frequency>191983)frequency=191983;
 return frequency;
}
int ssx3_audio_bank_rate_open_hardware(struct ssx3_audio_bank_rate *s,
 struct ssx3_audio_bank_voice *voice,unsigned channel,uint16_t output_rate,uint16_t pitch)
{
 if(!s||s->voice||!voice||!voice->bank||channel>=voice->channels||(voice->active_rate_mask&(1u<<channel))||!output_rate)return 0;
 *s=(struct ssx3_audio_bank_rate){.voice=voice,.channel=channel,.frequency=hardware_frequency(voice->sample_rate,pitch),.output_rate=output_rate,.hardware=1,.paused=!pitch};
 voice->active_rate_mask|=(uint8_t)(1u<<channel);return 1;
}
int ssx3_audio_bank_rate_set_hardware(struct ssx3_audio_bank_rate *s,uint16_t output_rate,uint16_t pitch)
{
 if(!s||!s->hardware||!s->voice||!s->voice->bank||!output_rate)return 0;
 if(output_rate!=s->output_rate)s->phase=(uint32_t)((uint64_t)s->phase*output_rate/s->output_rate);
 s->output_rate=output_rate;s->frequency=hardware_frequency(s->voice->sample_rate,pitch);s->paused=!pitch;return 1;
}
static int hardware_pull(struct ssx3_audio_bank_rate *s,size_t count,float *output,float *scratch,size_t capacity,size_t *produced)
{
 *produced=0;if(s->paused||!count)return 1;
 uint64_t total=(uint64_t)s->phase+(uint64_t)s->frequency*count;
 size_t span=(size_t)(total/s->output_rate),needed=span+4;
 if(needed>capacity){
  if(capacity<=4)return 0;uint64_t room=(uint64_t)(capacity-4)*s->output_rate;
  if(room<=s->phase)return 0;size_t chunk=(size_t)((room-s->phase)/s->frequency);if(!chunk)return 0;
  size_t done=0;while(done<count){size_t n=count-done;if(n>chunk)n=chunk;size_t got=0;
   if(!hardware_pull(s,n,output+done,scratch,capacity,&got))return 0;done+=got;if(got<n)break;
   room=(uint64_t)(capacity-4)*s->output_rate;if(room<=s->phase)return 0;chunk=(size_t)((room-s->phase)/s->frequency);if(!chunk&&done<count)return 0;
  }
  *produced=done;return 1;
 }
 if(needed>SIZE_MAX/sizeof(float)||count>SIZE_MAX/sizeof(float))return 0;
 size_t input_bytes=needed*sizeof(float),output_bytes=count*sizeof(float);
 if(overlaps(output,output_bytes,scratch,input_bytes)||overlaps(output,output_bytes,s,sizeof *s)||
    overlaps(scratch,input_bytes,s,sizeof *s)||overlaps(output,output_bytes,s->voice->bank->bytes,ssx3_script_sound_bank_sample_backing(s->voice->bank))||
    overlaps(scratch,input_bytes,s->voice->bank->bytes,ssx3_script_sound_bank_sample_backing(s->voice->bank)))return 0;
 size_t old=s->initialized?4:0,valid=s->initialized?s->valid_history:0,got=0;
 if(old)memcpy(scratch,s->history,sizeof s->history);
 if(needed>old){if(!ssx3_audio_bank_voice_pull_channel(s->voice,s->channel,scratch+old,needed-old,capacity-old,&got))return 0;
  if(s->voice->looping)s->source_position=s->voice->position[s->channel];else s->source_position+=(uint32_t)got;if(got<needed-old)memset(scratch+old+got,0,(needed-old-got)*sizeof(float));
  /* Once history contains padding, the decoder is exhausted; valid samples
   * are contiguous and no later block can follow that padding. */
  if(valid==old)valid+=got;
 }
 size_t whole=0,n=0;uint32_t phase=s->phase;
 for(;n<count&&whole<valid;n++){
  float a=scratch[whole],b=whole+1<valid?scratch[whole+1]:0.0f;
  float fraction=(float)phase/(float)s->output_rate;
  output[n]=ssx3_native_original_add_f32(a,ssx3_native_original_mul_f32(ssx3_native_original_sub_f32(b,a),fraction));
  uint64_t next=(uint64_t)phase+s->frequency;whole+=(size_t)(next/s->output_rate);phase=(uint32_t)(next%s->output_rate);
 }
 size_t left=valid>whole?valid-whole:0;if(left>4)left=4;
 memset(s->history,0,sizeof s->history);if(left)memcpy(s->history,scratch+whole,left*sizeof(float));
 s->valid_history=(unsigned)left;s->initialized=1;s->phase=phase;*produced=n;return 1;
}
int ssx3_audio_bank_rate_pull(struct ssx3_audio_bank_rate *s,size_t count,
 float *output,float *scratch,size_t capacity,size_t *produced)
{
 if(!s||!s->voice||!s->voice->bank||!output||!scratch||!produced||count>INT32_MAX)return 0;
 if(s->hardware)return hardware_pull(s,count,output,scratch,capacity,produced);
 *produced=0;if((uint64_t)s->step*count+s->phase>UINT32_MAX)return 0;
 uint32_t span=(s->phase+s->step*(uint32_t)count)>>16;
 size_t needed=s->step==0x10000u?count+4:(size_t)span+4;
 if(capacity<needed||needed>SIZE_MAX/sizeof(float)||count>SIZE_MAX/sizeof(float))return 0;
 size_t input_bytes=needed*sizeof(float),output_bytes=count*sizeof(float);
 if((output!=scratch||s->step!=0x10000u)&&overlaps(output,output_bytes,scratch,input_bytes))return 0;
 if(overlaps(output,output_bytes,s,sizeof *s)||
    overlaps(scratch,input_bytes,s,sizeof *s)||
    overlaps(output,output_bytes,s->voice->bank->bytes,ssx3_script_sound_bank_sample_backing(s->voice->bank))||
    overlaps(scratch,input_bytes,s->voice->bank->bytes,ssx3_script_sound_bank_sample_backing(s->voice->bank)))return 0;
 size_t offset=s->initialized?4:0,got=0;
 if(s->initialized){memcpy(scratch,s->history,sizeof s->history);
  struct ssx3_audio_channel_actor *actor=s->voice->software_actor;
  if(actor&&scratch==actor->software_scratch&&actor->software_scratch_written<4)actor->software_scratch_written=4;
  if(actor&&scratch==actor->software_output&&actor->software_output_written<4)actor->software_output_written=4;}
 if(needed>offset){
  if(!ssx3_audio_bank_voice_pull_channel(s->voice,s->channel,scratch+offset,
       needed-offset,capacity-offset,&got))return 0;
  /* 19BF30 advances 19BFA0's position by decoded samples, before padding.
   * This includes real decoder lookahead, independent of output phase. */
  if(s->voice->looping)s->source_position=s->voice->position[s->channel];else s->source_position+=(uint32_t)got;
  /* Source 19A030 pads the tail of a nonempty short source block. */
  if(got&&got<needed-offset)memset(scratch+offset+got,0,(needed-offset-got)*sizeof(float));
 }
 if(s->step==0x10000u){
  if(!got){memset(s->history,0,sizeof s->history);s->initialized=1;return 1;}
  if(output!=scratch)memcpy(output,scratch,count*sizeof(float));memcpy(s->history,scratch+count,sizeof s->history);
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

void ssx3_audio_bank_rate_close(struct ssx3_audio_bank_rate *s)
{if(s&&s->voice){s->voice->active_rate_mask&=(uint8_t)~(1u<<s->channel);memset(s,0,sizeof *s);}}
