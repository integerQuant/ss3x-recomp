#include "physics/contacts/contact_physics.h"
#include "physics/contacts/contact_query.h"
#include "physics/triggers/placement_query.h"
#include "physics/triggers/placement_shape.h"
#include "physics/world/world_owner.h"
#include "physics/world/world_contact.h"
#include "rendering/renderer/grid_cache.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
/* The 14AC0 stage is kept with its owner in physics/player_contact_physics.c. */
float ssx3_player_contact_step(struct ssx3_player_contact_physics *);
static float dot4(__m128 a,__m128 b)
{
 __m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));
}
/* 14C20, called on the real Player-owned contact object. Numeric vectors
 * and up are borrowed from the actual render/world process. */
int ssx3_player_contact_physics_update(struct ssx3_player_contact_physics *p,
 struct ssx3_player_world_owner *world,const float refinement[4],const float half[4],const float up[4])
{
 if(!p||!p->configured||!world||!refinement||!half||!up)return EINVAL;
 const float tick=0x1.111112p-6f;
 float start[4],first_velocity[4];memcpy(start,p->sample_position,sizeof start);
 memcpy(first_velocity,p->sample_direction,sizeof first_velocity);
 __m128 v=_mm_loadu_ps(first_velocity),square=_mm_mul_ps(v,v);
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 __m128 inv=_mm_rsqrt_ps(square);
 __m128 normalized=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(refinement),
  _mm_mul_ps(_mm_mul_ps(square,inv),inv)),inv),_mm_loadu_ps(half)),v);
 float maximum=ssx3_native_original_div_f32(270000.0f,p->extent),count=0.0f;
 for(;;){
  float previous_z=p->sample_position[2];
  p->depth=ssx3_native_original_add_f32(p->depth,tick);
  count=ssx3_native_original_add_f32(count,1.0f);
  float speed=ssx3_player_contact_step(p);
  enum ssx3_numeric_order rise=ssx3_native_original_compare_f32(p->sample_position[2],previous_z);
  if(rise==SSX3_NUM_GREATER||rise==SSX3_NUM_EQUAL){p->scalar_9c=p->depth;
   memcpy(p->previous_position,p->sample_position,sizeof p->previous_position);p->replay_initialized|=1u;}
  if(ssx3_native_original_compare_f32(count,maximum)==SSX3_NUM_GREATER)break;
  float direction=dot4(normalized,_mm_loadu_ps(p->sample_direction));
  double bound=ssx3_native_pc24_mul_pair_extended(speed,0x1.fae148p-1f);
  if(ssx3_native_pc24_compare_registers(bound,ssx3_native_pc24_load_extended(direction))==SSX3_NUM_GREATER)break;
 }
 __m128 initial=_mm_loadu_ps(start),end=_mm_loadu_ps(p->sample_position);
 __m128 delta=_mm_mul_ps(_mm_sub_ps(end,initial),_mm_set1_ps(0x1.47ae14p-6f));
 float ray_start[4],ray_end[4],ray_delta[4];_mm_storeu_ps(ray_start,_mm_sub_ps(initial,delta));
 _mm_storeu_ps(ray_end,_mm_add_ps(end,delta));_mm_storeu_ps(ray_delta,delta);
 struct ssx3_player_placement_shape shape;int e=ssx3_player_placement_shape_init(&shape,ray_end,ray_start,1.0f,1);
 if(e)return e;
 struct ssx3_world_contact hit;float fraction;
 e=p->state?ssx3_player_world_contact_nearest(world,&shape,&hit,&fraction):
             ssx3_player_world_placement(world,&shape,&hit,&fraction);
 if(e)return e;
 enum ssx3_numeric_order found=ssx3_native_original_compare_f32(fraction,0.0f);
 if(found==SSX3_NUM_LESS||found==SSX3_NUM_UNORDERED)return 0;
 if(ssx3_native_original_compare_f32(dot4(_mm_loadu_ps(hit.normal),_mm_loadu_ps(ray_delta)),0.0f)!=SSX3_NUM_LESS)return 0;
 memcpy(p->contact_point,hit.point,sizeof p->contact_point);p->replay_initialized|=2u;
 double elapsed=ssx3_native_pc24_mul_pair_extended(count,tick);
 elapsed=ssx3_native_pc24_mul_extended(elapsed,fraction);
 p->depth=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(elapsed,p->depth));
 float one_minus=ssx3_native_original_sub_f32(1.0f,fraction);
 __m128 updated=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(p->sample_direction),_mm_set1_ps(one_minus)),
                            _mm_mul_ps(_mm_loadu_ps(first_velocity),_mm_set1_ps(fraction)));
 _mm_storeu_ps(p->origin,updated);
 if(p->state==2){p->state=3;memcpy(p->axis,up,sizeof p->axis);p->surface_kind=13;}
 else {memcpy(p->axis,hit.normal,sizeof p->axis);p->state=1;p->surface_kind=hit.material;}
 if(hit.patch&&p->state==1){p->surface_detail=(int16_t)(hit.patch->spatial.kind>>16);
  memcpy(&p->contact_selector,&hit.patch->resource_key,sizeof p->contact_selector);
  memcpy(p->contact_coordinates,hit.coordinates,sizeof p->contact_coordinates);
 }else{p->surface_detail=-1;p->contact_selector=-1;}
 p->replay_initialized|=4u;
 return 0;
}
