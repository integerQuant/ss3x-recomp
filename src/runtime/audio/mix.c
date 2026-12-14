#include "runtime/audio/mix.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
enum { CH=5, QUANTUM=32, BLOCK=256, SECTIONS=13 };
#define M24 0xffffffu
struct native_audio_mix {
 uint32_t input[CH][BLOCK];
 uint32_t history[SECTIONS][4],remainder[SECTIONS][2];
 unsigned pending;
};
static int64_t sx24(uint32_t v){return (int32_t)(v<<8)>>8;}
static uint32_t round24(int64_t a){
 int64_t v=a+0x800000;
 if((v&M24)==0)v&=~((int64_t)1<<24);
 v>>=24;if(v>0x7fffff)v=0x7fffff;if(v< -0x800000)v= -0x800000;
 return (uint32_t)v&M24;
}
static int64_t signed56(uint64_t v){
 v&=0x00ffffffffffffffULL;
 return v&0x0080000000000000ULL?(int64_t)(v|0xff00000000000000ULL):(int64_t)v;
}
static uint32_t trunc24(int64_t a){
 int64_t v=a>>24;if(v>0x7fffff)v=0x7fffff;if(v< -0x800000)v= -0x800000;
 return (uint32_t)v&M24;
}
/* Fixed coefficients recovered from the title's original effect. */
static const uint32_t filter_coeff[45]={
 0xc08974,0,0x7eed19,0xc00000,0,0x462af8,0x378620,0x378620,0x462af8,0x7fffff,
 0x84ef9e,0x763a35,0x763a35,0x84ef9e,0x7fffff,0xe648fe,0xe4b78a,0xe4b78a,0xe648fe,0x7fffff,
 0x8112e7,0x7ddc7f,0x7eedac,0x811254,0x7eedac,0x462af8,0x378620,0x511df3,0x4ef590,0x511df3,
 0x462af8,0x378620,0x511df3,0x4ef590,0x511df3,0x82101a,0x7be2ed,0x7be2ed,0x82101a,0x7fffff,
 0xaf2efc,0x2c7800,0x2c7800,0xaf2efc,0x7fffff
};
static const uint32_t level_gain[31]={
 0x48aa7,0x51884,0x5b7b1,0x66a4a,0x732ae,0x81385,0x90fcc,0xa2adb,0xb6873,0xccccd,
 0xe5ca1,0x101d3f,0x12149a,0x144961,0x16c311,0x198a13,0x1ca7d7,0x2026f3,0x241347,0x287a27,
 0x2d6a86,0x32f52d,0x392cee,0x4026e7,0x47facd,0x50c336,0x5a9df8,0x65ac8c,0x721483,0x7fffff,0x607000
};
static void filter(native_audio_mix*s,uint32_t *data,unsigned first,unsigned count,unsigned coeff){
 for(unsigned section=0;section<count;section++){
  unsigned k=first+section;uint32_t *h=s->history[k],*r=s->remainder[k];const uint32_t*c=filter_coeff+coeff+5*section;
  int64_t residue=signed56(((uint64_t)(r[0]&M24)<<24)|(r[1]&M24));
  if(r[0]&0x800000)residue=signed56((uint64_t)residue|0x00ff000000000000ULL);
  int64_t h0=sx24(h[0]);
  for(unsigned i=0;i<BLOCK;i++){
   int64_t h1=sx24(h[1]),v=sx24(data[i]),h2=sx24(h[2]),h3=sx24(h[3]);
   h[1]=(uint32_t)h0&M24;h[2]=(uint32_t)v&M24;h[3]=(uint32_t)h2&M24;
   int64_t a=-4*sx24(c[0])*h0-2*sx24(c[1])*h1+2*sx24(c[2])*v+4*sx24(c[3])*h2+2*sx24(c[4])*h3;
   a=signed56((uint64_t)a+(uint64_t)residue);uint32_t out=trunc24(a);data[i]=out;h0=sx24(out);
   residue=signed56((uint64_t)a-(uint64_t)(h0*16777216LL));
  }
  h[0]=(uint32_t)h0&M24;r[0]=(uint32_t)((uint64_t)residue>>24)&M24;r[1]=(uint32_t)residue&M24;
 }
}
static void render(native_audio_mix*s,const native_audio_mix_settings*settings,int16_t*out){
 uint32_t l[BLOCK],r[BLOCK];
 if(settings->mode==NATIVE_AUDIO_FILTERED){
  uint32_t level=settings->effect_level;if(level<1)level=1;if(level>31)level=31;
  uint32_t g=level_gain[level-1];
  for(unsigned c=0;c<CH;c++)for(unsigned i=0;i<BLOCK;i++)s->input[c][i]=round24(2*sx24(s->input[c][i])*sx24(g));
  uint32_t surround[BLOCK];const int64_t k=0x5a827a;
  for(unsigned i=0;i<BLOCK;i++){
   surround[i]=round24(2*k*sx24(s->input[3][i])+2*k*sx24(s->input[4][i]));
   int64_t center=2*k*sx24(s->input[1][i]);
   l[i]=round24(sx24(s->input[0][i])*16777216LL+center);
   r[i]=round24(sx24(s->input[2][i])*16777216LL+center);
  }
  filter(s,l,0,4,0);filter(s,r,4,4,0);filter(s,surround,8,5,20);
  for(unsigned i=0;i<BLOCK;i++){
   int64_t center=2*k*sx24(surround[i]);
   l[i]=round24(sx24(l[i])*16777216LL+center);
   r[i]=round24(sx24(r[i])*16777216LL-center);
  }
 }else{
  static const uint32_t stereo[10]={0x7fffff,0,0x5a8279,0x5a8279,0,0x7fffff,0x5a8279,0,0,0x5a8279};
  static const uint32_t mono[5]={0x400000,0x5a8279,0x400000,0x2d413c,0x2d413c};
  uint32_t coeff[10];unsigned count=settings->mode==NATIVE_AUDIO_MONO?5:10;
  memcpy(coeff,settings->mode==NATIVE_AUDIO_MONO?mono:stereo,count*sizeof *coeff);
  if(settings->gain_enabled)for(unsigned i=0;i<count;i++)coeff[i]=round24(2*sx24(coeff[i])*settings->gain_q23);
  for(unsigned i=0;i<BLOCK;i++){
   int64_t a=0,b=0;for(unsigned c=0;c<CH;c++){
    int64_t sample=sx24(s->input[c][i]);
    if(settings->mode==NATIVE_AUDIO_MONO)a+=2*sample*sx24(coeff[c]);
    else{a+=2*sample*sx24(coeff[2*c]);b+=2*sample*sx24(coeff[2*c+1]);}
   }
   l[i]=round24(a);r[i]=settings->mode==NATIVE_AUDIO_MONO?l[i]:round24(b);
  }
 }
 for(unsigned i=0;i<BLOCK;i++){
  uint32_t a=l[i]>>8,b=r[i]>>8;
  out[2*i]=(int16_t)(a&0x8000u?(int32_t)a-0x10000:(int32_t)a);
  out[2*i+1]=(int16_t)(b&0x8000u?(int32_t)b-0x10000:(int32_t)b);
 }
}
native_audio_mix *native_audio_mix_create(void){return calloc(1,sizeof(native_audio_mix));}
void native_audio_mix_destroy(native_audio_mix*s){free(s);}
int native_audio_mix_reset(native_audio_mix*s){if(!s)return NATIVE_AUDIO_MIX_INVALID;memset(s,0,sizeof *s);return 0;}
int native_audio_mix_ready(const native_audio_mix*s,const int16_t*out,size_t cap){
 if(!s)return NATIVE_AUDIO_MIX_INVALID;
 return s->pending==BLOCK-QUANTUM&&(!out||cap<BLOCK)?NATIVE_AUDIO_MIX_OUTPUT_FULL:NATIVE_AUDIO_MIX_OK;
}
int native_audio_mix_push(native_audio_mix*s,const native_audio_buses*b,const native_audio_mix_settings*cfg,int16_t*out,size_t cap,size_t*consumed,size_t*produced){
 if(!s||!b||!cfg||!consumed||!produced||consumed==produced||!b->left||!b->center||!b->right||!b->surround_left||!b->surround_right||
    cfg->mode<NATIVE_AUDIO_STEREO||cfg->mode>NATIVE_AUDIO_FILTERED||(cfg->gain_enabled!=0&&cfg->gain_enabled!=1)||
    cfg->gain_q23< -0x800000||cfg->gain_q23>0x7fffff)return NATIVE_AUDIO_MIX_INVALID;
 *consumed=*produced=0;
 if(s->pending==BLOCK-QUANTUM&&(!out||cap<BLOCK))return NATIVE_AUDIO_MIX_OUTPUT_FULL;
 const int32_t*channels[CH]={b->left,b->center,b->right,b->surround_left,b->surround_right};
 for(unsigned c=0;c<CH;c++)for(unsigned i=0;i<QUANTUM;i++)if(channels[c][i]< -0x800000||channels[c][i]>0x7fffff)return NATIVE_AUDIO_MIX_INVALID;
 for(unsigned c=0;c<CH;c++)for(unsigned i=0;i<QUANTUM;i++)s->input[c][s->pending+i]=(uint32_t)channels[c][i]&M24;
 s->pending+=QUANTUM;*consumed=QUANTUM;
 if(s->pending==BLOCK){render(s,cfg,out);s->pending=0;*produced=BLOCK;}
 return 0;
}
int native_audio_mix_source6_push(native_audio_mix*s,const int16_t*source,const float gains[6],const native_audio_mix_settings*cfg,int16_t*out,size_t cap,size_t*consumed,size_t*produced){
 if(!s||!source||!gains)return NATIVE_AUDIO_MIX_INVALID;
 for(unsigned i=0;i<6;i++)if(!isfinite(gains[i]))return NATIVE_AUDIO_MIX_INVALID;
 static const unsigned lane[5]={0,2,1,4,5};int32_t samples[5][QUANTUM];
 for(unsigned c=0;c<5;c++)for(unsigned i=0;i<QUANTUM;i++){
  float sample=(float)source[i*6+lane[c]]/32768.0f;
  float mixed=sample*gains[lane[c]];double v=(double)mixed*8388608.0;
  samples[c][i]=v>=8388607.0?8388607:v<=-8388608.0?-8388608:(int32_t)v;
 }
 native_audio_buses b={samples[0],samples[1],samples[2],samples[3],samples[4]};
 return native_audio_mix_push(s,&b,cfg,out,cap,consumed,produced);
}
int native_audio_mix_bus32_push(native_audio_mix*s,const float*bins,size_t count,const native_audio_mix_settings*cfg,int16_t*out,size_t cap,size_t*consumed,size_t*produced){
 if(!s||!bins||count!=32*QUANTUM)return NATIVE_AUDIO_MIX_INVALID;
 for(unsigned i=0;i<32*QUANTUM;i++)if(!isfinite(bins[i]))return NATIVE_AUDIO_MIX_INVALID;
 static const unsigned lane[5]={0,2,1,4,5};int32_t samples[5][QUANTUM];
 for(unsigned c=0;c<5;c++)for(unsigned i=0;i<QUANTUM;i++){
  double v=(double)bins[lane[c]*QUANTUM+i]*8388608.0;
  samples[c][i]=v>=8388607.0?8388607:v<=-8388608.0?-8388608:(int32_t)v;
 }
 native_audio_buses b={samples[0],samples[1],samples[2],samples[3],samples[4]};
 return native_audio_mix_push(s,&b,cfg,out,cap,consumed,produced);
}
