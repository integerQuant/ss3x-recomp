#include "grid/objects/class5_owner.h"
#include "grid/objects/object.h"
#include "physics/ground/ground_contact.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/matrix_math.h"
#include "rendering/renderer/owner.h"
#include <errno.h>
#include <xmmintrin.h>
static __m128 dot(__m128 a,__m128 b)
{__m128 x=_mm_mul_ps(a,b);x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));return _mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));}
static int admit(struct ssx3_grid_class5_actor *a,const struct ssx3_player_ground_contact *c,size_t *index)
{
 if(!a||!c||!index||!a->object||!a->render)return EINVAL;if(a->retiring)return EBUSY;if(a->failure)return a->failure;
 if(c->segment<0)return 0;*index=(size_t)c->segment/2;
 return *index<(size_t)a->segments.count&&c->segment<(int32_t)a->geometry.triangles?0:ERANGE;
}
/* 1E1A10: selected triangle/2 chooses the actual segment. */
int ssx3_grid_class5_velocity(struct ssx3_grid_class5_actor *a,struct ssx3_player_ground_contact *c)
{
 size_t i=0;int e=admit(a,c,&i);if(e||c->segment<0)return e;
 const float *root=a->object->draw.lighting_subject.transform;struct ssx3_grid_deform_segment *n=&a->segments.nodes[i];
 float local[4],angular[4],point[4],linear[4];
 _mm_storeu_ps(local,_mm_mul_ps(_mm_loadu_ps(a->render->unit_axes[0]),_mm_set1_ps(n->angular_velocity)));
 ssx3_native_project_vector(angular,local,root);ssx3_native_project_vector(point,n->position,root);
 __m128 d=_mm_sub_ps(_mm_loadu_ps(c->point),_mm_loadu_ps(point)),v=_mm_loadu_ps(angular);
 __m128 cross=_mm_sub_ps(_mm_mul_ps(_mm_shuffle_ps(d,d,0xc9),_mm_shuffle_ps(v,v,0xd2)),
                         _mm_mul_ps(_mm_shuffle_ps(d,d,0xd2),_mm_shuffle_ps(v,v,0xc9)));
 ssx3_native_project_vector(linear,n->velocity,root);
 _mm_storeu_ps(c->auxiliary0,_mm_add_ps(_mm_loadu_ps(c->auxiliary0),_mm_add_ps(_mm_loadu_ps(linear),cross)));
 _mm_storeu_ps(c->auxiliary1,_mm_add_ps(_mm_loadu_ps(c->auxiliary1),v));return 0;
}
/* 1E18A0: preserve the real projected edge/plane, inverse-force and torque. */
int ssx3_grid_class5_force(struct ssx3_grid_class5_actor *a,const struct ssx3_player_ground_contact *c,const float impulse[4])
{
 size_t i=0;int e=admit(a,c,&i);if(e||c->segment<0)return e;if(!impulse)return EINVAL;
 const float *root=a->object->draw.lighting_subject.transform;struct ssx3_grid_deform_segment *n=&a->segments.nodes[i];
 __m128 edge=_mm_loadu_ps(a->edge30),square=dot(edge,edge),inv=_mm_rsqrt_ps(square);
 edge=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(a->render->normalization_refinement),
  _mm_mul_ps(_mm_mul_ps(square,inv),inv)),inv),_mm_loadu_ps(a->render->normalization_half)),edge);
 float local[4],axis[4],normal[4],delta[4],adjusted[4];_mm_storeu_ps(local,edge);
 ssx3_native_project_vector(axis,local,root);ssx3_native_project_vector(normal,a->geometry.planes[c->segment],root);
 _mm_storeu_ps(delta,_mm_sub_ps(_mm_loadu_ps(c->point),_mm_loadu_ps(root+12)));
 float lever=_mm_cvtss_f32(dot(_mm_loadu_ps(delta),_mm_loadu_ps(normal)));
 _mm_storeu_ps(adjusted,_mm_sub_ps(_mm_loadu_ps(impulse),_mm_mul_ps(_mm_loadu_ps(root+12),_mm_set1_ps(impulse[3]))));
 float inverse[4];for(unsigned k=0;k<3;k++)inverse[k]=ssx3_native_original_dot3_zyx(adjusted,root+4*k);inverse[3]=impulse[3];
 _mm_storeu_ps(n->force,_mm_add_ps(_mm_loadu_ps(n->force),_mm_mul_ps(_mm_loadu_ps(inverse),_mm_set1_ps(a->segments.value[4]))));
 float torque=_mm_cvtss_f32(dot(_mm_loadu_ps(axis),_mm_loadu_ps(impulse)));
 double t=ssx3_native_pc24_mul_pair_extended(torque,a->segments.value[5]);t=ssx3_native_pc24_mul_extended(t,lever);
 n->value_40=ssx3_native_pc24_add_store(t,n->value_40);return 0;
}
