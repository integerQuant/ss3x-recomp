#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
#include "native_audio_source_resample.h"

/* One original 19C382 eight-sample block. The caller has already checked
 * every pointer, alias, guest observer, FP environment and ownership. */

void ssx3_native_source_resample8(const uint32_t *input, unsigned char *scratch,
                       unsigned char *output, uint32_t integer_step,
                       uint32_t fraction_step, ssx3_native_source_resample_state *s) {
 uint32_t ix=s->index, phase=s->phase, host, status, initial=s->mxcsr;
 ssx3_native_source_resample_xmm upper[2],lo[2],frac[2];
 for(unsigned i=0;i<8;i++) {
  uint32_t frac=phase>>1, hi,lo;
  memcpy(&hi,input+ix+1,4);
  upper[i/4].u[i%4]=hi;
  memcpy(scratch+0x30+4*i,&frac,4);
  memcpy(scratch+0x20+4*(i&3),&hi,4);
  memcpy(&lo,input+ix,4);
  uint64_t sum=(uint64_t)(frac<<1)+fraction_step;
  phase=(uint32_t)sum;
  memcpy(scratch+4*i,&lo,4);
  ix += integer_step+(uint32_t)(sum>>32);
 }
 memcpy(lo,scratch,32);memcpy(frac,scratch+0x30,32);
 ssx3_native_source_resample_xmm x1,x3,x5,x6;
 _Alignas(16) const uint32_t scale[4]={0x30000000u,0x30000000u,0x30000000u,0x30000000u};
 __asm__ volatile("stmxcsr %0; ldmxcsr %1":"=m"(host):"m"(initial):"memory");
 __asm__ volatile(
  "movups %[u0],%%xmm1\n\t movups %[u1],%%xmm3\n\t"
  "movdqu %[f0],%%xmm6\n\t movdqu %[f1],%%xmm5\n\t"
  "cvtdq2ps %%xmm6,%%xmm6\n\t cvtdq2ps %%xmm5,%%xmm5\n\t"
  "mulps %[scale],%%xmm6\n\t mulps %[scale],%%xmm5\n\t"
  "subps %[l0],%%xmm1\n\t subps %[l1],%%xmm3\n\t"
  "mulps %%xmm6,%%xmm1\n\t mulps %%xmm5,%%xmm3\n\t"
  "addps %[l0],%%xmm1\n\t addps %[l1],%%xmm3\n\t"
  "movups %%xmm1,%[x1]\n\t movups %%xmm3,%[x3]\n\t"
  "movups %%xmm5,%[x5]\n\t movups %%xmm6,%[x6]"
  : [x1]"=m"(x1),[x3]"=m"(x3),[x5]"=m"(x5),[x6]"=m"(x6)
  : [u0]"m"(upper[0]),[u1]"m"(upper[1]),
    [l0]"m"(lo[0]),[l1]"m"(lo[1]),
    [f0]"m"(frac[0]),[f1]"m"(frac[1]),
    [scale]"m"(scale)
  : "xmm1","xmm3","xmm5","xmm6","memory");
 __asm__ volatile("stmxcsr %0; ldmxcsr %1":"=m"(status):"m"(host):"memory");
 memcpy(output,&x1,16);memcpy(output+16,&x3,16);
 s->x1=x1;s->x3=x3;s->x5=x5;s->x6=x6;
 s->index=ix;s->phase=phase;s->mxcsr=initial|(status&0x3f);
}

