#include "physics/ground/ground_probe.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <xmmintrin.h>

static float dot4(__m128 a,__m128 b)
{
 __m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));
}
static float length4(__m128 v)
{
 __m128 s=_mm_mul_ps(v,v);s=_mm_add_ps(s,_mm_shuffle_ps(s,s,0xb1));
 s=_mm_add_ps(s,_mm_shuffle_ps(s,s,0x4e));return _mm_cvtss_f32(_mm_sqrt_ps(s));
}
/* 1DBC0 first axis; each x87 operation observes the common PC24 policy. */
static __m128 first_axis(const float q[4])
{
 double yy=ssx3_native_pc24_mul_pair_extended(q[1],q[1]);
 double zz=ssx3_native_pc24_mul_pair_extended(q[2],q[2]);
 double sum=ssx3_native_pc24_add_registers(yy,zz);
 float a=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_add_registers(sum,sum),1));
 double wz=ssx3_native_pc24_mul_pair_extended(q[3],q[2]);
 double xy=ssx3_native_pc24_mul_pair_extended(q[1],q[0]);
 sum=ssx3_native_pc24_add_registers(wz,xy);
 float b=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(sum,sum));
 double xz=ssx3_native_pc24_mul_pair_extended(q[0],q[2]);
 double yw=ssx3_native_pc24_mul_pair_extended(q[1],q[3]);
 sum=ssx3_native_pc24_sub_registers(xz,yw);
 float c=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(sum,sum));
 return _mm_set_ps(0,c,b,a);
}
int ssx3_player_ground_validate(const struct ssx3_player_nearby_query *nearby,
 const struct ssx3_render_world *world,const float pose[8],const float translation[4],float blend,int stance,
 const struct ssx3_player_ground_contact *contact,int *accepted)
{
 if(!nearby||!world||!pose||!translation||!contact||!accepted)return EINVAL;
 __m128 axis=first_axis(pose+4),center=_mm_add_ps(_mm_loadu_ps(pose),_mm_loadu_ps(translation));
 float inverse=ssx3_native_original_sub_f32(1,blend);
 double first=ssx3_native_pc24_mul_pair_extended(inverse,30.0f);
 double second=ssx3_native_pc24_mul_pair_extended(blend,50.0f);
 float radius=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(first,second));
 first=ssx3_native_pc24_mul_pair_extended(inverse,stance?50.0f:100.0f);
 second=ssx3_native_pc24_mul_pair_extended(blend,170.0f);
 float reach=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(first,second));
 float low=ssx3_native_original_sub_f32(radius,reach),high=ssx3_native_original_sub_f32(reach,radius);
 __m128 point=_mm_loadu_ps(contact->point),normal=_mm_loadu_ps(contact->normal);
 float projection=dot4(axis,_mm_sub_ps(point,center));
 enum ssx3_numeric_order o=ssx3_native_original_compare_f32(projection,low);
 if(o==SSX3_NUM_LESS)projection=low;
 else if(ssx3_native_original_compare_f32(projection,high)==SSX3_NUM_GREATER)projection=high;
 float distance=length4(_mm_sub_ps(_mm_add_ps(center,_mm_mul_ps(axis,_mm_set1_ps(projection))),point));
 o=ssx3_native_original_compare_f32(distance,radius);
 if(o==SSX3_NUM_LESS||o==SSX3_NUM_EQUAL){*accepted=1;return 0;}
 float alignment=dot4(normal,axis);
 float denominator=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_mul_pair_extended(alignment,alignment),1.0f));
 o=ssx3_native_original_compare_f32(denominator,0x1.0624dep-10f);
 if(o==SSX3_NUM_LESS){*accepted=0;return 0;}
 __m128 divisor=_mm_set1_ps(denominator),r=_mm_rcp_ps(divisor);
 r=_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(divisor,r),r));
 __m128 direction=_mm_sub_ps(_mm_mul_ps(normal,_mm_set1_ps(alignment)),axis);
 float along=dot4(_mm_mul_ps(_mm_sub_ps(center,point),r),direction);
 o=ssx3_native_original_compare_f32(along,low);
 if(o==SSX3_NUM_LESS)along=low;
 else if(ssx3_native_original_compare_f32(along,high)==SSX3_NUM_GREATER)along=high;
 float query[4];_mm_storeu_ps(query,_mm_add_ps(center,_mm_mul_ps(axis,_mm_set1_ps(along))));
 struct ssx3_player_ground_contact other;int found=0;
 int error=ssx3_player_nearby_nearest_ground(nearby,world,query,300.0f,1,&other,&found);
 if(error)return error;
 if(!found){*accepted=0;return 0;}
 o=ssx3_native_original_compare_f32(length4(_mm_sub_ps(_mm_loadu_ps(query),_mm_loadu_ps(other.point))),radius);
 *accepted=found&&(o==SSX3_NUM_LESS||o==SSX3_NUM_EQUAL);
 return 0;
}
