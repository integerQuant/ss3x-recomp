#include "grid/objects/class15_velocity.h"
#include "grid/objects/class15_owner.h"
#include "grid/objects/object.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "physics/ground/ground_contact.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static __m128 cross(__m128 p,__m128 q)
{
 __m128 t=_mm_mul_ps(p,_mm_shuffle_ps(q,q,0xc9));
 return _mm_sub_ps(_mm_shuffle_ps(t,t,0xc9),_mm_mul_ps(_mm_shuffle_ps(q,q,0xc9),_mm_shuffle_ps(p,p,0xd2)));
}
static __m128 sum(__m128 v)
{
 v=_mm_mul_ps(v,v);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 return _mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
}
int ssx3_grid_class15_surface_velocity(const struct ssx3_grid_class15_actor *a,struct ssx3_player_ground_contact *c)
{
 if(!a||!a->object||!a->object->model||!a->render||!c)return EINVAL;
 const struct ssx3_grid_object *o=a->object;const struct ssx3_render_world *render=a->render;
 float magnitude=a->magnitude;
 if(c->material_part<0)return 0;
 const struct ssx3_patch_model *m=&o->model->model;int32_t index=c->material_part;
 if(index>=m->part_count||(size_t)index>=m->part_capacity||index>=40||!m->parts||!m->parts[index].transform)return ERANGE;
 uint8_t flag;
 if(index<8)flag=a->flags[index];
 else if(index<24)return ENOTSUP; /* Source reads uninitialized +24..+33. */
 else {unsigned offset=(unsigned)index-24;uint32_t bits;
  float value=offset<8?a->step[offset/4]:a->angle[(offset-8)/4];
  memcpy(&bits,&value,sizeof bits);flag=(uint8_t)(bits>>((offset%4)*8));}
 float matrix[16];memcpy(matrix,m->parts[index].transform,sizeof matrix);size_t remaining=m->part_capacity;
 while((index=m->parts[index].parent)!=-1){
  if(index<0||index>=m->part_count||(size_t)index>=m->part_capacity||!remaining--||!m->parts[index].transform)return ERANGE;
  float parent[16];memcpy(parent,m->parts[index].transform,sizeof parent);ssx3_native_matrix_multiply(parent,matrix);memcpy(matrix,parent,sizeof matrix);
 }
 float world[16];memcpy(world,o->draw.lighting_subject.transform,sizeof world);ssx3_native_matrix_multiply(world,matrix);memcpy(matrix,world,sizeof world);
 __m128 normal=_mm_loadu_ps(c->normal),aux=_mm_loadu_ps(c->auxiliary0);
 if(flag){
  __m128 delta=_mm_sub_ps(_mm_loadu_ps(c->point),_mm_loadu_ps(matrix+12));
  float distance=_mm_cvtss_f32(_mm_sqrt_ps(sum(delta)));
  float scale=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(magnitude),distance));
  __m128 angular=_mm_mul_ps(normal,_mm_set1_ps(scale));
  _mm_storeu_ps(c->auxiliary0,_mm_add_ps(aux,cross(delta,angular)));
  _mm_storeu_ps(c->auxiliary1,_mm_add_ps(_mm_loadu_ps(c->auxiliary1),angular));
 }else{
  float projected[4];ssx3_native_project_vector(projected,render->unit_axes[1],matrix);
  __m128 axis=_mm_loadu_ps(projected),sq=sum(axis),r=_mm_rsqrt_ps(sq);
  axis=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(render->normalization_refinement),_mm_mul_ps(_mm_mul_ps(sq,r),r)),r),_mm_loadu_ps(render->normalization_half)),axis);
  _mm_storeu_ps(c->auxiliary0,_mm_add_ps(aux,_mm_mul_ps(cross(axis,normal),_mm_set1_ps(magnitude))));
 }
 return 0;
}
