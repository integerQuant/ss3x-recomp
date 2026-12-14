#include "physics/routes/route_nearest.h"
#include "physics/routes/route_math.h"
#include "grid/motion/path.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <string.h>
#include <xmmintrin.h>
static float dot(__m128 a,__m128 b)
{__m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));}
static float distance(__m128 a,__m128 b)
{return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(dot(_mm_sub_ps(a,b),_mm_sub_ps(a,b)))));}
static float clamp(float v,float low,float high)
{enum ssx3_numeric_order o=ssx3_native_original_compare_f32(v,low);if(o==SSX3_NUM_LESS)return low;
 if(ssx3_native_original_compare_f32(v,high)==SSX3_NUM_GREATER)return high;return v;}
static float weighted(float x,float a,float y,float b)
{double p=ssx3_native_pc24_mul_pair_extended(x,a),q=ssx3_native_pc24_mul_pair_extended(y,b);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(p,q));}
static float evaluate(const float matrix[16],float t,__m128 center,float point[4])
{ssx3_player_curve_sample(matrix,t,point);return distance(_mm_loadu_ps(point),center);}
int ssx3_player_route_nearest(const struct ssx3_grid_path_node *n,const float low[4],
 const float high[4],const float center_value[4],const float refinement[4],const float half[4],const float zero[4],float *best,int *found,
 struct ssx3_player_ground_contact *out)
{
 if(!n||!n->owner||!low||!high||!center_value||!refinement||!half||!zero||!best||!found||!out)return EINVAL;
 for(unsigned i=0;i<3;i++){
  enum ssx3_numeric_order a=ssx3_native_original_compare_f32(n->box.minimum[i],high[i]);
  enum ssx3_numeric_order b=ssx3_native_original_compare_f32(low[i],n->box.maximum[i]);
  if(a==SSX3_NUM_GREATER||b==SSX3_NUM_GREATER)return 0;
 }
 int changed=0;int error=ssx3_player_curve_nearest(n->coefficients,center_value,refinement,half,best,found,out,&changed);
 if(!error&&changed){memcpy(out->auxiliary0,zero,16);memcpy(out->auxiliary1,zero,16);out->kind=2;out->surface_index=n->owner->metadata_high;out->object=NULL;out->path=n->owner;out->material_part=-1;out->segment=-1;}
 return error;
}

int ssx3_player_curve_nearest(const float matrix[16],const float center_value[4],
 const float refinement[4],const float half[4],float *best,int *found,
 struct ssx3_player_ground_contact *out,int *changed)
{
 if(!matrix||!center_value||!refinement||!half||!best||!found||!out||!changed)return EINVAL;
 *changed=0; __m128 center=_mm_loadu_ps(center_value);float sample[4],previous[4];
 float coarse=evaluate(matrix,0,center,previous);int selected=0;
 for(int i=1;i<5;i++){
  ssx3_player_curve_sample(matrix,(float)i*0.25f,sample);
  __m128 a=_mm_loadu_ps(previous),d=_mm_sub_ps(_mm_loadu_ps(sample),a);
  float numerator=dot(_mm_sub_ps(center,a),d),denominator=dot(d,d);
  float t=clamp(ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(numerator),denominator),0,1);
  float candidate=distance(center,_mm_add_ps(a,_mm_mul_ps(d,_mm_set1_ps(t))));
  if(ssx3_native_original_compare_f32(candidate,coarse)==SSX3_NUM_LESS){coarse=candidate;selected=i;}
  _mm_storeu_ps(previous,_mm_loadu_ps(sample));
 }
 static const float lower[5]={0,0,0,0.25f,0.25f};
 static const float upper[5]={0.75f,0.75f,1,1,1};
 const float phi=0x1.3c6ef4p-1f,inv=0x1.872218p-2f;
 float l=lower[selected],h=upper[selected];
 float width=ssx3_native_original_sub_f32(h,l);
 float x=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(width,inv),l);
 float y=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(width,phi),l);
 float point[4],scratch[4],fx=evaluate(matrix,x,center,scratch),fy=evaluate(matrix,y,center,scratch);
 ssx3_player_curve_sample(matrix,h,point);float last=y,last_distance=fy;
 for(int i=0;i<24;i++){
  float w=fabsf(ssx3_native_original_sub_f32(h,l));
  enum ssx3_numeric_order o=ssx3_native_original_compare_f32(w,0x1.0624dep-11f);
  if(o==SSX3_NUM_LESS||o==SSX3_NUM_EQUAL)break;
  o=ssx3_native_original_compare_f32(fy,fx);
  if(o==SSX3_NUM_LESS){l=x;x=y;y=weighted(y,phi,h,inv);fx=fy;fy=evaluate(matrix,y,center,point);last=y;last_distance=fy;}
  else{h=y;y=x;x=weighted(x,phi,l,inv);fy=fx;fx=evaluate(matrix,x,center,point);last=x;last_distance=fx;}
 }
 if(*found&&ssx3_native_original_compare_f32(last_distance,*best)!=SSX3_NUM_LESS)return 0;
 *found=1;*best=last_distance;
 _mm_storeu_ps(out->point,_mm_loadu_ps(point));
 float tangent[4];ssx3_player_curve_tangent(matrix,last,tangent);
 __m128 v=_mm_loadu_ps(tangent),sq=_mm_mul_ps(v,v);sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0x4e));
 __m128 r=_mm_rsqrt_ps(sq);__m128 unit=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(refinement),_mm_mul_ps(_mm_mul_ps(sq,r),r)),r),_mm_loadu_ps(half)),v);
 _mm_storeu_ps(out->normal,unit);out->route_parameter=last;*changed=1;
 return 0;
}
