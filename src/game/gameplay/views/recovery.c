#include "gameplay/views/recovery.h"
#include "gameplay/views/contact.h"
#include "player/state/owner.h"
#include "physics/contacts/contact_physics.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/scenes/direction.h"
#include "player/animation/pose_math.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float st(double x){return ssx3_native_pc24_store_extended(x);}
static float add(float a,float b){return st(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(a),b));}
static float sub(float a,float b){return st(ssx3_native_pc24_sub_extended(a,b));}
static float mul(float a,float b){return st(ssx3_native_pc24_mul_pair_extended(a,b));}
static int lt(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static int gt(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
static __m128 sum(__m128 x){__m128 t=_mm_mul_ps(x,x),u=_mm_shuffle_ps(t,t,0xb1);t=_mm_add_ps(t,u);return _mm_add_ps(t,_mm_shuffle_ps(t,t,0x4e));}
static float length(__m128 x){return _mm_cvtss_f32(_mm_sqrt_ps(sum(x)));}
static float dot(__m128 a,__m128 b){__m128 x=_mm_mul_ps(a,b),y=_mm_shuffle_ps(x,x,0xb1);x=_mm_add_ps(x,y);return _mm_cvtss_f32(_mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e)));}
static __m128 cross(__m128 a,__m128 b){__m128 x=_mm_mul_ps(a,_mm_shuffle_ps(b,b,0xc9));__m128 y=_mm_mul_ps(_mm_shuffle_ps(b,b,0xc9),_mm_shuffle_ps(a,a,0xd2));return _mm_sub_ps(_mm_shuffle_ps(x,x,0xc9),y);}
/* 11290: SQRTPS followed by the source RCPPS refinement. */
static __m128 normalize(__m128 v){__m128 n=_mm_sqrt_ps(sum(v)),r=_mm_rcp_ps(n);return _mm_mul_ps(v,_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(n,r),r)));}
/* 2C5F0 returns the actual projection of the first vector onto the second. */
static __m128 project(__m128 v,__m128 axis){return _mm_mul_ps(axis,_mm_set1_ps(ssx3_native_original_div_f32(dot(v,axis),_mm_cvtss_f32(sum(axis)))));}
/* 627B0 retains its actual stored square and final upper-only clamp. */
static float smooth(float x){float s=mul(x,x);double a=ssx3_native_pc24_mul_pair_extended(s,3.0f);double b=ssx3_native_pc24_mul_pair_extended(s,x);b=ssx3_native_pc24_add_registers(b,b);float r=st(ssx3_native_pc24_sub_registers(a,b));return gt(r,1.0f)?1.0f:r;}
static int quat(float q[4],const float axis[4],float angle){float sn,cs;if(!ssx3_native_original_sincos_f32(mul(angle,0.5f),&cs,&sn))return EDOM;q[0]=mul(sn,axis[0]);q[1]=mul(sn,axis[1]);q[2]=mul(sn,axis[2]);q[3]=cs;return 0;}
static int build(struct ssx3_game_view_recovery *o,const float v[7])
{
 int e=ssx3_game_view_curve_replace(&o->curve,9,1,0.0f,0.0f);if(e)return e;
 e=ssx3_game_view_curve_append(&o->curve,0.0f,0.0f);if(e)return e;
 for(unsigned i=0;i<7;i++){e=ssx3_game_view_curve_append(&o->curve,mul((float)(i+1),0.125f),v[i]);if(e)return e;}
 return ssx3_game_view_curve_append(&o->curve,1.0f,1.0f);
}
int ssx3_game_view_recover(struct ssx3_game_view_recovery *o,const struct ssx3_game_view_sample *s,
 float return_duration,const float values[7],struct ssx3_game_view_recovery_publication *pub,const float up[4])
{
 if(!o||!o->position||!o->position->calculation||!o->position->calculation->target.player||!s||!values||!pub||!up)return EINVAL;
 struct ssx3_game_view_calculation *c=o->position->calculation;struct ssx3_player *player=c->target.player;
 __m128 initial_target=_mm_loadu_ps(c->target_position),initial_camera=_mm_loadu_ps(c->camera_position);
 __m128 original=_mm_sub_ps(initial_target,initial_camera);pub->enabled=0;
 const float tick=0x1.111112p-6f;
 if(c->mode1_triggered){
  if(!c->mode1_aux){
   c->mode1_elapsed_22c=add(c->mode1_elapsed_22c,tick);int active,e=ssx3_game_view_target_contact_state(&c->target,&active);if(e)return e;
   if(active){
    if(!player->contact_physics)return ENODATA;
    _mm_storeu_ps(o->from,original);
    double remaining=ssx3_native_pc24_sub_extended(player->contact_physics->depth,c->mode1_elapsed_22c);
    enum ssx3_numeric_order relation=ssx3_native_pc24_compare_registers(remaining,ssx3_native_pc24_load_extended(2.3f));
    o->duration=relation==SSX3_NUM_LESS?2.3f:st(ssx3_native_pc24_sub_extended(player->contact_physics->depth,c->mode1_elapsed_22c));
    o->return_time=return_duration;o->elapsed=0.0f;
    __m128 target_axis=_mm_loadu_ps(player->camera_contact_axis_420);
    __m128 sideways=normalize(cross(_mm_loadu_ps(up),target_axis));
    if(lt(dot(sideways,_mm_loadu_ps(s->velocity)),0.0f))sideways=_mm_mul_ps(sideways,_mm_set1_ps(-1.0f));
    float old_length=length(original);sideways=_mm_mul_ps(sideways,_mm_set1_ps(ssx3_native_original_div_f32(old_length,length(sideways))));
    __m128 desired=_mm_sub_ps(original,_mm_mul_ps(project(original,target_axis),_mm_set1_ps(2.0f)));
    float tmp[4];_mm_storeu_ps(tmp,desired);tmp[2]=mul(tmp[2],-1.0f);desired=_mm_loadu_ps(tmp);
    if(!gt(dot(desired,desired),0.0f))desired=sideways;
    desired=_mm_add_ps(_mm_mul_ps(desired,_mm_set1_ps(0.8f)),_mm_mul_ps(sideways,_mm_set1_ps(0.2f)));
    desired=_mm_mul_ps(desired,_mm_set1_ps(ssx3_native_original_div_f32(old_length,length(desired))));
    __m128 projected=project(desired,target_axis);_mm_storeu_ps(o->projection,projected);
    __m128 delta=_mm_sub_ps(desired,projected);
    if(lt(dot(delta,delta),40000.0f)){
     float d[4];_mm_storeu_ps(d,delta);d[2]=0.0f;delta=_mm_loadu_ps(d);float n=length(delta);
     if(gt(n,1.0f)){delta=_mm_mul_ps(delta,_mm_set1_ps(ssx3_native_original_div_f32(200.0f,n)));desired=_mm_add_ps(desired,delta);desired=_mm_sub_ps(desired,_mm_mul_ps(_mm_loadu_ps(up),_mm_set1_ps(100.0f)));}
    }
    _mm_storeu_ps(o->toward,desired);__m128 axis=normalize(cross(original,desired));_mm_storeu_ps(o->axis,axis);
    o->angle=ssx3_menu_direction_angle_between(o->from,o->toward);
    e=build(o,values);if(e)return e;c->mode1_aux=1;
   }
  }
  if(c->mode1_aux){
   o->elapsed=add(o->elapsed,tick);
   if(lt(o->elapsed,o->duration)){
    pub->curve=&o->curve;pub->enabled=1;float fraction=ssx3_native_original_div_f32(o->elapsed,o->duration),v;
    int e=ssx3_game_view_curve_sample(&o->curve,fraction,&v);if(e)return e;
    float q[4];e=quat(q,o->axis,mul(v,o->angle));if(e)return e;
    ssx3_animation_rotate_vector(o->rotation,q,o->from);
    _mm_storeu_ps(o->offset,_mm_mul_ps(_mm_loadu_ps(o->projection),_mm_set1_ps(v)));
   }
   float ratio=st(ssx3_native_pc24_divide_registers(ssx3_native_pc24_load_extended(o->elapsed),ssx3_native_pc24_mul_pair_extended(o->duration,0.3f)));
   if(gt(ratio,1.0f))ratio=1.0f;else if(lt(ratio,0.0f))ratio=0.0f;
   float w=smooth(ratio),rest=sub(1.0f,w);
   __m128 target=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(c->target_position),_mm_set1_ps(rest)),_mm_mul_ps(_mm_loadu_ps(s->head_position),_mm_set1_ps(w)));
   _mm_storeu_ps(c->target_position,target);
   _mm_storeu_ps(c->camera_position,_mm_add_ps(_mm_sub_ps(target,_mm_loadu_ps(o->rotation)),_mm_loadu_ps(o->offset)));
  }
 }else if(gt(o->return_time,0.0f)){
  float t=sub(o->return_time,tick);if(lt(t,0.0f))t=0.0f;o->return_time=t;
  float w=smooth(ssx3_native_original_div_f32(t,return_duration)),rest=sub(1.0f,w);
  __m128 head=_mm_loadu_ps(s->head_position),prior=_mm_loadu_ps(c->target_position);
  __m128 target=_mm_add_ps(_mm_mul_ps(initial_target,_mm_set1_ps(rest)),_mm_mul_ps(head,_mm_set1_ps(w)));
  __m128 camera_goal=_mm_add_ps(_mm_sub_ps(head,_mm_loadu_ps(o->rotation)),_mm_loadu_ps(o->offset));
  __m128 camera=_mm_add_ps(_mm_mul_ps(initial_camera,_mm_set1_ps(rest)),_mm_mul_ps(camera_goal,_mm_set1_ps(w)));
  _mm_storeu_ps(c->target_position,target);_mm_storeu_ps(c->camera_position,camera);
  _mm_storeu_ps(o->prior_difference,_mm_sub_ps(target,camera));_mm_storeu_ps(o->prior_motion,_mm_sub_ps(target,prior));
  o->blend_time=t;o->blend_duration=t;
 }
 if(c->mode1_triggered&&gt(o->blend_time,0.0f)&&gt(o->blend_duration,0.0f)){
  float t=sub(o->blend_time,tick);if(lt(t,0.0f))t=0.0f;o->blend_time=t;
  float w=smooth(ssx3_native_original_div_f32(t,o->blend_duration)),rest=sub(1.0f,w);
  __m128 target=_mm_loadu_ps(c->target_position),camera=_mm_loadu_ps(c->camera_position);
  __m128 delta=_mm_add_ps(_mm_mul_ps(_mm_sub_ps(target,camera),_mm_set1_ps(rest)),_mm_mul_ps(_mm_loadu_ps(o->prior_difference),_mm_set1_ps(w)));
  target=_mm_add_ps(target,_mm_mul_ps(_mm_loadu_ps(o->prior_motion),_mm_set1_ps(w)));
  _mm_storeu_ps(c->target_position,target);_mm_storeu_ps(c->camera_position,_mm_sub_ps(target,delta));
 }
 __m128 target=_mm_loadu_ps(c->target_position),delta=_mm_sub_ps(target,_mm_loadu_ps(c->camera_position));
 float current=length(delta),minimum=mul(length(original),0.6f);
 if(lt(current,minimum)){
  if(gt(current,1.0f))_mm_storeu_ps(c->camera_position,_mm_sub_ps(target,_mm_mul_ps(delta,_mm_set1_ps(ssx3_native_original_div_f32(minimum,current)))));
  else _mm_storeu_ps(c->camera_position,initial_camera);
 }
 return ssx3_game_view_position_guard(o->position,up);
}
int ssx3_game_view_recovery_close(struct ssx3_game_view_recovery *o,struct ssx3_game_view_recovery_publication *pub)
{if(!o||!pub)return EINVAL;if(pub->curve==&o->curve)return EBUSY;ssx3_game_view_curve_close(&o->curve);return 0;}
