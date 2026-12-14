#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>

/* SSE operand order is material for NaN payloads and exception flags. */
static __m128 mul(__m128 a, __m128 b) { __asm__ volatile("mulps %1,%0" : "+x"(a) : "x"(b)); return a; }
static __m128 add(__m128 a, __m128 b) { __asm__ volatile("addps %1,%0" : "+x"(a) : "x"(b)); return a; }
static __m128 sub(__m128 a, __m128 b) { __asm__ volatile("subps %1,%0" : "+x"(a) : "x"(b)); return a; }
static __m128 nle(__m128 a, __m128 b) { __asm__ volatile("cmpnleps %1,%0" : "+x"(a) : "x"(b)); return a; }
static __m128 le(__m128 a, __m128 b) { __asm__ volatile("cmpleps %1,%0" : "+x"(a) : "x"(b)); return a; }
static unsigned clip(__m128 p, __m128 zero_source)
{
    __m128 w=_mm_shuffle_ps(p,p,_MM_SHUFFLE(3,3,3,3));
    __m128 zero=sub(zero_source,zero_source);
    unsigned low=(unsigned)_mm_movemask_ps(nle(sub(zero,w),p))&7u;
    unsigned high=(unsigned)_mm_movemask_ps(le(w,p));
    return (low | ((high & ~low)<<3)) & 0x3fu;
}
/* 1BA690: box corners are transformed and tested in source order. The
 * caller owns all three input arrays for the duration of this operation. */
int ssx3_native_box_visibility(const float minimum[3], const float maximum[3],
                                const float matrix[16])
{
    float a0=ssx3_native_original_load_store_f32(minimum[0]);
    float a1=ssx3_native_original_load_store_f32(minimum[1]);
    float a2=ssx3_native_original_load_store_f32(minimum[2]);
    float b0=ssx3_native_original_load_store_f32(maximum[0]);
    __m128 m0=_mm_loadu_ps(matrix),m1=_mm_loadu_ps(matrix+4);
    __m128 m2=_mm_loadu_ps(matrix+8),m3=_mm_loadu_ps(matrix+12);
    float b1=ssx3_native_original_load_store_f32(maximum[1]);
    __m128 x1=mul(m0,_mm_set1_ps(b0));
    __m128 x0=mul(m0,_mm_set1_ps(a0));
    __m128 y1=mul(m1,_mm_set1_ps(b1));
    float b2=ssx3_native_original_load_store_f32(maximum[2]);
    __m128 y0=mul(m1,_mm_set1_ps(a1));
    __m128 z1=mul(m2,_mm_set1_ps(b2));
    __m128 z0=mul(m2,_mm_set1_ps(a2));
    __m128 xy1=add(x1,y1),xy0=add(x0,y0),p;
    unsigned any=0,all=0x3f,c;
#define CORNER(v,z) do { p=(v);c=clip(p,(z));any|=c;all&=c; } while(0)
    CORNER(add(add(xy0,z0),m3),p);
    CORNER(add(add(xy0,z1),m3),m3);
    CORNER(add(add(add(x0,z0),y1),m3),p);
    CORNER(add(add(add(y0,z0),x1),m3),p);
    CORNER(add(add(xy1,z1),m3),p);
    CORNER(add(add(xy1,z0),m3),m3);
    CORNER(add(add(add(x1,z1),y0),m3),m3);
    CORNER(add(add(add(y1,z1),x0),m3),m3);
#undef CORNER
    return all ? 1 : any ? 2 : 0;
}
