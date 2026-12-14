#ifndef SSX3_NATIVE_SOURCE_RESAMPLE_H
#define SSX3_NATIVE_SOURCE_RESAMPLE_H
#include <stdint.h>
#include <xmmintrin.h>
typedef union { uint32_t u[4]; __m128 v; } ssx3_native_source_resample_xmm;
typedef struct { uint32_t index, phase, mxcsr; ssx3_native_source_resample_xmm x1,x3,x5,x6; } ssx3_native_source_resample_state;
void ssx3_native_source_resample8(const uint32_t *,unsigned char *,unsigned char *,uint32_t,uint32_t,ssx3_native_source_resample_state *);
#endif

