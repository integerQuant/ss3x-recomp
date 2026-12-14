#include "grid/world/view_frustum.h"
#include "gameplay/views/view.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

/* 201D10 and 201D30: Source spills each minor and each accumulator to F32. */
static float minor2(float a,float b,float c,float d)
{
 double first=ssx3_native_pc24_mul_pair_extended(a,d);
 double second=ssx3_native_pc24_mul_pair_extended(b,c);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(first,second));
}
static float minor3(const float v[9])
{
 float m=minor2(v[4],v[5],v[7],v[8]);
 float first=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(m,v[0]));
 m=minor2(v[1],v[2],v[7],v[8]);
 double second=ssx3_native_pc24_mul_pair_extended(m,v[3]);
 float middle=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(second,first));
 m=minor2(v[1],v[2],v[4],v[5]);
 double third=ssx3_native_pc24_mul_pair_extended(m,v[6]);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(third,middle));
}
static float cofactor(const float m[16],unsigned row,unsigned col)
{
 float v[9];unsigned i=0;
 for(unsigned c=0;c<4;c++)if(c!=col)for(unsigned r=0;r<4;r++)if(r!=row)v[i++]=m[4*r+c];
 return minor3(v);
}
static __m128 multiply(__m128 a,__m128 b){__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 add(__m128 a,__m128 b){__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 sub(__m128 a,__m128 b){__asm__ volatile("subps %1,%0":"+x"(a):"x"(b));return a;}
/* 201D90, 201EC0, 201C70: do not replace RCPPS refinement with division. */
static void inverse(float m[16])
{
 float old[16],adj[16];memcpy(old,m,sizeof old);
 float c0=cofactor(old,0,0),c1=cofactor(old,0,1),c2=cofactor(old,0,2),c3=cofactor(old,0,3);
 float t=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(c0,old[0]));
 double term=ssx3_native_pc24_mul_pair_extended(c1,old[1]);
 t=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(term,t));
 term=ssx3_native_pc24_mul_pair_extended(c2,old[2]);
 t=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(term,t));
 term=ssx3_native_pc24_mul_pair_extended(c3,old[3]);
 float determinant=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(term,t));
 for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++){
  float v=cofactor(old,row,col);if((row+col)&1)v=ssx3_native_original_negate_f32(v);
  adj[4*col+row]=v;
 }
 determinant=ssx3_native_original_load_store_f32(determinant);
 __m128 x=_mm_set1_ps(determinant),estimate=_mm_rcp_ps(x);
 __m128 product=multiply(multiply(x,estimate),estimate);
 __m128 scale=sub(add(estimate,estimate),product);
 for(unsigned i=0;i<4;i++)_mm_storeu_ps(m+4*i,multiply(_mm_loadu_ps(adj+4*i),scale));
}
static void include(float lo[4],float hi[4],__m128 value)
{
 float p[4];_mm_storeu_ps(p,value);
 for(unsigned i=0;i<3;i++){
  if(ssx3_native_original_compare_f32(lo[i],p[i])==SSX3_NUM_GREATER)lo[i]=p[i];
  if(ssx3_native_original_compare_f32(hi[i],p[i])==SSX3_NUM_LESS)hi[i]=p[i];
 }
}
int ssx3_grid_view_frustum_bounds(const struct ssx3_renderer *r,const struct ssx3_game_view *view,float lo[4],float hi[4])
{
 if(!r||!view||!view->constructed||!view->frame_ready||!r->camera_matrix||!lo||!hi)return EINVAL;
 return ssx3_grid_frustum_bounds(r->first_transform,r->camera_matrix,view->camera.projection,lo,hi);
}
int ssx3_grid_frustum_bounds(const float projection[16],const float view[16],const float depths[3],float lo[4],float hi[4])
{
 if(!projection||!view||!depths||!lo||!hi)return EINVAL;
 float m[16];memcpy(m,projection,sizeof m);ssx3_native_matrix_multiply(m,view);inverse(m);
 __m128 a=_mm_loadu_ps(m),b=_mm_loadu_ps(m+4),z=_mm_loadu_ps(m+8),w=_mm_loadu_ps(m+12);
 __m128 near=_mm_set1_ps(ssx3_native_original_load_store_f32(depths[1]));
 __m128 far=_mm_set1_ps(ssx3_native_original_load_store_f32(depths[2]));
 __m128 wa=add(w,a),v=multiply(add(wa,b),near);float seed[4];_mm_storeu_ps(seed,v);
 memcpy(lo,seed,3*sizeof(float));memcpy(hi,seed,3*sizeof(float));lo[3]=hi[3]=1.0f;
 include(lo,hi,multiply(sub(wa,b),near));
 __m128 wm=sub(w,a);include(lo,hi,multiply(add(wm,b),near));include(lo,hi,multiply(sub(wm,b),near));
 __m128 wz=add(w,z),minus=sub(wz,a),plus=add(wz,a);
 include(lo,hi,multiply(sub(minus,b),far));include(lo,hi,multiply(add(minus,b),far));
 include(lo,hi,multiply(sub(plus,b),far));include(lo,hi,multiply(add(plus,b),far));return 0;
}
