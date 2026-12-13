#include "native_player_rail_update.h"
#include "native_player_step_time.h"
#include "native_grid_actor_process.h"
#include "native_player_rail_owner.h"
#include "native_player_rail_coefficients.h"
#include "native_player_object_transform.h"
#include "native_grid_class4_owner.h"
#include "native_grid_actor_binding.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_grid_replay_object.h"
#include "native_renderer_owner.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float word_float(uint32_t word){float f;memcpy(&f,&word,4);return f;}
static int publish_geometry(struct ssx3_player_rail *r,struct ssx3_scene_spatial_owner *scene,const struct ssx3_player_rail_process *process)
{
 for(size_t i=0;i+1<r->count;i++)ssx3_player_rail_coefficients(process->basis,
  r->nodes[i?i-1:0].position,r->nodes[i].position,r->nodes[i+1].position,
  r->nodes[i+2<r->count?i+2:r->count-1].position,r->curves[i]);
 struct ssx3_scene_spatial_box old=r->box,next;
 memcpy(next.minimum,r->nodes[0].position,16);memcpy(next.maximum,r->nodes[0].position,16);
 for(size_t i=1;i<r->count;i++)for(unsigned k2=0;k2<3;k2++){
  if(ssx3_native_original_compare_f32(next.minimum[k2],r->nodes[i].position[k2])==SSX3_NUM_GREATER)next.minimum[k2]=r->nodes[i].position[k2];
  if(ssx3_native_original_compare_f32(next.maximum[k2],r->nodes[i].position[k2])==SSX3_NUM_LESS)next.maximum[k2]=r->nodes[i].position[k2];
 }
 __m128 extent=_mm_set_ps(0,200,200,200);
 _mm_storeu_ps(next.minimum,_mm_sub_ps(_mm_loadu_ps(next.minimum),extent));
 _mm_storeu_ps(next.maximum,_mm_add_ps(_mm_loadu_ps(next.maximum),extent));
 int removed=0;++scene->revision;
 if(!ssx3_scene_spatial_move(scene->roots,&r->spatial,2,&old,&next,&removed)){
  if(removed)r->registered=0;
  r->update_failure=EIO;return r->update_failure;
 }
 r->box=next;return 0;
}

static int float_rail_update(struct ssx3_player_rail *r,struct ssx3_grid_world *world,
 struct ssx3_scene_spatial_owner *scene,const struct ssx3_player_rail_process *process,
 const struct ssx3_render_world *render,float dt,unsigned rate)
{
 if(!r||!world||!scene||!process||!render||r->source_class!=SSX3_PLAYER_FLOAT_RAIL||
    !r->nodes||!r->curves||!r->registered)return EINVAL;
 if(r->retiring)return EBUSY;if(r->update_failure)return r->update_failure;
 if(r->actor.contact_rate&&r->actor.contact_rate!=rate)return EBUSY;
 if(r->world!=world||!r->node_objects)return ENODATA;
 float k=ssx3_native_original_negate_f32(word_float(r->control_words[0]));
 float damping=ssx3_native_original_negate_f32(word_float(r->control_words[1]));
 float gain=word_float(r->control_words[2]);
 for(size_t i=0;i<r->count;i++){
  struct ssx3_player_rail_node *n=&r->nodes[i];uint32_t key;memcpy(&key,&n->attachment,4);
  struct ssx3_grid_object *object=ssx3_grid_replay_object(world,r->object_pool,key);
  if(!object||object!=r->node_objects[i]){r->update_failure=ENODEV;return r->update_failure;}
  if(object->actor){
   struct ssx3_grid_actor *a=object->actor;
   if(!a->bound){r->update_failure=EINVAL;return r->update_failure;}
   /* The actual actor virtuals select root or authored animated part. */
   float matrix[16];int e=ssx3_grid_actor_object_part_transform(object,n->material_part,matrix);
   if(e){r->update_failure=e;return e;}
   memcpy(n->position,matrix+12,16);memcpy(n->other_vectors[2],matrix+12,16);
  }
  __m128 force=_mm_loadu_ps(n->other_vectors[0]);
  __m128 velocity=_mm_loadu_ps(n->other_vectors[1]);
  __m128 position=_mm_loadu_ps(n->position),rest=_mm_loadu_ps(n->other_vectors[2]);
  __m128 displacement=_mm_mul_ps(_mm_sub_ps(position,rest),_mm_set1_ps(k));
  __m128 acceleration=_mm_add_ps(displacement,_mm_mul_ps(force,_mm_set1_ps(gain)));
  acceleration=_mm_add_ps(acceleration,_mm_mul_ps(velocity,_mm_set1_ps(damping)));
  _mm_storeu_ps(n->position,_mm_add_ps(position,_mm_mul_ps(velocity,_mm_set1_ps(dt))));
  _mm_storeu_ps(n->other_vectors[1],_mm_add_ps(velocity,_mm_mul_ps(acceleration,_mm_set1_ps(dt))));
  memcpy(n->other_vectors[0],render->zero_vector,16);
 }
 r->actor.contact_rate=0;return publish_geometry(r,scene,process);
}
static __m128 spring_cross(__m128 a,__m128 b)
{
 __m128 q=_mm_shuffle_ps(b,b,0xc9),x=_mm_mul_ps(a,q);
 return _mm_sub_ps(_mm_shuffle_ps(x,x,0xc9),_mm_mul_ps(q,_mm_shuffle_ps(a,a,0xd2)));
}
static __m128 square_sum(__m128 x)
{x=_mm_mul_ps(x,x);x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));return _mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));}
static int spring_rail_update(struct ssx3_player_rail *r,struct ssx3_scene_spatial_owner *scene,
 const struct ssx3_player_rail_process *process,const struct ssx3_render_world *render,float dt,unsigned rate)
{
 if(!r||!scene||!process||!render||r->source_class!=SSX3_PLAYER_SPRING_RAIL||
    !r->nodes||!r->curves||!r->registered)return EINVAL;
 if(r->retiring)return EBUSY;if(r->update_failure)return r->update_failure;
 if(r->actor.contact_rate&&r->actor.contact_rate!=rate)return EBUSY;
 /* 1DB420's fixed local has eight lanes of four-float acceleration. */
 if(!r->count||r->count>9){r->update_failure=ERANGE;return r->update_failure;}
 __m128 acceleration[8];size_t segments=r->count-1;
 float k=ssx3_native_original_negate_f32(word_float(r->control_words[0]));
 float damping=ssx3_native_original_negate_f32(word_float(r->control_words[1]));
 for(size_t i=0;i<segments;i++){
  const struct ssx3_player_rail_node *n=&r->nodes[i];
  __m128 a=_mm_mul_ps(_mm_loadu_ps(n->other_vectors[1]),_mm_set1_ps(k));
  a=_mm_add_ps(a,_mm_mul_ps(_mm_loadu_ps(n->other_vectors[2]),_mm_set1_ps(damping)));
  acceleration[i]=_mm_add_ps(a,_mm_loadu_ps(n->other_vectors[3]));
 }
 for(size_t i=0;i<segments;i++){
  struct ssx3_player_rail_node *n=&r->nodes[i];__m128 velocity=_mm_loadu_ps(n->other_vectors[2]);
  _mm_storeu_ps(n->other_vectors[1],_mm_add_ps(_mm_loadu_ps(n->other_vectors[1]),_mm_mul_ps(velocity,_mm_set1_ps(dt))));
  _mm_storeu_ps(n->other_vectors[2],_mm_add_ps(velocity,_mm_mul_ps(acceleration[i],_mm_set1_ps(dt))));
 }
 __m128 sum=_mm_loadu_ps(render->zero_vector);
 for(size_t i=0;i<segments;i++){
  struct ssx3_player_rail_node *n=&r->nodes[i];sum=_mm_add_ps(sum,_mm_loadu_ps(n->other_vectors[1]));
  __m128 link=_mm_loadu_ps(n->other_vectors[0]);__m128 direction=_mm_add_ps(link,spring_cross(link,sum));
  __m128 sq=square_sum(direction),inverse=_mm_rsqrt_ps(sq);
  __m128 scale=_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(render->normalization_refinement),
   _mm_mul_ps(_mm_mul_ps(sq,inverse),inverse)),inverse),_mm_loadu_ps(render->normalization_half));
  __m128 length=_mm_set1_ps(_mm_cvtss_f32(_mm_sqrt_ps(square_sum(link))));
  __m128 next=_mm_add_ps(_mm_loadu_ps(n->position),_mm_mul_ps(_mm_mul_ps(scale,direction),length));
  _mm_storeu_ps(r->nodes[i+1].position,next);
 }
 for(size_t i=0;i<r->count;i++)memcpy(r->nodes[i].other_vectors[3],render->zero_vector,16);
 r->actor.contact_rate=0;return publish_geometry(r,scene,process);
}

int ssx3_player_float_rail_update_time(struct ssx3_player_rail *r,struct ssx3_grid_world *w,struct ssx3_scene_spatial_owner *scene,const struct ssx3_player_rail_process *p,const struct ssx3_render_world *render,const struct ssx3_player_step_time *time)
{
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 if(time->rate==90&&(!r||!r->actor.process||r->actor.process->physics_rate!=90||!r->actor.process->physics_running))return EBUSY;
 if(r&&r->actor.contact_rate&&r->actor.contact_rate!=time->rate)return EBUSY;
 return float_rail_update(r,w,scene,p,render,time->seconds,time->rate);
}
int ssx3_player_spring_rail_update_time(struct ssx3_player_rail *r,struct ssx3_scene_spatial_owner *scene,const struct ssx3_player_rail_process *p,const struct ssx3_render_world *render,const struct ssx3_player_step_time *time)
{
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 if(time->rate==90&&(!r||!r->actor.process||r->actor.process->physics_rate!=90||!r->actor.process->physics_running))return EBUSY;
 if(r&&r->actor.contact_rate&&r->actor.contact_rate!=time->rate)return EBUSY;
 return spring_rail_update(r,scene,p,render,time->seconds,time->rate);
}

int ssx3_player_float_rail_update(struct ssx3_player_rail *r,struct ssx3_grid_world *w,struct ssx3_scene_spatial_owner *scene,const struct ssx3_player_rail_process *p,const struct ssx3_render_world *render,float dt)
{return float_rail_update(r,w,scene,p,render,dt,60);}
int ssx3_player_spring_rail_update(struct ssx3_player_rail *r,struct ssx3_scene_spatial_owner *scene,const struct ssx3_player_rail_process *p,const struct ssx3_render_world *render,float dt)
{return spring_rail_update(r,scene,p,render,dt,60);}
