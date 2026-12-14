#include "frontend/scenes/particle_tracks.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>
static __m128 sub4(__m128 a,__m128 b)
{__asm__ volatile("subps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 mul4(__m128 a,__m128 b)
{__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 add4(__m128 a,__m128 b)
{__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}
float ssx3_menu_particle_interpolate_tracks(float first[4],float second[4],
 const float a[4],const float b[4],const float c[4],const float d[4],
 float fraction,float time)
{
 __m128 start_a=_mm_loadu_ps(a);
 float stored_fraction=ssx3_native_original_load_store_f32(fraction);
 __m128 end_a=_mm_loadu_ps(b);
 float stored_time=ssx3_native_original_load_store_f32(time);
 __m128 factor=_mm_set1_ps(stored_fraction);
 __m128 delta_a=sub4(end_a,start_a);
 delta_a=mul4(delta_a,factor);
 __m128 result_a=add4(start_a,delta_a);
 __m128 end_b=_mm_loadu_ps(d);
 _mm_storeu_ps(first,result_a);
 __m128 start_b=_mm_loadu_ps(c);
 __m128 delta_b=sub4(end_b,start_b);
 delta_b=mul4(delta_b,factor);
 __m128 result_b=add4(start_b,delta_b);
 _mm_storeu_ps(second,result_b);
 return stored_time;
}
