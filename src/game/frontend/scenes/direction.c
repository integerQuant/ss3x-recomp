#include "frontend/scenes/direction.h"
#include "frontend/scenes/angle.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>
#include <string.h>
static __m128 sub4(__m128 a,__m128 b)
{__asm__ volatile("subps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 add4(__m128 a,__m128 b)
{__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 mul4(__m128 a,__m128 b)
{__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
/* The original RSQRTPS estimate may differ between Xbox silicon and the
 * host; this needs numeric qualification before the actor path is enabled. */
static __m128 rsqrt4(__m128 a)
{__m128 b;__asm__ volatile("rsqrtps %1,%0":"=x"(b):"x"(a));return b;}
static __m128 sqrt4(__m128 a)
{__m128 b;__asm__ volatile("sqrtps %1,%0":"=x"(b):"x"(a));return b;}
static __m128 sum_squares(__m128 v)
{
 __m128 sum=mul4(v,v);
 sum=add4(sum,_mm_shuffle_ps(sum,sum,0xb1));
 return add4(sum,_mm_shuffle_ps(sum,sum,0x4e));
}
void ssx3_menu_direction_prepare(float camera_point[4],float direction[4],
 float *horizontal,float *elevation,const float zero[4],
 const float camera[16],const float point[4])
{
 float delta[4],transposed[16];
 ssx3_native_sse_sub4(delta,zero,camera+12);
 for(unsigned i=0;i<4;i++)for(unsigned j=0;j<4;j++)transposed[i*4+j]=camera[j*4+i];
 ssx3_native_project_vector(camera_point,delta,transposed);
 camera_point[3]=1.0f;
 __m128 v=sub4(_mm_loadu_ps(point),_mm_loadu_ps(camera_point));
 __m128 sum=sum_squares(v),inverse=rsqrt4(sum);
 __m128 correction=mul4(sum,inverse);
 correction=mul4(correction,inverse);
 correction=sub4(_mm_set1_ps(3.0f),correction);
 correction=mul4(correction,inverse);
 correction=mul4(correction,_mm_set1_ps(0.5f));
 v=mul4(correction,v);
 _mm_storeu_ps(direction,v);
 float z=direction[2];
 direction[2]=0.0f;
 __m128 plane=_mm_loadu_ps(direction);
 __m128 length=sqrt4(sum_squares(plane));
 float lanes[4];_mm_storeu_ps(lanes,length);
 *horizontal=lanes[0];
 float quotient=ssx3_native_original_div_f32(z,*horizontal);
 *elevation=ssx3_native_original_negate_f32(ssx3_menu_direction_atan(quotient));
}

static float atan2_pc24(double y,float x)
{
 float result;
 /* FSQRT has already produced the retained PC24 operand; FPATAN itself is
  * a native instruction under the fixed thread policy. */
 __asm__ volatile("fldl %1\n\tflds %2\n\tfpatan\n\tfstps %0"
                  : "=m"(result) : "m"(y), "m"(x) : "st", "st(1)");
 return result;
}
float ssx3_menu_direction_angle_between(const float plane[4],const float reference[4])
{
 __m128 p=_mm_loadu_ps(plane),ref=_mm_loadu_ps(reference);
 float a[4],b[4];
 _mm_storeu_ps(a,sum_squares(p));
 _mm_storeu_ps(b,sum_squares(ref));
 float product=ssx3_native_original_mul_f32(b[0],a[0]);
 float length=ssx3_native_original_sqrt_f32(product);
 uint32_t epsilon_bits=0x3a83126fu;float epsilon;memcpy(&epsilon,&epsilon_bits,sizeof epsilon);
 float result;
 if(ssx3_native_original_compare_f32(length,epsilon)==SSX3_NUM_LESS)result=0.0f;
 else {
  __m128 dot=mul4(p,ref);
  dot=add4(dot,_mm_shuffle_ps(dot,dot,0xb1));
  dot=add4(dot,_mm_shuffle_ps(dot,dot,0x4e));
  _mm_storeu_ps(a,dot);
  float ratio=ssx3_native_original_div_f32(a[0],length);
  if(ssx3_native_original_compare_f32(ratio,-1.0f)==SSX3_NUM_LESS)ratio=-1.0f;
  else if(ssx3_native_original_compare_f32(ratio,1.0f)==SSX3_NUM_GREATER)ratio=1.0f;
  double loaded=ssx3_native_pc24_load_extended(ratio);
  double square=ssx3_native_pc24_mul_registers(loaded,loaded);
  double one=ssx3_native_pc24_load_extended(1.0f);
  double root=ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_sub_registers(one,square));
  result=ssx3_native_original_load_store_f32(atan2_pc24(root,ratio));
 }
 return result;
}
float ssx3_menu_direction_heading(const float plane[4],float horizontal,const float reference[4])
{
 if(ssx3_native_original_compare_f32(horizontal,0.0f)!=SSX3_NUM_GREATER)return 0.0f;
 float result=ssx3_menu_direction_angle_between(plane,reference);
 if(ssx3_native_original_compare_f32(plane[0],0.0f)==SSX3_NUM_LESS)
  result=ssx3_native_original_sub_f32(0x1.921fb6p+2f,result);
 return result;
}
