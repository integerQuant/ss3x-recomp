#include "gameplay/views/motion.h"
#include "gameplay/views/contact.h"
#include "player/state/owner.h"
#include "physics/contacts/contact_physics.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float save(double v){return ssx3_native_pc24_store_extended(v);}
static float add(float a,float b){return save(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(a),b));}
static float sub(float a,float b){return save(ssx3_native_pc24_sub_extended(a,b));}
static float mul(float a,float b){return save(ssx3_native_pc24_mul_pair_extended(a,b));}
static int less(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static int greater(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
static __m128 square_sum(__m128 v)
{__m128 a=_mm_mul_ps(v,v),b=_mm_shuffle_ps(a,a,0xb1);a=_mm_add_ps(a,b);b=_mm_shuffle_ps(a,a,0x4e);return _mm_add_ps(a,b);}
/* 3FCB0; the final x87 store is observable to the camera caller. */
float ssx3_game_view_remap(float lo,float hi,float value)
{
 if(less(value,lo))return 0.0f;if(greater(value,hi))return 1.0f;
 return save(ssx3_native_pc24_divide_registers(ssx3_native_pc24_sub_extended(value,lo),ssx3_native_pc24_sub_extended(hi,lo)));
}
/* 62750 -> 626D0: clamped smooth transition with its actual F32 stores. */
float ssx3_game_view_smooth_remap(float lo,float hi,float value)
{
 if(less(value,lo))return 0.0f;if(greater(value,hi))return 1.0f;
 float range=sub(hi,lo);
 float x=save(ssx3_native_pc24_divide_memory(ssx3_native_pc24_sub_extended(value,lo),range));
 float square=mul(x,x);
 double three=ssx3_native_pc24_mul_pair_extended(square,3.0f);
 double cubic=ssx3_native_pc24_mul_pair_extended(square,x);
 cubic=ssx3_native_pc24_add_registers(cubic,cubic);
 float result=save(ssx3_native_pc24_sub_registers(three,cubic));
 /* 626D0 applies its [0,1] output transform and upper comparison. */
 result=save(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(result,1.0f),0.0f));
 return greater(result,1.0f)?1.0f:result;
}
/* The source replaces and completes each real curve in order. A later error
 * leaves the earlier allocation and all committed keys owned for cleanup. */
static int build_curve(struct ssx3_game_view_curve *curve,const struct ssx3_game_view_motion_keys keys[12],float time_scale,float amplitude,int scale_times)
{
 int error=ssx3_game_view_curve_replace(curve,13,0,0.0f,0.0f);if(error)return error;
 error=ssx3_game_view_curve_append(curve,0.0f,0.0f);if(error)return error;
 for(unsigned i=0;i<12;i++){
  float x=scale_times?mul(keys[i].time,time_scale):keys[i].time,y=mul(keys[i].value,amplitude);
  error=ssx3_game_view_curve_append(curve,x,y);if(error)return error;
 }
 return 0;
}
static int evaluate_pair(struct ssx3_game_view_curve pair[2],float time,float amplitude,float out[2])
{
 float value;int error=ssx3_game_view_curve_sample(&pair[1],time,&value);if(error)return error;
 float second=mul(value,amplitude);
 error=ssx3_game_view_curve_sample(&pair[0],time,&value);if(error)return error;
 float first=mul(value,amplitude);
 out[1]=second;out[0]=first;return 0;
}
int ssx3_game_view_apply_motion(struct ssx3_game_view_motion *m,const struct ssx3_game_view_sample *sample,
 const struct ssx3_game_view_motion_tuning *t,const struct ssx3_game_view_motion_parameters *v,struct ssx3_game_view_curve_publication *publication,
 const float up[4],const float process_vector[4])
{
 if(!m||!m->position||!m->position->calculation||!m->position->calculation->target.player||
     !sample||!t||!v||!publication||!up||!process_vector)return EINVAL;
 struct ssx3_game_view_position *p=m->position;
 struct ssx3_game_view_calculation *c=p->calculation;
 struct ssx3_player *player=c->target.player;
 __m128 initial=_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_loadu_ps(c->camera_position));
 float initial_distance=_mm_cvtss_f32(_mm_sqrt_ps(square_sum(initial)));
 const float tick=0x1.111112p-6f;
 if(sample->mode1&&!c->mode1_triggered){
  uint32_t bits;memcpy(&bits,&c->mode1_delay,4);bits--;memcpy(&c->mode1_delay,&bits,4);
  float elapsed=0.0f;
  if(c->mode1_delay>0){
   int state,error=ssx3_game_view_target_contact_state(&c->target,&state);if(error)return error;
   if(state){
    uint32_t delta=16u-(uint32_t)c->mode1_delay;int32_t signed_delta;memcpy(&signed_delta,&delta,4);
    c->mode1_delay=0;elapsed=mul(ssx3_native_original_i32_f32(signed_delta),tick);
   }
  }
  if(c->mode1_delay==14){
   m->secondary_time=tick;
   m->strength=ssx3_game_view_remap(300.0f,500.0f,player->camera_contact_value_604);
   double value=ssx3_native_pc24_mul_pair_extended(m->strength,v->initial_strength);
   float scale=save(ssx3_native_pc24_mul_extended(value,v->contact_strength));
   if(greater(scale,0.0f)){
    int error=build_curve(&m->secondary[0],t->first,1.0f,scale,0);if(error)return error;
    error=build_curve(&m->secondary[1],t->second,1.0f,scale,0);if(error)return error;
    m->secondary_active=1;m->duration=4.0f;m->amplitude=1.0f;m->time_scale=1.0f;m->damping_active=0;
   }
  }
  if(c->mode1_delay==0){
   m->elapsed=elapsed;
   if(!player->contact_physics)return ENODATA;
   float depth=player->contact_physics->depth;
   float time_scale=ssx3_native_original_div_f32(depth,4.0f);
   float r=ssx3_game_view_smooth_remap(0x1.b33334p+0f,0x1.666666p+1f,depth);
   double value=ssx3_native_pc24_mul_pair_extended(r,m->strength);
   float scale=save(ssx3_native_pc24_mul_extended(value,v->contact_strength));
   if(greater(scale,0.0f)){
    int error=build_curve(&m->primary[0],t->first,time_scale,scale,1);if(error)return error;
    error=build_curve(&m->primary[1],t->second,time_scale,scale,1);if(error)return error;
    m->amplitude=1.0f;m->time_scale=1.0f;c->mode1_suppress_delay=1;m->duration=depth;m->damping_active=0;
   }
  }
 }
 if(m->secondary_active){
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(m->secondary_time,0x1.fddddep+1f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){
   float next=add(m->secondary_time,tick);m->secondary_time=less(4.0f,next)?4.0f:next;
  }else m->secondary_time=4.0f;
  float time=mul(m->secondary_time,m->time_scale);
  int error=evaluate_pair(m->secondary,time,m->amplitude,m->secondary_offset);if(error)return error;
 }
 if(c->mode1_suppress_delay){
  double threshold=ssx3_native_pc24_sub_extended(m->duration,tick);
  enum ssx3_numeric_order relation=ssx3_native_pc24_compare_registers(threshold,ssx3_native_pc24_load_extended(m->elapsed));
  if(relation==SSX3_NUM_GREATER||relation==SSX3_NUM_UNORDERED){
   float next=add(m->elapsed,tick);m->elapsed=less(m->duration,next)?m->duration:next;
  }else m->elapsed=m->duration;
  float time=mul(m->time_scale,m->elapsed);
  int error=evaluate_pair(m->primary,time,m->amplitude,m->primary_offset);if(error)return error;
  publication->enabled=1;publication->second=&m->primary[1];publication->first=&m->primary[0];
 }else {publication->enabled=0;publication->second=NULL;publication->first=NULL;}
 if(!sample->mode1){
  if(!m->damping_active){
   float r=ssx3_game_view_remap(1.2f,2.2f,m->secondary_time);
   double incoming=ssx3_native_pc24_mul_pair_extended(r,v->damping_target);
   double retained=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,r),0x1.dc28f6p-1f);
   m->damping=save(ssx3_native_pc24_add_registers(retained,incoming));
   float angle;int error=ssx3_game_view_target_contact_angle(&c->target,process_vector,&angle);if(error)return error;
   double half=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,m->damping),0.5f);
   float target=save(ssx3_native_pc24_add_memory_extended(half,m->damping));
   r=ssx3_game_view_remap(1.05f,1.4f,angle);
   retained=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,r),m->damping);
   incoming=ssx3_native_pc24_mul_pair_extended(r,target);
   m->damping=save(ssx3_native_pc24_add_registers(retained,incoming));
  }
  m->damping_active=1;c->mode1_suppress_delay=0;m->secondary_active=0;
 }
 if(m->damping_active){
  for(unsigned i=0;i<2;i++){m->primary_offset[i]=mul(m->primary_offset[i],m->damping);}
  for(unsigned i=0;i<2;i++){m->secondary_offset[i]=mul(m->secondary_offset[i],m->damping);}
 }
 float weight=0.0f;
 if(c->mode1_suppress_delay){weight=ssx3_native_original_div_f32(m->elapsed,t->blend_duration);if(greater(weight,1.0f))weight=1.0f;}
 float rest=sub(1.0f,weight);
 __m128 difference=_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_loadu_ps(c->camera_position));
 float distance=_mm_cvtss_f32(_mm_sqrt_ps(square_sum(difference)));
 float distance_scale=ssx3_native_original_div_f32(distance,300.0f);
 float a[2],b[2];for(unsigned i=0;i<2;i++){a[i]=mul(distance_scale,m->secondary_offset[i]);b[i]=mul(distance_scale,m->primary_offset[i]);}
 float movement[2];for(unsigned i=0;i<2;i++){
  double left=ssx3_native_pc24_mul_pair_extended(a[i],rest);
  double right=ssx3_native_pc24_mul_pair_extended(b[i],weight);
  movement[i]=save(ssx3_native_pc24_add_registers(right,left));
 }
 _mm_storeu_ps(c->target_position,_mm_add_ps(_mm_loadu_ps(c->target_position),_mm_mul_ps(_mm_loadu_ps(up),_mm_set1_ps(movement[0]))));
 _mm_storeu_ps(c->camera_position,_mm_add_ps(_mm_loadu_ps(c->camera_position),_mm_mul_ps(_mm_loadu_ps(up),_mm_set1_ps(movement[1]))));
 int error=ssx3_game_view_position_guard(p,up);if(error)return error;
 difference=_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_loadu_ps(c->camera_position));
 float now=_mm_cvtss_f32(_mm_sqrt_ps(square_sum(difference)));
 float desired=greater(50.0f,initial_distance)?50.0f:initial_distance;
 float scale=ssx3_native_original_div_f32(desired,now);
 _mm_storeu_ps(c->camera_position,_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_mul_ps(difference,_mm_set1_ps(scale))));
 return 0;
}
int ssx3_game_view_motion_close(struct ssx3_game_view_motion *m,struct ssx3_game_view_curve_publication *publication)
{
 if(!m||!publication)return EINVAL;
 if(publication->first==&m->primary[0]||publication->second==&m->primary[1])return EBUSY;
 for(unsigned i=0;i<2;i++){ssx3_game_view_curve_close(&m->primary[i]);ssx3_game_view_curve_close(&m->secondary[i]);}
 return 0;
}
