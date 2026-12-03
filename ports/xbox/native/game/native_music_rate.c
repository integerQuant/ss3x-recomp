#include "native_music_rate.h"
#include "native_music_stream.h"
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <xmmintrin.h>

int ssx3_native_music_rate_init(struct ssx3_native_music_rate *s,struct ssx3_native_music_stream *stream,unsigned channel,uint16_t source_rate,uint16_t output_rate,uint16_t pitch)
{
 if(!s||!stream||!output_rate)return EINVAL;
 uint32_t ratio=((uint32_t)source_rate<<16)/output_rate;
 uint32_t step=(ratio*(uint32_t)pitch)>>12;
 if(step>0x40000u)step=0x40000u;
 *s=(struct ssx3_native_music_rate){.stream=stream,.channel=channel,.step=step};return 0;
}
int ssx3_native_music_rate_set(struct ssx3_native_music_rate *s,uint16_t source_rate,uint16_t output_rate,uint16_t pitch)
{
 if(!s||!s->stream||!output_rate)return EINVAL;
 if(s->pending_scratch)return EBUSY;
 uint32_t ratio=((uint32_t)source_rate<<16)/output_rate;
 uint32_t step=(ratio*(uint32_t)pitch)>>12;
 if(step>0x40000u)step=0x40000u;
 s->step=step;return 0;
}

int ssx3_native_music_rate_pull(struct ssx3_native_music_rate *s,size_t count,float *output,float *scratch,size_t capacity,size_t *produced)
{
 if(!s||!s->stream||!output||!scratch||!produced||count>INT32_MAX)return EINVAL;
 *produced=0;
 /* Source workspace has to cover every indexed sample, not just the
  * wrapped 32-bit request total; the real mixer admits bounded frames. */
 if((uint64_t)s->step*count+s->phase>UINT32_MAX)return EOVERFLOW;
 uint32_t span=(s->phase+s->step*(uint32_t)count)>>16;
 size_t needed=s->step==0x10000u?count+4:(size_t)span+4;
 if(capacity<needed)return ENOSPC;
 size_t offset=s->initialized?4:0;
 if(s->pending_scratch){
  if(s->pending_scratch!=scratch||s->pending_count!=count||s->pending_needed!=needed)return EBUSY;
 }else{
  if(s->initialized)memcpy(scratch,s->history,sizeof(s->history));
  s->pending_scratch=scratch;s->pending_count=count;s->pending_needed=needed;
  s->pending_filled=offset;s->pending_decoded=0;
 }
 size_t got=0;int error=0;
 if(needed>s->pending_filled){
  size_t start=s->pending_filled;
  error=ssx3_native_music_stream_pull(s->stream,s->channel,scratch+start,needed-start,&got);
  s->pending_filled+=got;s->pending_decoded+=got;
  if(error)return error;
  /* The source pull pads a short nonzero result; a zero result after an
   * earlier failed partial pull needs the same padding on retry. */
  if(s->pending_decoded&&s->pending_filled<needed)memset(scratch+s->pending_filled,0,(needed-s->pending_filled)*sizeof(float));
 }
 got=s->pending_decoded;s->pending_scratch=NULL;
 if(s->step==0x10000u){
  if(!got){memset(s->history,0,sizeof(s->history));s->initialized=true;*produced=0;return 0;}
  if(output!=scratch)memcpy(output,scratch,count*sizeof(float));
  memcpy(s->history,scratch+count,sizeof(s->history));s->initialized=true;*produced=count;return 0;
 }
 if(needed>offset&&!got){memset(s->history,0,sizeof(s->history));s->initialized=true;*produced=0;return 0;}
 uint32_t position=s->phase<<16, whole=0, fractional_step=s->step<<16, integer_step=s->step>>16;
 const __m128 scale=_mm_set_ss(0x1p-31f);
 for(size_t i=0;i<count;i++){
  __m128 a=_mm_load_ss(scratch+whole),b=_mm_load_ss(scratch+whole+1);
  __m128 f=_mm_cvtsi32_ss(_mm_setzero_ps(),(int)(position>>1));
  f=_mm_mul_ss(f,scale);b=_mm_sub_ss(b,a);b=_mm_mul_ss(b,f);a=_mm_add_ss(a,b);_mm_store_ss(output+i,a);
  uint32_t old=position;position+=fractional_step;whole+=integer_step+(position<old);
 }
 s->phase=(whole<<16)|(position>>16);
 memcpy(s->history,scratch+whole,sizeof(s->history));s->phase&=0xffffu;
 s->initialized=true;*produced=count;return 0;
}
void ssx3_native_music_rate_abandon_stopped(struct ssx3_native_music_rate *s)
{if(s)s->pending_scratch=NULL;}
