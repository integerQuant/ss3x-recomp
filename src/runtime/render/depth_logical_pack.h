#ifndef SSX3_GPU_DEPTH_LOGICAL_PACK_H
#define SSX3_GPU_DEPTH_LOGICAL_PACK_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#if defined(__GNUC__) && !defined(__clang__) && defined(__x86_64__) && defined(__SSE2_MATH__)
#include <emmintrin.h>
#endif
/* Caller has validated every float and the FE/MXCSR nearest mode, and owns
 * disjoint full planes. The four-byte depth plane is rewritten in place. */
static void ssx3_gpu_depth_logical_pack(unsigned char *depth,const unsigned char *stencil,size_t pixels){
 size_t p=0;
#if defined(__GNUC__) && !defined(__clang__) && defined(__x86_64__) && defined(__SSE2_MATH__)
 const __m128d scale=_mm_set1_pd(16777215.0),half=_mm_set1_pd(0.5);
 const __m128i zero=_mm_setzero_si128();
 for(;pixels-p>=4;p+=4){
  __m128 v=_mm_castsi128_ps(_mm_loadu_si128((const __m128i *)(depth+p*4u)));
  __m128d a=_mm_cvtps_pd(v),b=_mm_cvtps_pd(_mm_movehl_ps(v,v));
  a=_mm_add_pd(_mm_mul_pd(a,scale),half);b=_mm_add_pd(_mm_mul_pd(b,scale),half);
  __m128i qa=_mm_cvttpd_epi32(a),qb=_mm_cvttpd_epi32(b),q=_mm_unpacklo_epi64(qa,qb);
  uint32_t st;memcpy(&st,stencil+p,4);
  __m128i st8=_mm_cvtsi32_si128((int)st),st16=_mm_unpacklo_epi8(st8,zero);
  __m128i st32=_mm_unpacklo_epi16(st16,zero);
  q=_mm_or_si128(_mm_slli_epi32(q,8),st32);
  _mm_storeu_si128((__m128i *)(depth+p*4u),q);
 }
#endif
 for(;p<pixels;p++){
  float actual;memcpy(&actual,depth+p*4u,4);
  uint32_t q=((uint32_t)floor((double)actual*16777215.0+0.5)<<8)|stencil[p];
  for(unsigned b=0;b<4;b++)depth[p*4u+b]=(unsigned char)(q>>(8*b));
 }
}
#endif
