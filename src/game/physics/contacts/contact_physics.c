#include "physics/contacts/contact_physics.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
#include "services/numeric/renderer_numeric.h"
/* 14A00 copies real process vectors and resets the actual owner fields.  The
 * extent (+A8) is subsequently written by 14A90; reset does not invent it. */
void ssx3_player_contact_physics_reset(struct ssx3_player_contact_physics *p,
 const float origin[4],const float axis[4],const float defaults[2])
{
 p->state=0;p->depth_reference=0.0f;p->depth=0.0f;
 p->scalar_9c=0.0f;p->scalar_a4=0.0f;
 memcpy(p->axis,axis,sizeof p->axis);memcpy(p->origin,origin,sizeof p->origin);
 p->surface_kind=-1;p->contact_selector=-1;
 memcpy(p->contact_coordinates,defaults,sizeof p->contact_coordinates);
}
int ssx3_player_contact_physics_create(struct ssx3_player_contact_physics **out,
 const float origin[4],const float axis[4],const float defaults[2])
{
 if(!out||*out||!origin||!axis||!defaults)return EINVAL;
 struct ssx3_player_contact_physics *p=malloc(sizeof *p);
 if(!p)return ENOMEM;
 p->configured=0;p->replay_initialized=0;ssx3_player_contact_physics_reset(p,origin,axis,defaults);*out=p;return 0;
}
void ssx3_player_contact_physics_configure(struct ssx3_player_contact_physics *p,
 const float position[4],const float direction[4],float extent,
 const float origin[4],const float axis[4],const float defaults[2])
{
 ssx3_player_contact_physics_reset(p,origin,axis,defaults);
 p->extent=extent;ssx3_player_contact_physics_rebase(p,position,direction);p->configured=1;
}
void ssx3_player_contact_physics_rebase(struct ssx3_player_contact_physics *p,const float position[4],const float direction[4])
{
 p->state=0;
 memcpy(p->initial_position,position,sizeof p->initial_position);
 memcpy(p->initial_direction,direction,sizeof p->initial_direction);
 memcpy(p->sample_position,position,sizeof p->sample_position);
 memcpy(p->sample_direction,direction,sizeof p->sample_direction);
 p->depth=p->depth_reference;
}
void ssx3_player_contact_physics_destroy(struct ssx3_player_contact_physics **owner)
{if(owner){free(*owner);*owner=NULL;}}

/* 14AC0: advance the real sampled position and velocity one source tick.
 * This is an internal part of 14C20, not an independent readiness signal. */
float ssx3_player_contact_integrate(const struct ssx3_player_contact_physics *p,const float input_position[4],
 const float input_direction[4],float output_position[4],float output_direction[4])
{
 const float tick=0x1.111112p-6f;
 float old_velocity[4];memcpy(old_velocity,input_direction,sizeof old_velocity);
 __m128 position=_mm_loadu_ps(input_position);
 position=_mm_add_ps(position,_mm_mul_ps(_mm_loadu_ps(old_velocity),_mm_set1_ps(tick)));
 _mm_storeu_ps(output_position,position);
 float gravity=ssx3_native_original_compare_f32(old_velocity[2],0.0f)==SSX3_NUM_GREATER?850.0f:1900.0f;
 float drag=ssx3_native_original_mul_f32(0x1.99999ap-3f,-tick);
 float dz=ssx3_native_original_mul_f32(gravity,-tick);
 float change[4]={ssx3_native_original_mul_f32(drag,old_velocity[0]),
  ssx3_native_original_mul_f32(drag,old_velocity[1]),dz,0.0f};
 __m128 velocity=_mm_add_ps(_mm_loadu_ps(old_velocity),_mm_loadu_ps(change));
 __m128 sum=_mm_mul_ps(velocity,velocity);
 sum=_mm_add_ps(sum,_mm_shuffle_ps(sum,sum,0xb1));
 sum=_mm_add_ps(sum,_mm_shuffle_ps(sum,sum,0x4e));
 float length=_mm_cvtss_f32(_mm_sqrt_ps(sum));
 _mm_storeu_ps(output_direction,velocity);
 if(ssx3_native_original_compare_f32(length,p->extent)==SSX3_NUM_GREATER){
  float factor=ssx3_native_original_div_f32(p->extent,length);
  _mm_storeu_ps(output_direction,_mm_mul_ps(velocity,_mm_set1_ps(factor)));
  return p->extent;
 }
 return length;
}
float ssx3_player_contact_step(struct ssx3_player_contact_physics *p)
{return ssx3_player_contact_integrate(p,p->sample_position,p->sample_direction,p->sample_position,p->sample_direction);}
