#include "player/animation/pose_math.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
static double product(float a,float b){return ssx3_native_pc24_mul_pair_extended(a,b);}
static double plus(double a,double b){return ssx3_native_pc24_add_registers(a,b);}
static double minus(double a,double b){return ssx3_native_pc24_sub_registers(a,b);}
static float store(double a){return ssx3_native_pc24_store_extended(a);}
static float difference_of_products(float a,float b,float c,float d)
{double first=product(a,b);double second=product(c,d);return store(minus(first,second));}
int ssx3_animation_quaternion_from_axis(float out[4],const float axis[4],float angle)
{
 float cosine,sine;
 if(!ssx3_native_original_sincos_f32(ssx3_native_original_mul_f32(angle,0.5f),&cosine,&sine))return EDOM;
 out[2]=ssx3_native_original_mul_f32(sine,axis[2]);out[1]=ssx3_native_original_mul_f32(sine,axis[1]);
 out[0]=ssx3_native_original_mul_f32(sine,axis[0]);out[3]=cosine;return 0;
}
void ssx3_animation_quaternion_to_axis(const float value[4],float *angle,float axis[4],const float fallback[4])
{
 int positive=ssx3_native_original_compare_f32(value[3],0.0f)==SSX3_NUM_GREATER;
 float w=value[3];
 if(positive){if(ssx3_native_original_compare_f32(w,1.0f)==SSX3_NUM_GREATER)w=1.0f;}
 else{
  if(ssx3_native_original_compare_f32(w,-1.0f)==SSX3_NUM_LESS)w=-1.0f;
  w=ssx3_native_original_negate_f32(w);
 }
 double root=ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_subtract_reverse_memory(product(w,w),1.0f));
 float half;
 __asm__ volatile("fldl %1; flds %2; fpatan; fstps %0":"=m"(half):"m"(root),"m"(w):"st","st(1)");
 *angle=ssx3_native_original_add_f32(half,half);
 enum ssx3_numeric_order c=ssx3_native_original_compare_f32(*angle,0x1.4f8b58p-17f);
 if(c==SSX3_NUM_LESS||c==SSX3_NUM_UNORDERED){memcpy(axis,fallback,4*sizeof(float));return;}
 float sine=ssx3_native_original_sin_f32(ssx3_native_original_mul_f32(*angle,positive?0.5f:-0.5f));
 __m128 divisor=_mm_set1_ps(sine),r=_mm_rcp_ps(divisor);
 __m128 scale=_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(divisor,r),r));
 _mm_storeu_ps(axis,_mm_mul_ps(_mm_set_ps(0.0f,value[2],value[1],value[0]),scale));
}
/* 1D670: each product remains PC24 until the named output store. */
void ssx3_animation_quaternion_product(float out[4],const float a[4],const float b[4])
{
 float result[4];
 double t=product(a[3],b[3]);t=minus(t,product(b[0],a[0]));
 t=minus(t,product(a[1],b[1]));t=minus(t,product(a[2],b[2]));result[3]=store(t);
 t=product(a[3],b[0]);t=plus(t,product(a[0],b[3]));
 t=plus(t,product(a[1],b[2]));t=minus(t,product(a[2],b[1]));result[0]=store(t);
 t=product(b[1],a[3]);t=plus(t,product(a[1],b[3]));
 t=plus(t,product(a[2],b[0]));t=minus(t,product(b[2],a[0]));result[1]=store(t);
 t=product(b[2],a[3]);t=plus(t,product(b[1],a[0]));
 t=plus(t,product(a[2],b[3]));t=minus(t,product(a[1],b[0]));result[2]=store(t);
 memcpy(out,result,sizeof result);
}
/* 1D920 preserves every actual F32 temporary and arithmetic order. */
void ssx3_animation_rotate_vector(float out[4],const float q[4],const float v[4])
{
 float a=difference_of_products(v[1],q[0],v[0],q[1]);
 float b=difference_of_products(q[2],v[0],q[0],v[2]);
 float c=difference_of_products(q[1],v[2],v[1],q[2]);
 float d=difference_of_products(b,q[0],c,q[1]);
 float e=difference_of_products(c,q[2],a,q[0]);
 float f=difference_of_products(a,q[1],b,q[2]);
 float d2=ssx3_native_original_add_f32(d,d);
 float e2=ssx3_native_original_add_f32(e,e);
 float f2=ssx3_native_original_add_f32(f,f);
 float w2=ssx3_native_original_add_f32(q[3],q[3]);
 float aw=ssx3_native_original_mul_f32(a,w2);
 float bw=ssx3_native_original_mul_f32(b,w2);
 float cw=ssx3_native_original_mul_f32(c,w2);
 aw=ssx3_native_original_add_f32(aw,v[2]);
 bw=ssx3_native_original_add_f32(bw,v[1]);
 cw=ssx3_native_original_add_f32(cw,v[0]);
 d2=ssx3_native_original_add_f32(d2,aw);
 e2=ssx3_native_original_add_f32(e2,bw);
 f2=ssx3_native_original_add_f32(cw,f2);
 out[0]=f2;out[1]=e2;out[2]=d2;out[3]=0.0f;
}
static __m128 op_mul(__m128 a,__m128 b)
{__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 op_add(__m128 a,__m128 b)
{__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 op_sub(__m128 a,__m128 b)
{__asm__ volatile("subps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 op_rsqrt(__m128 a)
{__m128 r;__asm__ volatile("rsqrtps %1,%0":"=x"(r):"x"(a));return r;}
void ssx3_animation_blend_quaternion(float destination[4],const float value[4],float weight)
{
 weight=ssx3_native_original_load_store_f32(weight);
 __m128 old=_mm_loadu_ps(destination),v=_mm_loadu_ps(value);
 __m128 prod=op_mul(old,v);
 prod=op_add(prod,_mm_shuffle_ps(prod,prod,0xb1));
 prod=op_add(prod,_mm_shuffle_ps(prod,prod,0x4e));
 uint32_t bits[4],dot;memcpy(bits,&v,sizeof bits);
 memcpy(&dot,&prod,sizeof dot);dot&=0x80000000u;
 for(unsigned i=0;i<4;i++)bits[i]^=dot;
 memcpy(&v,bits,sizeof v);
 __m128 delta=op_mul(op_sub(v,old),_mm_set1_ps(weight));
 float d[4];_mm_storeu_ps(d,delta);
 /* Source adds the four deltas with x87 F32 memory stores. */
 for(unsigned i=0;i<4;i++)destination[i]=ssx3_native_original_add_f32(d[i],destination[i]);
 __m128 q=_mm_loadu_ps(destination),sq=op_mul(q,q);
 sq=op_add(sq,_mm_shuffle_ps(sq,sq,0xb1));
 sq=op_add(sq,_mm_shuffle_ps(sq,sq,0x4e));
 __m128 estimate=op_rsqrt(sq);
 __m128 term=op_mul(op_mul(sq,estimate),estimate);
 term=op_sub(_mm_set1_ps(3.0f),term);
 term=op_mul(op_mul(term,estimate),_mm_set1_ps(0.5f));
 _mm_storeu_ps(destination,op_mul(term,q));
}
/* 20A040 interprets three sampled components as a hyperspherical rotation.
 * Each product below has the exact source F32 store before its next use. */
void ssx3_animation_sample_rotation(float out[4],const float input[3])
{
 float p[3],r[3];
 for(unsigned i=0;i<3;i++)ssx3_native_original_rotation_pair(input[i],&p[i],&r[i]);
 float pair=ssx3_native_original_mul_f32(p[1],p[0]);
 float z=ssx3_native_original_mul_f32(r[1],p[0]);
 out[0]=r[0];
 out[1]=ssx3_native_original_mul_f32(pair,r[2]);
 out[3]=ssx3_native_original_mul_f32(pair,p[2]);
 out[2]=z;
}
