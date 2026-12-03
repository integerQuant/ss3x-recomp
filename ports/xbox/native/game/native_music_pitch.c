#include "native_music_pitch.h"
#include <errno.h>
#include <string.h>
static const uint8_t pitch_table[256]={
#include "native_pitch_table.inc"
};
int ssx3_native_music_pitch_init(struct ssx3_native_music_pitch *p,const struct ssx3_native_music_pitch *descriptor)
{if(!p||!descriptor)return EINVAL;*p=*descriptor;return 0;}
/* x86 integer operations below wrap at 32 bits and SAR rounds toward minus
 * infinity; memcpy preserves the same bit pattern without signed overflow. */
static int32_t signed_bits(uint32_t value){int32_t result;memcpy(&result,&value,4);return result;}
static uint32_t sar(uint32_t value,unsigned count)
{return (value>>count)|((value&0x80000000u)?(~UINT32_C(0)<<(32-count)):0);}
static uint16_t multiplier(int32_t cents)
{
 uint32_t c;memcpy(&c,&cents,4);uint32_t scale=0x1000;
 if(cents>=1200){uint32_t n=(uint32_t)cents/1200u;c-=n*1200u;while(n--)scale<<=1;}
 if(signed_bits(c)<=-1200){uint32_t n=(UINT32_C(0)-1200u-c)/1200u+1u;c+=n*1200u;while(n--)scale=sar(scale,1);}
 int32_t index=signed_bits(sar(c*13981u,16));if(index < -255)index=-255;
 uint32_t value;
 if(index<0)value=sar((uint32_t)(pitch_table[256+index]+256u)*scale,9);
 else value=sar((uint32_t)(pitch_table[index]+256u)*scale,8);
 return (uint16_t)value;
}
static int admit(struct ssx3_native_music_pitch *p,struct ssx3_native_music_rate *const *stages,unsigned count,uint16_t output_rate)
{
 if(!p||(!stages&&count)||!output_rate)return EINVAL;
 for(unsigned i=0;i<count;i++)if(!stages[i]||!stages[i]->stream||stages[i]->pending_scratch)return EBUSY;
 return 0;
}
int ssx3_native_music_pitch_apply(struct ssx3_native_music_pitch *p,
 struct ssx3_native_music_rate *const *stages,unsigned count,uint16_t source_rate,uint16_t output_rate)
{
 int admission=admit(p,stages,count,output_rate);if(admission)return admission;
 uint16_t cached=p->cached_multiplier;
 if(!cached){
  uint32_t cents=(uint32_t)(int32_t)p->base_cents;
  if(p->control_depth){int32_t v=p->centered_control?p->centered_control[(int)p->control+128]:p->control;
   cents+=sar((uint32_t)((v-64)*(int32_t)p->control_depth),6);}
  if(p->modulation){int32_t v=p->modulation[p->modulation_index];
   cents+=sar((uint32_t)((v-64)*(int32_t)p->modulation_depth),6);}
  cached=multiplier(signed_bits(cents));
 }
 uint16_t effective=(uint16_t)sar((uint32_t)p->rate_scale*(uint32_t)cached,12);
 p->cached_multiplier=cached;p->effective_pitch=effective;
 for(unsigned i=0;i<count;i++){int error=ssx3_native_music_rate_set(stages[i],source_rate,output_rate,effective);if(error)return error;}
 return 0;
}
/* 18F3D0: no control write occurs when its value is unchanged or depth is 0. */
int ssx3_native_music_pitch_control(struct ssx3_native_music_pitch *p,int8_t value,
 struct ssx3_native_music_rate *const *s,unsigned n,uint16_t source,uint16_t output,int *changed)
{
 if(!p||!changed)return EINVAL;*changed=0;
 if(p->control==value||!p->control_depth)return 0;
 int error=admit(p,s,n,output);if(error)return error;
 p->control=value;p->cached_multiplier=0;*changed=1;
 return ssx3_native_music_pitch_apply(p,s,n,source,output);
}
/* 18E131: an installed modulation advances with an 8-bit wrap and then
 * invalidates the cached multiplier before recalculating the live rates. */
int ssx3_native_music_pitch_tick(struct ssx3_native_music_pitch *p,
 struct ssx3_native_music_rate *const *s,unsigned n,uint16_t source,uint16_t output)
{
 if(!p)return EINVAL;if(!p->modulation)return 0;
 int error=admit(p,s,n,output);if(error)return error;
 uint8_t next=(uint8_t)(p->modulation_index+1u);
 p->modulation_index=next<p->modulation_length?next:0;p->cached_multiplier=0;
 return ssx3_native_music_pitch_apply(p,s,n,source,output);
}
/* 18E520: changing the scale keeps the previously computed multiplier. */
int ssx3_native_music_pitch_scale(struct ssx3_native_music_pitch *p,uint16_t scale,
 struct ssx3_native_music_rate *const *s,unsigned n,uint16_t source,uint16_t output,int *changed)
{
 if(!p||!changed)return EINVAL;*changed=0;if(p->rate_scale==scale)return 0;
 int error=admit(p,s,n,output);if(error)return error;
 p->rate_scale=scale;*changed=1;
 return ssx3_native_music_pitch_apply(p,s,n,source,output);
}
