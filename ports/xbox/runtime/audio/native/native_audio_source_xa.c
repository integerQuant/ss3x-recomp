#include "native_audio_source_xa.h"
#include <string.h>
#if (defined(__i386__) || defined(__x86_64__)) && (defined(__GNUC__) || defined(__clang__))
#include <xmmintrin.h>
int ssx3_native_source_xa_decode(ssx3_native_source_xa_context *c,unsigned frames,const unsigned char *tables) {
 uint32_t host,status,control=c->mx;
 if(!frames || frames>128u || (control&0xffff0040u) || (control&0x1f80u)!=0x1f80u)return 0;
 __m128 v2,v3,v4;
 memcpy(&v2,&c->x2,16);memcpy(&v3,&c->x3,16);memcpy(&v4,&c->x4,16);
 __asm__ volatile("stmxcsr %0; ldmxcsr %1" : "=m"(host) : "m"(control) : "memory");
 for(unsigned frame=0;frame<frames;frame++){
  uint32_t c1,c2,row[16],out[28];const uint8_t *src=c->input+1;
  unsigned f=c->input[0]>>4,scale=c->input[0]&15;
  memcpy(&c1,tables+4*f,4);memcpy(&c2,tables+0x10+4*f,4);memcpy(row,tables+0x20+64*scale,64);
  for(unsigned i=0;i<14;i++){
   uint32_t a=row[src[i]>>4],b=row[src[i]&15];
   __asm__ volatile(
    "mulss %[c1], %[v4]\n\t"
    "mulss %[c2], %[v3]\n\t"
    "addss %[a], %[v4]\n\t"
    "mulss %[c2], %[v2]\n\t"
    "addss %[v3], %[v4]\n\t"
    "movss %[v4], %[o0]\n\t"
    "movss %[v4], %[v3]\n\t"
    "mulss %[c1], %[v4]\n\t"
    "addss %[b], %[v4]\n\t"
    "addss %[v2], %[v4]\n\t"
    "movss %[v4], %[v2]\n\t"
    "movss %[v4], %[o1]"
    : [v2] "+&x"(v2),[v3] "+&x"(v3),[v4] "+&x"(v4),
      [o0] "=m"(out[2*i]),[o1] "=m"(out[2*i+1])
    : [c1] "m"(c1),[c2] "m"(c2),[a] "m"(a),[b] "m"(b)
    : "memory");
  }
  memcpy(c->output,out,sizeof out);
  c->last_header=c->input[0];c->last_nibble=c->input[14]&15u;
  c->input+=15;c->output+=112;c->remaining-=28;
 }
 __asm__ volatile("stmxcsr %0; ldmxcsr %1" : "=m"(status) : "m"(host) : "memory");
 memcpy(&c->x2,&v2,16);memcpy(&c->x3,&v3,16);memcpy(&c->x4,&v4,16);
 c->mx=control|(status&0x3fu);return 1;
}

#else
int ssx3_native_source_xa_decode(ssx3_native_source_xa_context *c,unsigned frames,const unsigned char *tables){(void)c;(void)frames;(void)tables;return 0;}
#endif
