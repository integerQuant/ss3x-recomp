#include "grid/class4/controller.h"
#include "grid/objects/object.h"
#include "grid/actors/actor_binding.h"
#include "physics/ground/ground_contact.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float absbits(float f){uint32_t u;memcpy(&u,&f,4);u&=0x7fffffffu;memcpy(&f,&u,4);return f;}
static __m128 transform(const float m[16],__m128 v)
{
 __m128 x=_mm_mul_ps(_mm_loadu_ps(m),_mm_shuffle_ps(v,v,0));
 __m128 y=_mm_mul_ps(_mm_loadu_ps(m+4),_mm_shuffle_ps(v,v,0x55));
 __m128 z=_mm_mul_ps(_mm_loadu_ps(m+8),_mm_shuffle_ps(v,v,0xaa));
 __m128 w=_mm_mul_ps(_mm_loadu_ps(m+12),_mm_shuffle_ps(v,v,0xff));
 return _mm_add_ps(w,_mm_add_ps(z,_mm_add_ps(y,x)));
}
/* Type-2 +54 = 1E8740, using the real selected clone and its sampled path. */
int ssx3_grid_class4_controller_contact_velocity(struct ssx3_grid_class4_controller *c,
 struct ssx3_player_ground_contact *contact)
{
 if(!c||!contact)return EINVAL;
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_FIXED||c->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM||c->kind==SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT||c->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return 0; /* +54 1E6ED0 */
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_FOLLOW){ /* 1E6C20 */
  if(!c->follow_object||!c->follow_object->actor)return 0;
  if(c->follow_responding)return ENOTSUP; /* recursive Source follow graph */
  int32_t saved=contact->material_part;contact->material_part=c->follow_part;
  c->follow_responding=1;
  int e=ssx3_grid_actor_surface_velocity(c->follow_object->actor,contact);
  c->follow_responding=0;contact->material_part=saved;return e;
 }
 int single=c->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1;
 if(single&&(!c->enabled||c->path1_finished))return 0;
 if((!single&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2)||!c->objects||!c->records||!c->render)return EINVAL;
 size_t i=0;if(!single){while(i<c->object_count&&c->objects[i]!=contact->object)i++;
  if(i==c->object_count)return 0;}
 const struct ssx3_grid_class4_controller_record *r=&c->records[i];float ax=0,ay=0;
 if(ssx3_native_original_compare_f32(absbits(r->tangent[0]),0x1.4f8b58p-17f)==SSX3_NUM_GREATER){
  double sum=single?ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(r->tangent_y_squared),r->tangent_x_squared):
   ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(r->tangent_x_squared),r->tangent_y_squared);
  float denominator=ssx3_native_pc24_store_extended(sum);
  double ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(r->tangent_x_squared),denominator);
  float negative_ratio=ssx3_native_pc24_store_extended(-ratio);
  double first=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(r->extra[1]),r->tangent[0]);
  double second=ssx3_native_pc24_mul_pair_extended(r->tangent[1],r->extra[0]);
  second=ssx3_native_pc24_divide_memory(second,r->tangent_x_squared);
  ax=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_registers(first,second),negative_ratio));
  float root=single?ssx3_native_pc24_store_extended(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(denominator))):ssx3_native_original_sqrt_f32(denominator);
  float inv=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(1.0f),root);
  double sum_extra=single?ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(r->extra[1]),r->extra[0]):
   ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(r->extra[0]),r->extra[1]);
  double projected=ssx3_native_pc24_mul_extended(sum_extra,r->tangent[2]);
  /* 1E7F1A / 1E8808 recompute Y²+X² on the x87 stack; it is not
   * the earlier F32 spill used by the first ratio and square root. */
  double retained_denominator=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(r->tangent_y_squared),r->tangent_x_squared);
  projected=ssx3_native_pc24_divide_registers(projected,retained_denominator);
  ay=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
   ssx3_native_pc24_subtract_reverse_memory(projected,r->extra[2]),inv));
 }
 if(single){ax=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(ax,c->speed));
  ay=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(ay,c->speed));}
 else {ax=ssx3_native_original_mul_f32(ax,c->speed);ay=ssx3_native_original_mul_f32(ay,c->speed);}
 float angular_local[4]={0,ay,ax,0};
 const float *matrix=single?c->fixed_matrix:c->objects[i]->draw.lighting_subject.transform;
 __m128 angular=transform(matrix,_mm_loadu_ps(angular_local));
 __m128 offset=_mm_sub_ps(_mm_loadu_ps(contact->point),_mm_loadu_ps(r->point));
 __m128 q=_mm_shuffle_ps(angular,angular,0xc9),a=_mm_mul_ps(offset,q);
 __m128 cross=_mm_sub_ps(_mm_shuffle_ps(a,a,0xc9),_mm_mul_ps(q,_mm_shuffle_ps(offset,offset,0xd2)));
 __m128 tangent=_mm_loadu_ps(r->tangent),length=_mm_mul_ps(tangent,tangent);
 length=_mm_add_ps(length,_mm_shuffle_ps(length,length,0xb1));length=_mm_add_ps(length,_mm_shuffle_ps(length,length,0x4e));
 __m128 inv=_mm_rsqrt_ps(length);
 __m128 normalized=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(c->render->normalization_refinement),
  _mm_mul_ps(_mm_mul_ps(length,inv),inv)),inv),_mm_loadu_ps(c->render->normalization_half)),tangent);
 __m128 velocity=_mm_add_ps(_mm_mul_ps(normalized,_mm_set1_ps(c->speed)),cross);
 _mm_storeu_ps(contact->auxiliary0,_mm_add_ps(_mm_loadu_ps(contact->auxiliary0),velocity));
 _mm_storeu_ps(contact->auxiliary1,_mm_add_ps(_mm_loadu_ps(contact->auxiliary1),angular));return 0;
}
