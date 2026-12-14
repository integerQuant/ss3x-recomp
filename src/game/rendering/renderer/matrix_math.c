#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
#include <xmmintrin.h>

static __m128 multiply(__m128 a,__m128 b)
{__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 add(__m128 a,__m128 b)
{__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}

/* 5A550 snapshots all four source rows before writing any destination row.
 * Each right row is reloaded at its source point, including genuine aliasing. */
void ssx3_native_matrix_multiply(float left[16],const float right[16])
{
 __m128 source[4];for(unsigned i=0;i<4;i++)source[i]=_mm_loadu_ps(left+4*i);
 for(unsigned row=0;row<4;row++){
  float *out=left+row*4;const float *in=right+row*4;
  float coefficient=ssx3_native_original_load_store_f32(in[0]);
  __m128 result=multiply(source[0],_mm_set1_ps(coefficient));_mm_storeu_ps(out,result);
  for(unsigned term=1;term<4;term++){
   coefficient=ssx3_native_original_load_store_f32(in[term]);
   result=add(multiply(source[term],_mm_set1_ps(coefficient)),result);
   _mm_storeu_ps(out,result);
  }
 }

}
int ssx3_native_matrix_rotate_axis(float matrix[16],const float axis[3],float angle,
 const float homogeneous_origin[4])
{
 float old[16],translation[4];memcpy(old,matrix,sizeof old);
 memcpy(translation,matrix+12,sizeof translation);
 /* 62696 substitutes the homogeneous origin in the saved right operand.
  * Reusing its old translation here would apply that translation twice. */
 memcpy(old+12,homogeneous_origin,sizeof translation);
 if(!ssx3_native_matrix_axis_angle(matrix,axis,angle))return 0;
 memcpy(matrix+12,translation,sizeof translation);
 ssx3_native_matrix_multiply(matrix,old);return 1;
}

/* 1CB220 transposes only the 3x3 rotation, then transforms the real process
 * zero minus the old translation. Its input W is forced to zero and the new
 * translation W is forced to one at their original store points. */
void ssx3_native_matrix_rigid_inverse(float m[16],const float zero_vector[4])
{
 float translation[4],delta[4],result[4],temporary;
 memcpy(translation,m+12,sizeof translation);
 temporary=m[1];m[1]=m[4];m[4]=temporary;
 temporary=m[2];m[2]=m[8];m[8]=temporary;
 temporary=m[6];m[6]=m[9];m[9]=temporary;
 ssx3_native_sse_sub4(delta,zero_vector,translation);delta[3]=0.0f;
 ssx3_native_project_vector(result,delta,m);result[3]=1.0f;
 memcpy(m+12,result,sizeof result);
}
/* 5CB00: the source stores FSINCOS results, (1-cosine), and six products to
 * F32 before its nine PC24 multiply/add or multiply/subtract expressions.
 * This is the game's native numeric algorithm, with one thread FP policy. */
int ssx3_native_matrix_axis_angle(float m[16],const float axis[3],float angle)
{
 float cosine,sine;
 if(!ssx3_native_original_sincos_f32(angle,&cosine,&sine))return 0;
 float difference=ssx3_native_original_sub_f32(1.0f,cosine);
 float x=ssx3_native_original_mul_f32(difference,axis[0]);
 float y=ssx3_native_original_mul_f32(difference,axis[1]);
 float z=ssx3_native_original_mul_f32(difference,axis[2]);
 float sx=ssx3_native_original_mul_f32(sine,axis[0]);
 float sy=ssx3_native_original_mul_f32(sine,axis[1]);
 float sz=ssx3_native_original_mul_f32(sine,axis[2]);
 m[0]=ssx3_native_original_mul_add_f32(x,axis[0],cosine);
 m[4]=ssx3_native_original_mul_add_f32(x,axis[1],sz);
 m[8]=ssx3_native_original_mul_sub_f32(x,axis[2],sy);m[12]=0.0f;
 m[1]=ssx3_native_original_mul_sub_f32(y,axis[0],sz);
 m[5]=ssx3_native_original_mul_add_f32(y,axis[1],cosine);
 m[9]=ssx3_native_original_mul_add_f32(y,axis[2],sx);m[13]=0.0f;
 m[2]=ssx3_native_original_mul_add_f32(z,axis[0],sy);
 m[6]=ssx3_native_original_mul_sub_f32(z,axis[1],sx);
 float final_axis=axis[2];
 m[14]=0.0f;m[3]=m[7]=m[11]=0.0f;m[15]=1.0f;
 m[10]=ssx3_native_original_mul_add_f32(z,final_axis,cosine);
 return 1;
}

/* 5A7E0 keeps the doubled components and all nine products in actual F32
 * temporaries. Its last two diagonal coefficients share the stored 1-xx. */
void ssx3_native_matrix_quaternion(float m[16],const float q[4])
{
 float x2=ssx3_native_original_add_f32(q[0],q[0]);
 float y2=ssx3_native_original_add_f32(q[1],q[1]);
 float z2=ssx3_native_original_add_f32(q[2],q[2]);
 float xx=ssx3_native_original_mul_f32(x2,q[0]);
 float xy=ssx3_native_original_mul_f32(y2,q[0]);
 float xz=ssx3_native_original_mul_f32(z2,q[0]);
 float yy=ssx3_native_original_mul_f32(y2,q[1]);
 float yz=ssx3_native_original_mul_f32(z2,q[1]);
 float zz=ssx3_native_original_mul_f32(z2,q[2]);
 float xw=ssx3_native_original_mul_f32(x2,q[3]);
 float yw=ssx3_native_original_mul_f32(y2,q[3]);
 float zw=ssx3_native_original_mul_f32(z2,q[3]);
 m[12]=m[13]=m[14]=m[3]=m[7]=m[11]=0.0f;m[15]=1.0f;
 m[0]=ssx3_native_original_sub_sub_f32(1.0f,yy,zz);
 m[4]=ssx3_native_original_sub_f32(xy,zw);
 m[8]=ssx3_native_original_add_f32(yw,xz);
 m[1]=ssx3_native_original_add_f32(zw,xy);
 float one_minus_xx=ssx3_native_original_sub_f32(1.0f,xx);
 m[5]=ssx3_native_original_sub_f32(one_minus_xx,zz);
 m[9]=ssx3_native_original_sub_f32(yz,xw);
 m[2]=ssx3_native_original_sub_f32(xz,yw);
 m[6]=ssx3_native_original_add_f32(xw,yz);
 m[10]=ssx3_native_original_sub_f32(one_minus_xx,yy);
}

/* Source loads W,Z,Y,X through scalar F32 stores and retains the ADDPS
 * operand order and every intermediate fourth-row write. */
void ssx3_native_matrix_append_translation(float m[16],const float p[4])
{
 float value=ssx3_native_original_load_store_f32(p[3]);
 __m128 result=multiply(_mm_loadu_ps(m+12),_mm_set1_ps(value));
 _mm_storeu_ps(m+12,result);
 for(int i=2;i>=0;i--) {
  value=ssx3_native_original_load_store_f32(p[i]);
  __m128 term=multiply(_mm_loadu_ps(m+4*i),_mm_set1_ps(value));
  result=add(term,result);_mm_storeu_ps(m+12,result);
 }
}
