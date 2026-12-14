#include <stdint.h>
#include <string.h>
#include <fenv.h>
/* Original USA 19995E float-to-PCM loop. The runtime caller owns retained
 * writable spans, the audio mutant and the exclusive RAM gate. */
int ssx3_native_source_mix_pcm16(unsigned char *src,unsigned char *dst,unsigned n,
 uint32_t initial_edx,uint32_t *last_edx,double *last_fp) {
 if(!src||!dst||!last_edx||!last_fp||!n||n>512||fegetround()!=FE_TONEAREST)return 0;
 for(unsigned i=0;i<n;i++){uint32_t b;memcpy(&b,src+4*i,4);if((b&0x7f800000u)==0x7f800000u)return 0;}
 uint32_t edx=initial_edx; double last=0;
 for(unsigned i=0;i<n;i++){
  float f;memcpy(&f,src+4*i,4);
  volatile double sum=(double)f+12582912.0;
  volatile float rounded=(float)sum;
  float v=rounded;uint32_t bits;memcpy(&bits,&v,4);memcpy(src+4*i,&bits,4);
  unsigned x=bits&0xfffff;uint16_t out;
  if(x<=0x7fff||x>=0xf8000)out=(uint16_t)x;
  else {edx=x<0x80000?0x7fff:0xffff8000u;out=(uint16_t)edx;}
  memcpy(dst+2*i,&out,2);last=sum;
 }
 *last_edx=edx;*last_fp=last;return 1;
}

#include <stdint.h>
#include <string.h>
/* Caller validates and retains six planar S16LE spans and output storage. */
void ssx3_native_source_interleave_pcm16(const unsigned char *src,unsigned char *out,unsigned n){
 static const unsigned char order[6]={4,1,0,5,3,2};
 for(unsigned i=0;i<n;i++)for(unsigned j=0;j<6;j++)
  memcpy(out+12u*i+2u*j,src+2u*(n*order[j]+i),2);
}
