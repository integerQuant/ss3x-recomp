#include "audio/effects/highpass.h"
#include "audio/music/pan.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_audio_highpass {float history[8],weights[5];};

void ssx3_audio_highpass_close(struct ssx3_audio_highpass **p)
{if(p){free(*p);*p=NULL;}}

int ssx3_audio_highpass_set(struct ssx3_audio_highpass **p,uint16_t rate,uint16_t cutoff)
{
 if(!p||!rate)return EINVAL;
 if(!cutoff){ssx3_audio_highpass_close(p);return 0;}
 if(!*p){*p=calloc(1,sizeof **p);if(!*p)return ENOMEM;}
 float *w=(*p)->weights;
 float normalized=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory((double)(2u*cutoff),(float)rate));
 if(ssx3_native_original_compare_f32(normalized,0.8f)==SSX3_NUM_GREATER)normalized=0.8f;
 w[4]=normalized;
 for(unsigned i=1;i<=4;i++){
  double span=ssx3_native_pc24_mul_extended((double)i,0x1.921fb6p+1f);
  float angle=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(span,normalized));
  if(ssx3_native_original_compare_f32(angle,0x1.921fb6p+2f)==SSX3_NUM_GREATER)
   angle=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(angle,0x1.921fb6p+2f));
  w[4-i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(ssx3_audio_sine(angle),span));
 }
 float sum=0.0f;
 for(unsigned i=0;i<5;i++){
  float angle=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended((double)i,0x1.921fb6p-1f));
  double c=ssx3_native_pc24_mul_extended(ssx3_audio_cosine(angle),0.46f);
  double window=ssx3_native_pc24_subtract_reverse_memory(c,0.54f);
  w[i]=-ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(window,w[i]));
  sum=ssx3_native_pc24_add_store(sum,i&1u?-w[i]:w[i]);
 }
 w[4]=ssx3_native_pc24_add_store(w[4],1.0f);
 sum=ssx3_native_pc24_add_store(sum,1.0f);
 double gain=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_add_registers(sum,sum),w[4]);
 if(gain<0.0)gain=-gain;
 double scale=ssx3_native_pc24_divide_reverse_memory(gain,1.0f);
 for(unsigned i=0;i<5;i++)w[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(scale,w[i]));
 return 0;
}

void ssx3_audio_highpass_process(struct ssx3_audio_highpass *p,const float *src,float *dst,size_t count)
{
 if(!p||!src||!dst)return;
 const float *w=p->weights;float *h=p->history;
 for(size_t i=0;i<count;i++){
  float x=src[i];
  double outer=ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_registers(h[7],x),w[0]);
  double next=ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_registers(h[0],h[6]),w[1]);
  double middle=ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_registers(h[5],h[1]),w[2]);
  double inner=ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_registers(h[4],h[2]),w[3]);
  double y;
  if((i&3u)&&i<(count&~(size_t)3)){
   y=ssx3_native_pc24_add_registers(next,outer);
   y=ssx3_native_pc24_add_registers(y,middle);
   y=ssx3_native_pc24_add_registers(y,inner);
  }else{
   y=ssx3_native_pc24_add_registers(outer,middle);
   y=ssx3_native_pc24_add_registers(y,inner);
   y=ssx3_native_pc24_add_registers(y,next);
  }
  dst[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(y,ssx3_native_pc24_mul_pair_extended(h[3],w[4])));
  memmove(h+1,h,7*sizeof *h);h[0]=x;
 }
}
