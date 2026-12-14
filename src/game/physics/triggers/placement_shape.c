#include "physics/triggers/placement_shape.h"
#include "services/numeric/renderer_numeric.h"
#include "physics/world/world_sphere_triangle.h"
#include <stdint.h>
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_player_placement_shape_init(struct ssx3_player_placement_shape *o,
 const float start[4],const float end[4],float radius,int kind)
{
 if(!o||!start||!end)return EINVAL;
 /* Original 1F0CF0 compares z, y, then x separately with FCOMP. Its
  * unordered and equality branches select the end point. */
 o->flag14=o->flag15=0;o->kind=kind;o->radius=radius;
 memcpy(o->start,start,sizeof o->start);memcpy(o->original_start,start,sizeof o->original_start);
 __m128 a=_mm_loadu_ps(start),b=_mm_loadu_ps(end),d=_mm_sub_ps(b,a);
 _mm_storeu_ps(o->delta,d);_mm_storeu_ps(o->original_delta,d);
 for(int i=2;i>=0;i--){
  enum ssx3_numeric_order c=ssx3_native_original_compare_f32(start[i],end[i]);
  o->maximum[i]=c==SSX3_NUM_GREATER?start[i]:end[i];
 }
 o->maximum[3]=1.0f;
 for(int i=2;i>=0;i--){
  enum ssx3_numeric_order c=ssx3_native_original_compare_f32(start[i],end[i]);
  o->minimum[i]=c==SSX3_NUM_LESS?start[i]:end[i];
 }
 o->minimum[3]=1.0f;
 /* Original uses RCPPS plus one Newton refinement, then MULPS. */
 __m128 two=_mm_set1_ps(2.0f),r=_mm_rcp_ps(two);
 __m128 factor=_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(two,r),r));
 _mm_storeu_ps(o->center,_mm_mul_ps(_mm_add_ps(_mm_loadu_ps(o->minimum),_mm_loadu_ps(o->maximum)),factor));
 return 0;
}

static float dot4(__m128 a,__m128 b)
{
 __m128 p=_mm_mul_ps(a,b);p=_mm_add_ps(p,_mm_shuffle_ps(p,p,0xb1));
 return _mm_cvtss_f32(_mm_add_ps(p,_mm_shuffle_ps(p,p,0x4e)));
}
int ssx3_player_placement_triangle(const struct ssx3_player_placement_shape *o,
 const float a[4],const float b[4],const float c[4],const float normal[4],
 float point[4],float out_normal[4],float *fraction)
{
 __m128 n=_mm_loadu_ps(normal),start=_mm_loadu_ps(o->start),delta=_mm_loadu_ps(o->delta);
 float denominator=dot4(delta,n),magnitude;uint32_t bits;
 memcpy(&bits,&denominator,4);bits&=UINT32_C(0x7fffffff);memcpy(&magnitude,&bits,4);
 if(ssx3_native_original_compare_f32(magnitude,1.0e-10f)==SSX3_NUM_LESS)return 0;
 float numerator=dot4(_mm_sub_ps(_mm_loadu_ps(a),start),n);
 *fraction=ssx3_native_original_div_f32(numerator,denominator);
 if(ssx3_native_original_compare_f32(*fraction,0.0f)==SSX3_NUM_LESS||
    ssx3_native_original_compare_f32(*fraction,1.0f)==SSX3_NUM_GREATER)return 0;
 _mm_storeu_ps(point,_mm_add_ps(start,_mm_mul_ps(delta,_mm_set1_ps(*fraction))));
 memcpy(out_normal,normal,4*sizeof(float));
 return ssx3_world_triangle_contains(a,b,c,point);
}
int ssx3_player_placement_triangle_two_sided(const struct ssx3_player_placement_shape *o,
 const float a[4],const float b[4],const float c[4],const float normal[4],const float zero[4],
 float point[4],float out_normal[4],float *fraction)
{
 float facing=dot4(_mm_loadu_ps(o->delta),_mm_loadu_ps(normal));
 if(ssx3_native_original_compare_f32(facing,0.0f)==SSX3_NUM_LESS){
  float reversed[4];_mm_storeu_ps(reversed,_mm_sub_ps(_mm_loadu_ps(zero),_mm_loadu_ps(normal)));
  return ssx3_player_placement_triangle(o,a,b,c,reversed,point,out_normal,fraction);
 }
 return ssx3_player_placement_triangle(o,a,b,c,normal,point,out_normal,fraction);
}

int ssx3_player_placement_overlaps_box(const struct ssx3_player_placement_shape *o,const float lo[3],const float hi[3])
{
 float end[4];
 /*1F0FCE..1F0FF2 uses ADDPS before any FCOM branch, including all four
  * lanes and the fixed native SSE denormal/NaN behavior. */
 _mm_storeu_ps(end,_mm_add_ps(_mm_loadu_ps(o->start),_mm_loadu_ps(o->delta)));
 for(unsigned i=0;i<3;i++){
  if(ssx3_native_original_compare_f32(o->start[i],lo[i])==SSX3_NUM_LESS&&
     ssx3_native_original_compare_f32(end[i],lo[i])==SSX3_NUM_LESS)return 0;
  if(ssx3_native_original_compare_f32(hi[i],o->start[i])==SSX3_NUM_LESS&&
     ssx3_native_original_compare_f32(hi[i],end[i])==SSX3_NUM_LESS)return 0;
 }
 return 1;
}
int ssx3_player_placement_box(const struct ssx3_player_placement_shape *o,const float lo[3],const float hi[3],float point[2][4],float normal[2][4],float fraction[2])
{
 float entry=-1.0f,exit=2.0f;int near_face=-1,far_face=-1;
 for(unsigned i=0;i<3;i++){
  uint32_t bits;float magnitude;memcpy(&bits,&o->delta[i],4);bits&=0x7fffffff;memcpy(&magnitude,&bits,4);
  if(ssx3_native_original_compare_f32(magnitude,1.0e-10f)!=SSX3_NUM_GREATER)continue;
  float a=ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(lo[i],o->start[i]),o->delta[i]);
  float b=ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(hi[i],o->start[i]),o->delta[i]);
  int face=(int)i*2;if(ssx3_native_original_compare_f32(b,a)==SSX3_NUM_LESS){float t=a;a=b;b=t;face++;}
  if(ssx3_native_original_compare_f32(entry,a)==SSX3_NUM_LESS){entry=a;near_face=face;}
  if(ssx3_native_original_compare_f32(b,exit)==SSX3_NUM_LESS){exit=b;far_face=face^1;}
  if(ssx3_native_original_compare_f32(exit,entry)==SSX3_NUM_LESS||ssx3_native_original_compare_f32(exit,0.0f)==SSX3_NUM_LESS||ssx3_native_original_compare_f32(1.0f,entry)==SSX3_NUM_LESS)return 0;
 }
 int count=0;int face[2]={near_face,far_face};float value[2]={entry,exit};
 for(int i=0;i<2;i++){
  enum ssx3_numeric_order comparison=ssx3_native_original_compare_f32(value[i],i?1.0f:0.0f);
  if((i==0&&(comparison==SSX3_NUM_LESS||comparison==SSX3_NUM_UNORDERED))||
     (i==1&&comparison!=SSX3_NUM_LESS))continue;
  if(face[i]<0)continue;
  fraction[count]=value[i];memset(normal[count],0,sizeof normal[count]);normal[count][face[i]/2]=(face[i]&1)?1.0f:-1.0f;
  _mm_storeu_ps(point[count],_mm_add_ps(_mm_loadu_ps(o->start),_mm_mul_ps(_mm_loadu_ps(o->delta),_mm_set1_ps(value[i]))));count++;
 }
 return count;
}

/* 1E9BE0: inverse of the 3x3 matrix, with each x87 PC24 operation and
 * original F32 spills. The source does not guard a singular determinant. */
static float difference_products(float a,float b,float c,float d)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(
 ssx3_native_pc24_mul_pair_extended(a,b),ssx3_native_pc24_mul_pair_extended(c,d)));}
static void invert3(float m[9])
{
 float r[9]={
  difference_products(m[4],m[8],m[7],m[5]),
  difference_products(m[7],m[2],m[1],m[8]),
  difference_products(m[1],m[5],m[2],m[4]),
  difference_products(m[6],m[5],m[3],m[8]),
  difference_products(m[0],m[8],m[6],m[2]),
  difference_products(m[3],m[2],m[0],m[5]),
  difference_products(m[7],m[3],m[6],m[4]),
  difference_products(m[6],m[1],m[7],m[0]),
  difference_products(m[4],m[0],m[3],m[1])};
 double sum=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(r[2],m[6]),ssx3_native_pc24_mul_pair_extended(r[1],m[3]));
 sum=ssx3_native_pc24_add_registers(sum,ssx3_native_pc24_mul_pair_extended(r[0],m[0]));
 float determinant=ssx3_native_pc24_store_extended(sum);
 float reciprocal=ssx3_native_original_div_f32(1.0f,determinant);
 for(unsigned i=0;i<9;i++)m[i]=ssx3_native_original_mul_f32(reciprocal,r[i]);
}
static float cubic_dot(const float projected[4][4],unsigned axis,const float basis[4],int basis_first)
{
 float column[4]={projected[0][axis],projected[1][axis],projected[2][axis],projected[3][axis]};
 return basis_first?dot4(_mm_loadu_ps(basis),_mm_loadu_ps(column)):dot4(_mm_loadu_ps(column),_mm_loadu_ps(basis));
}
/* Native equivalent of the exact 1D580 projections and SSE dot reductions in
 * 1F17B0. Powers and derivative coefficients use its F32 store points. */
static void surface_values(const float coefficients[4][4][4],float u,float v,float point[4],float du[3],float dv[3])
{
 float u2=ssx3_native_original_mul_f32(u,u),v2=ssx3_native_original_mul_f32(v,v);
 float ub[4]={ssx3_native_original_mul_f32(u2,u),u2,u,1.0f};
 float vb[4]={ssx3_native_original_mul_f32(v2,v),v2,v,1.0f};
 float ud[4]={ssx3_native_original_mul_f32(u2,3.0f),ssx3_native_original_add_f32(u,u),1.0f,0.0f};
 float vd[4]={ssx3_native_original_mul_f32(v2,3.0f),ssx3_native_original_add_f32(v,v),1.0f,0.0f};
 float projected[4][4],derivative[4][4];
 for(unsigned k=0;k<4;k++)ssx3_native_project_vector(projected[k],ub,&coefficients[k][0][0]);
 for(unsigned k=0;k<3;k++){point[k]=cubic_dot(projected,k,vb,0);dv[k]=cubic_dot(projected,k,vd,1);}
 point[3]=1.0f;
 for(unsigned k=0;k<4;k++)ssx3_native_project_vector(derivative[k],ud,&coefficients[k][0][0]);
 for(unsigned k=0;k<3;k++)du[k]=cubic_dot(derivative,k,vb,1);
}
static float solve_component(const float inverse[9],unsigned column,const float residual[4])
{
 double sum=ssx3_native_pc24_add_registers(
  ssx3_native_pc24_mul_pair_extended(inverse[column],residual[0]),
  ssx3_native_pc24_mul_pair_extended(inverse[6+column],residual[2]));
 sum=ssx3_native_pc24_add_registers(sum,ssx3_native_pc24_mul_pair_extended(inverse[3+column],residual[1]));
 return ssx3_native_pc24_store_extended(sum);
}
void ssx3_player_placement_refine(const struct ssx3_player_placement_shape *shape,
 const float coefficients[4][4][4],float *u,float *v,float point[4],float normal[4])
{
 float surface[4],du[3],dv[3];surface_values(coefficients,*u,*v,surface,du,dv);
 for(unsigned iteration=0;iteration<4;iteration++){
  float matrix[9]={du[0],du[1],du[2],dv[0],dv[1],dv[2],
   ssx3_native_original_negate_f32(shape->delta[0]),ssx3_native_original_negate_f32(shape->delta[1]),ssx3_native_original_negate_f32(shape->delta[2])};
  float residual[4];_mm_storeu_ps(residual,_mm_sub_ps(_mm_loadu_ps(shape->start),_mm_loadu_ps(surface)));
  invert3(matrix);
  float delta_u=solve_component(matrix,0,residual),delta_v=solve_component(matrix,1,residual);
  *u=ssx3_native_original_add_f32(*u,delta_u);*v=ssx3_native_original_add_f32(*v,delta_v);
  enum ssx3_numeric_order a=ssx3_native_original_compare_f32(*u,0.0f),b=ssx3_native_original_compare_f32(*u,1.0f);
  enum ssx3_numeric_order c=ssx3_native_original_compare_f32(*v,0.0f),d=ssx3_native_original_compare_f32(*v,1.0f);
  if(a==SSX3_NUM_LESS||b==SSX3_NUM_GREATER||c==SSX3_NUM_LESS||d==SSX3_NUM_GREATER)return;
  surface_values(coefficients,*u,*v,surface,du,dv);
 }
 memcpy(point,surface,4*sizeof(float));
 __m128 a=_mm_set_ps(0.0f,dv[2],dv[1],dv[0]),b=_mm_set_ps(0.0f,du[2],du[1],du[0]);
 __m128 bc=_mm_shuffle_ps(b,b,0xc9),first=_mm_mul_ps(a,bc);
 __m128 cross=_mm_sub_ps(_mm_shuffle_ps(first,first,0xc9),_mm_mul_ps(_mm_shuffle_ps(a,a,0xd2),bc));
 __m128 square=_mm_mul_ps(cross,cross);square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 __m128 reciprocal=_mm_rsqrt_ps(square),refined=_mm_mul_ps(square,reciprocal);
 refined=_mm_mul_ps(refined,reciprocal);refined=_mm_sub_ps(_mm_set1_ps(3.0f),refined);
 refined=_mm_mul_ps(refined,reciprocal);refined=_mm_mul_ps(refined,_mm_set1_ps(0.5f));
 _mm_storeu_ps(normal,_mm_mul_ps(refined,cross));
}
