#include "physics/contacts/contact_physics.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_player_contact_physics_sample(struct ssx3_player_contact_physics *p,
 struct ssx3_player_world_owner *world,const struct ssx3_render_world *w,unsigned rate,float elapsed,float position[4],float direction[4])
{
 if(!p||!p->configured||!world||!w||!position||!direction||(rate!=60&&rate!=90))return EINVAL;
 int e;
 if(ssx3_native_original_compare_f32(p->depth,60.0f)==SSX3_NUM_GREATER){
  if(p->state==2){
   p->state=3;memcpy(p->contact_point,w->homogeneous_origin,sizeof p->contact_point);p->replay_initialized|=2u;
   memcpy(p->origin,w->unit_axes[0],sizeof p->origin);memcpy(p->axis,w->unit_axes[2],sizeof p->axis);p->surface_kind=13;
  }else{ssx3_player_contact_physics_rebase(p,position,direction);if(rate==90)p->scalar_a4=p->depth_reference;p->state=2;}
 }else{
  if(p->state==1){
   double remaining=ssx3_native_pc24_sub_extended(p->depth,p->depth_reference);
   if(ssx3_native_pc24_compare_registers(remaining,-0.2f)==SSX3_NUM_LESS){
    ssx3_player_contact_physics_rebase(p,position,direction);
    if(rate==90)p->scalar_a4=p->depth_reference;
   }
  }
  if(p->state==0||p->state==2){
   int state=p->state;
   do{
    e=ssx3_player_contact_physics_update(p,world,w->normalization_refinement,w->normalization_half,w->unit_axes[2]);if(e)return e;
    if(p->state!=state)break;
   }while(ssx3_native_pc24_compare_registers(ssx3_native_pc24_add_registers(
    ssx3_native_pc24_load_extended(elapsed),ssx3_native_pc24_load_extended(p->depth_reference)),p->depth)==SSX3_NUM_GREATER);
  }
 }
 return ssx3_player_contact_advance(p,rate,elapsed,position,direction);
}
int ssx3_player_contact_advance(struct ssx3_player_contact_physics *p,unsigned rate,float elapsed,float position[4],float direction[4])
{
 if(!p||!p->configured||!position||!direction||(rate!=60&&rate!=90))return EINVAL;
 float remaining=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_sub_extended(p->depth_reference,p->scalar_a4),elapsed));
 for(;;){
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(remaining,0x1.111112p-6f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)break;
  (void)ssx3_player_contact_integrate(p,p->initial_position,p->initial_direction,p->initial_position,p->initial_direction);
  p->scalar_a4=ssx3_native_original_add_f32(p->scalar_a4,0x1.111112p-6f);
  remaining=ssx3_native_original_sub_f32(remaining,0x1.111112p-6f);
 }
 if(ssx3_native_original_compare_f32(remaining,rate==90?0.0f:0.01f)==SSX3_NUM_GREATER){
  float next_position[4],next_direction[4];
  (void)ssx3_player_contact_integrate(p,p->initial_position,p->initial_direction,next_position,next_direction);
  float blend=ssx3_native_original_mul_f32(remaining,0x1.dffffep+5f),inverse=ssx3_native_original_sub_f32(1.0f,blend);
  if(rate==90){
   __m128 a=_mm_loadu_ps(p->initial_position),v=_mm_loadu_ps(p->initial_direction),t=_mm_set1_ps(blend);
   _mm_storeu_ps(position,_mm_add_ps(a,_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(next_position),a),t)));
   _mm_storeu_ps(direction,_mm_add_ps(v,_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(next_direction),v),t)));
  }else{
   _mm_storeu_ps(position,_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(next_position),_mm_set1_ps(blend)),_mm_mul_ps(_mm_loadu_ps(p->initial_position),_mm_set1_ps(inverse))));
   _mm_storeu_ps(direction,_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(next_direction),_mm_set1_ps(blend)),_mm_mul_ps(_mm_loadu_ps(p->initial_direction),_mm_set1_ps(inverse))));
  }
  position[3]=1.0f;
 }else{memcpy(position,p->initial_position,4*sizeof(float));memcpy(direction,p->initial_direction,4*sizeof(float));}
 p->depth_reference=ssx3_native_original_add_f32(elapsed,p->depth_reference);return 0;
}
