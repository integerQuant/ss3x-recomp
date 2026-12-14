#include "physics/world/world_sphere_triangle.h"
#include "services/numeric/renderer_numeric.h"
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
static __m128 cross(__m128 a,__m128 b)
{
 __m128 x=_mm_mul_ps(a,_mm_shuffle_ps(b,b,0xc9));
 __m128 y=_mm_mul_ps(_mm_shuffle_ps(a,a,0xd2),_mm_shuffle_ps(b,b,0xc9));
 return _mm_sub_ps(_mm_shuffle_ps(x,x,0xc9),y);
}
static float dot(__m128 a,__m128 b)
{
 __m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));
}
/* 1FAA10; its fifth epsilon argument is unused by the original function. */
static int inside(__m128 va,__m128 vb,__m128 vc,__m128 point)
{
 __m128 e1=_mm_sub_ps(vb,va),e2=_mm_sub_ps(vc,va),n=cross(e1,e2),p=cross(n,e2),delta=_mm_sub_ps(point,va);
 float det=dot(e1,p);if(det>-1.000000013351432e-10f&&det<1.000000013351432e-10f)return 0;
 float inv=ssx3_native_original_div_f32(1.0f,det);
 float u=ssx3_native_original_mul_f32(dot(delta,p),inv);
 if(ssx3_native_original_compare_f32(u,0.0f)==SSX3_NUM_LESS||ssx3_native_original_compare_f32(u,1.0f)==SSX3_NUM_GREATER)return 0;
 float v=ssx3_native_original_mul_f32(dot(n,cross(delta,e1)),inv);
 return ssx3_native_original_compare_f32(v,0.0f)!=SSX3_NUM_LESS&&ssx3_native_pc24_compare_registers(
  ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(v),ssx3_native_pc24_load_extended(u)),ssx3_native_pc24_load_extended(1.0f))!=SSX3_NUM_GREATER;
}
int ssx3_world_triangle_contains(const float a[4],const float b[4],const float c[4],const float point[4])
{return inside(_mm_loadu_ps(a),_mm_loadu_ps(b),_mm_loadu_ps(c),_mm_loadu_ps(point));}
/* 1F2F30, using the same accepted native segment math as the tree actor. */
static int segment(__m128 from,float length_squared,__m128 edge,float radius_squared)
{
 float length=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(dot(edge,edge))));
 float along=ssx3_native_original_div_f32(dot(from,edge),length);
 if(ssx3_native_original_compare_f32(along,0.0f)==SSX3_NUM_LESS)return 0;
 float d=ssx3_native_original_sub_f32(length_squared,ssx3_native_original_mul_f32(along,along));
 if(ssx3_native_original_compare_f32(d,radius_squared)==SSX3_NUM_GREATER)return 0;
 float root=ssx3_native_original_sqrt_f32(ssx3_native_original_sub_f32(radius_squared,d));
 return ssx3_native_original_sub_compare(along,root,length)!=SSX3_NUM_GREATER;
}
/* 1F3000: face first, then vertex and all three segment tests. */
static int contact(__m128 a,__m128 b,__m128 c,__m128 center,float radius,__m128 projected)
{
 if(inside(a,b,c,projected))return 1;
 float rr=ssx3_native_original_mul_f32(radius,radius);
 __m128 d=_mm_sub_ps(center,a);float d2=dot(d,d);
 if(ssx3_native_original_compare_f32(d2,rr)==SSX3_NUM_LESS)return 1;
 if(segment(d,d2,_mm_sub_ps(b,a),rr)||segment(d,d2,_mm_sub_ps(c,a),rr))return 1;
 d=_mm_sub_ps(center,b);d2=dot(d,d);return segment(d,d2,_mm_sub_ps(c,b),rr);
}
static float magnitude(float f){uint32_t u;memcpy(&u,&f,4);u&=UINT32_C(0x7fffffff);memcpy(&f,&u,4);return f;}
static int sphere_triangle(const struct ssx3_player_collision_body *body,const float av[4],const float bv[4],const float cv[4],const float nv[4],const float zero[4],int two_sided,float correction[4],float point[4])
{
 if(!body||!body->configured||!av||!bv||!cv||!nv||!correction||!point)return 0;
 __m128 a=_mm_loadu_ps(av),b=_mm_loadu_ps(bv),c=_mm_loadu_ps(cv),n=_mm_loadu_ps(nv),center=_mm_loadu_ps(body->root.center);
 float distance=dot(n,_mm_sub_ps(center,a));
 if(ssx3_native_original_compare_f32(magnitude(distance),body->root.radius)==SSX3_NUM_GREATER)return 0;
 if(two_sided&&ssx3_native_original_compare_f32(distance,0.0f)==SSX3_NUM_LESS){
  n=_mm_sub_ps(_mm_loadu_ps(zero),n);distance=ssx3_native_original_negate_f32(distance);
 }
 __m128 projected=_mm_sub_ps(center,_mm_mul_ps(n,_mm_set1_ps(distance)));
 if(!contact(a,b,c,center,body->root.radius,projected))return 0;
 uint32_t mask=body->selection_mask;
 if(!mask){float depth=ssx3_native_original_sub_f32(body->root.radius,distance);
  _mm_storeu_ps(correction,_mm_mul_ps(n,_mm_set1_ps(depth)));_mm_storeu_ps(point,projected);return 1;}
 int hit=0;float best=1.0e10f;
 for(int32_t i=0;i<body->count;i++)if(mask&(UINT32_C(1)<<((uint32_t)i&31u))){
  const struct ssx3_grid_collision_sphere *s=&body->parts[i];center=_mm_loadu_ps(s->center);distance=dot(n,_mm_sub_ps(center,a));
  if(ssx3_native_original_compare_f32(two_sided?distance:magnitude(distance),s->radius)!=SSX3_NUM_LESS||
     ssx3_native_original_compare_f32(distance,best)!=SSX3_NUM_LESS)continue;
  projected=_mm_sub_ps(center,_mm_mul_ps(n,_mm_set1_ps(distance)));
  if(!contact(a,b,c,center,s->radius,projected))continue;
  float depth=ssx3_native_original_sub_f32(s->radius,distance);
  _mm_storeu_ps(correction,_mm_mul_ps(n,_mm_set1_ps(depth)));_mm_storeu_ps(point,projected);best=distance;hit=1;
 }
 return hit;
}
int ssx3_world_sphere_triangle(const struct ssx3_player_collision_body *body,const float a[4],const float b[4],const float c[4],const float normal[4],float correction[4],float point[4])
{return sphere_triangle(body,a,b,c,normal,NULL,0,correction,point);}
void ssx3_world_contact_normalize(const float correction[4],float direction[4],float *distance)
{
 __m128 v=_mm_loadu_ps(correction),s=_mm_mul_ps(v,v);
 s=_mm_add_ps(s,_mm_shuffle_ps(s,s,0xb1));s=_mm_add_ps(s,_mm_shuffle_ps(s,s,0x4e));
 __m128 length=_mm_sqrt_ps(s);*distance=_mm_cvtss_f32(length);
 __m128 inv=_mm_rcp_ps(length),fix=_mm_mul_ps(_mm_mul_ps(length,inv),inv);
 _mm_storeu_ps(direction,_mm_mul_ps(v,_mm_sub_ps(_mm_add_ps(inv,inv),fix)));
}
/* 1F7210, the mode-zero query callback: retain the actual correction length
 * and normalized four-lane direction, including source zero/NaN behavior. */
int ssx3_world_sphere_triangle_contact(const struct ssx3_player_collision_body *body,const float a[4],const float b[4],const float c[4],const float normal[4],float point[4],float direction[4],float *distance)
{
 if(!direction||!distance)return 0;
 float correction[4];if(!ssx3_world_sphere_triangle(body,a,b,c,normal,correction,point))return 0;
 ssx3_world_contact_normalize(correction,direction,distance);return 1;
}
int ssx3_world_sphere_triangle_two_sided(const struct ssx3_player_collision_body *body,
 const float a[4],const float b[4],const float c[4],const float normal[4],const float zero[4],
 float point[4],float direction[4],float *distance)
{
 float correction[4];if(!zero||!direction||!distance||!sphere_triangle(body,a,b,c,normal,zero,1,correction,point))return 0;
 ssx3_world_contact_normalize(correction,direction,distance);return 1;
}
