#include "grid/class4/owner.h"
#include "grid/objects/basic_owner.h"
#include "grid/class4/attachments.h"
#include "grid/objects/object.h"
#include "physics/ground/ground_contact.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/game_process_context.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <xmmintrin.h>
int ssx3_grid_class4_controller_contact_velocity(struct ssx3_grid_class4_controller *,struct ssx3_player_ground_contact *);
static __m128 transform(const float m[16],__m128 v)
{
 __m128 x=_mm_mul_ps(_mm_loadu_ps(m),_mm_shuffle_ps(v,v,0));
 __m128 y=_mm_mul_ps(_mm_loadu_ps(m+4),_mm_shuffle_ps(v,v,0x55));
 __m128 z=_mm_mul_ps(_mm_loadu_ps(m+8),_mm_shuffle_ps(v,v,0xaa));
 __m128 w=_mm_mul_ps(_mm_loadu_ps(m+12),_mm_shuffle_ps(v,v,0xff));
 return _mm_add_ps(w,_mm_add_ps(z,_mm_add_ps(y,x)));
}
static __m128 cross(__m128 p,__m128 q)
{
 __m128 t=_mm_mul_ps(p,_mm_shuffle_ps(q,q,0xc9));
 return _mm_sub_ps(_mm_shuffle_ps(t,t,0xc9),_mm_mul_ps(_mm_shuffle_ps(q,q,0xc9),_mm_shuffle_ps(p,p,0xd2)));
}
/* 1E2520: suppress outward movement at the authored end stops. */
float ssx3_grid_class4_motion_scale(const struct ssx3_grid_class4_actor *a)
{
 if(a->actor.kind==SSX3_GRID_ACTOR_BASIC&&a->actor.basic){
  const struct ssx3_grid_basic_motion *m=&a->actor.basic->motion;
  return m->finished?0.0f:m->step;
 }
 float scale=a->velocity_50;
 enum ssx3_numeric_order low=ssx3_native_original_compare_f32(a->position_28,a->lower_5c);
 enum ssx3_numeric_order high=ssx3_native_original_compare_f32(a->position_28,a->upper_60);
 enum ssx3_numeric_order velocity=ssx3_native_original_compare_f32(scale,0.0f);
 if(((low==SSX3_NUM_LESS||low==SSX3_NUM_EQUAL)&&velocity==SSX3_NUM_LESS)||
    ((high==SSX3_NUM_GREATER||high==SSX3_NUM_EQUAL)&&velocity==SSX3_NUM_GREATER))scale=0.0f;
 return scale;
}
static int update_rates(struct ssx3_grid_class4_actor *a)
{
 if(a->part_count){float pose[16];int e=ssx3_grid_class4_part_transform(a,0,pose);if(e)return e;}
 int32_t frequency;int e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)return e;
 if(a->actor.kind==SSX3_GRID_ACTOR_CLASS4&&a->motion_rate)frequency=(int32_t)a->motion_rate;
 float scale=ssx3_grid_class4_motion_scale(a);
 float frequency_value=ssx3_native_original_i32_f32(frequency);
 float linear_scale=ssx3_native_original_mul_f32(frequency_value,scale);
 double angular_factor=ssx3_native_pc24_mul_pair_extended(frequency_value,scale);
 float angular_scale=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(angular_factor,0x1.1df46ap-6f));
 const struct ssx3_patch_model *m=&a->object->model->model;
 for(size_t i=0;i<a->part_count;i++){
  memset(a->part_velocity[i],0,sizeof a->part_velocity[i]);
  if(!m->parts[i].secondary)continue;
  float linear[4],angular[4];e=ssx3_grid_class4_motion_rates(&a->motions[i],a->position_2c,linear,angular);if(e)return e;
  float c1,s1,c2,s2;
  if(!ssx3_native_original_sincos_f32(-a->motions[i].values[4],&c1,&s1)||
     !ssx3_native_original_sincos_f32(-a->motions[i].values[5],&c2,&s2))return EDOM;
  float rotation[16]={0};rotation[0]=ssx3_native_original_mul_f32(c2,c1);
  rotation[1]=-ssx3_native_original_mul_f32(s2,c1);rotation[2]=s1;
  rotation[4]=s2;rotation[5]=c2;rotation[10]=rotation[15]=1.0f;
  __m128 l=_mm_mul_ps(_mm_loadu_ps(linear),_mm_set1_ps(linear_scale));
  __m128 w=_mm_mul_ps(_mm_loadu_ps(angular),_mm_set1_ps(angular_scale));
  w=transform(rotation,w);l=transform(a->part_world[i],l);w=transform(a->part_world[i],w);
  int32_t parent=m->parts[i].parent;
  if(parent>=0){if((size_t)parent>=i)return ERANGE;
   __m128 parent_w=_mm_loadu_ps(a->part_velocity[parent]+4);
   __m128 delta=_mm_sub_ps(_mm_loadu_ps(a->part_world[i]+12),_mm_loadu_ps(a->part_world[parent]+12));
   w=_mm_add_ps(w,parent_w);
   l=_mm_add_ps(l,_mm_add_ps(_mm_loadu_ps(a->part_velocity[parent]),cross(delta,parent_w)));
  }
  _mm_storeu_ps(a->part_velocity[i],l);_mm_storeu_ps(a->part_velocity[i]+4,w);
 }
 a->changed=0;return 0;
}
int ssx3_grid_class4_surface_velocity(struct ssx3_grid_class4_actor *a,struct ssx3_player_ground_contact *c)
{
 if(!a||!c||!a->object||!a->object->model)return EINVAL;
 if(a->attachments&&a->attachments->controller){int e=ssx3_grid_class4_controller_contact_velocity(a->attachments->controller,c);if(e)return e;}
 if(c->material_part<0)return 0;
 size_t part=(size_t)c->material_part;if(part>=a->part_count)return ERANGE;
 int e;if(a->changed){e=update_rates(a);if(e)return e;}
 float ignored[16];e=ssx3_grid_class4_part_transform(a,c->material_part,ignored);if(e)return e;
 float origin[4];
 if(c->object==a->object)memcpy(origin,a->part_world[part]+12,sizeof origin);
 else {if(!c->object)return ENODATA;float (*parts)[16]=calloc(a->part_count,sizeof *parts);if(!parts)return ENOMEM;
  e=ssx3_grid_class4_compose(&a->object->model->model,a->motions,a->position_2c,a->object->draw.scale,
   c->object->draw.lighting_subject.transform,parts,a->part_count);
  if(!e)memcpy(origin,parts[part]+12,sizeof origin);free(parts);if(e)return e;}
 __m128 angular=_mm_loadu_ps(a->part_velocity[part]+4);
 __m128 delta=_mm_sub_ps(_mm_loadu_ps(c->point),_mm_loadu_ps(origin));
 __m128 velocity=_mm_add_ps(_mm_loadu_ps(a->part_velocity[part]),cross(delta,angular));
 _mm_storeu_ps(c->auxiliary0,_mm_add_ps(_mm_loadu_ps(c->auxiliary0),velocity));
 _mm_storeu_ps(c->auxiliary1,_mm_add_ps(_mm_loadu_ps(c->auxiliary1),angular));return 0;
}
