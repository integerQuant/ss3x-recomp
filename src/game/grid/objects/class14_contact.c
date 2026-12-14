#include "grid/objects/class14_owner.h"
#include "grid/objects/object.h"
#include "physics/ground/ground_contact.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <xmmintrin.h>
static __m128 cross(__m128 p,__m128 q)
{
 __m128 t=_mm_mul_ps(p,_mm_shuffle_ps(q,q,0xc9));
 return _mm_sub_ps(_mm_shuffle_ps(t,t,0xc9),_mm_mul_ps(_mm_shuffle_ps(q,q,0xc9),_mm_shuffle_ps(p,p,0xd2)));
}
static float dot(__m128 a,__m128 b)
{
 __m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));return _mm_cvtss_f32(v);
}
static void axes(const struct ssx3_grid_class14_actor *a,const float root[16],float z[4],float y[4])
{
 ssx3_native_project_vector(z,a->render->unit_axes[2],root);
 ssx3_native_project_vector(y,a->render->unit_axes[1],root);
}
/* 1DDD60 after the real no-controller 1DC0E0 path. */
int ssx3_grid_class14_surface_velocity(struct ssx3_grid_class14_actor *a,const float root[16],struct ssx3_player_ground_contact *c)
{
 if(!a||!a->object||!a->render||!root||!c)return EINVAL;
 if(a->retiring)return EBUSY;
 float z[4],y[4];axes(a,root,z,y);__m128 origin=_mm_loadu_ps(root+12);
 __m128 delta=_mm_sub_ps(_mm_loadu_ps(c->point),origin);
 float v0=ssx3_native_pc24_store_extended(ssx3_native_pc24_load_extended(a->motion.velocity_58));
 float v1=ssx3_native_pc24_store_extended(ssx3_native_pc24_load_extended(a->motion.velocity_68));
 __m128 angular=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(z),_mm_set1_ps(v0)),_mm_mul_ps(_mm_loadu_ps(y),_mm_set1_ps(v1)));
 __m128 linear=_mm_add_ps(_mm_set_ps(0,a->motion.velocity_44,0,0),cross(delta,angular));
 _mm_storeu_ps(c->auxiliary0,_mm_add_ps(_mm_loadu_ps(c->auxiliary0),linear));
 _mm_storeu_ps(c->auxiliary1,_mm_add_ps(_mm_loadu_ps(c->auxiliary1),angular));return 0;
}
/* 1DDC50: impulse and actual contact point/normal, all four SSE lanes. */
int ssx3_grid_class14_contact(struct ssx3_grid_class14_actor *a,const float root[16],const struct ssx3_player_ground_contact *c,const float impulse[4])
{
 if(!a||!a->object||!a->render||!root||!c||!impulse)return EINVAL;
 if(a->retiring)return EBUSY;
 float z[4],y[4];axes(a,root,z,y);__m128 force=_mm_loadu_ps(impulse),normal=_mm_loadu_ps(c->normal);
 __m128 delta=_mm_sub_ps(_mm_loadu_ps(c->point),_mm_loadu_ps(root+12));
 float d=dot(force,normal);a->motion.force_40=ssx3_native_original_add_f32(d,a->motion.force_40);
 __m128 torque=cross(force,delta);
 d=dot(torque,_mm_loadu_ps(z));a->motion.torque_5c=ssx3_native_original_add_f32(d,a->motion.torque_5c);
 d=dot(torque,_mm_loadu_ps(y));a->motion.torque_6c=ssx3_native_original_add_f32(d,a->motion.torque_6c);return 0;
}
