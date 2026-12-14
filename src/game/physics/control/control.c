#include "physics/control/control.h"
#include "player/state/owner.h"
#include "player/state/process.h"
#include "player/state/lifecycle.h"
#include "player/state/service_scale.h"
#include "player/manager/manager.h"
#include "audio/process/sound_process.h"
#include "services/numeric/renderer_numeric.h"
#include "player/physics/step_time.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

static int greater(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
static int less(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static float magnitude(float value)
{uint32_t bits;memcpy(&bits,&value,4);bits&=0x7fffffffu;memcpy(&value,&bits,4);return value;}
static float dot4(const float a[4],const float b[4])
{
 __m128 x=_mm_mul_ps(_mm_loadu_ps(a),_mm_loadu_ps(b));
 x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));
 return _mm_cvtss_f32(_mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e)));
}
static float step(float amount,float rate)
{
 double x=ssx3_native_pc24_mul_pair_extended(amount,rate);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(x,0x1.111112p-6f));
}
int ssx3_player_queue_reaction(struct ssx3_player *p,const struct ssx3_player_manager *players,int32_t kind,float delay)
{
 if(!p)return EINVAL;
 if(!kind){p->reset.value_3b8=0;p->reset.value_3b4=-1;return 0;}
 if(!players)return ENODATA;
 uint32_t duration=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(delay,-60.0f));
 uint32_t bits=ssx3_player_manager_tick(players)-duration;
 memcpy(&p->reset.value_3b4,&bits,4);memcpy(&p->reset.value_3b8,&kind,4);return 0;
}
int ssx3_player_control_score_gain(struct ssx3_player *p,const struct ssx3_player_process *t,
 const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,
 const struct ssx3_player_manager *players,struct ssx3_native_sound_context *sound,float amount,uint32_t mask)
{
 if(!p||!t)return EINVAL;
 if(p->effect_value_370==3||ssx3_native_float_equal(amount,0.0f))return 0;
 if(greater(amount,0.0f)){
  double ratio;int e=ssx3_player_service_score_gain(c,d,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
  double factor=ssx3_native_pc24_sub_extended(t->score_gain_multiplier,1.0f);
  factor=ssx3_native_pc24_mul_registers(ratio,factor);
  float stored=ssx3_native_pc24_add_store(factor,1.0f);
  amount=ssx3_native_original_mul_f32(stored,amount);
  /*The source tests the mask AFTER its actual stat arithmetic, and never
   * tests it for a negative/unordered input. */
  if(!(p->effect_value_ad0&mask))return 0;
 }
 int e=ssx3_sound_player_metric_gain(sound,p);if(e)return e;
 float value=ssx3_native_original_add_f32(amount,p->effect_scalar_364);
 if(less(value,0.0f))value=0.0f;
 else if(greater(value,1.0f))value=1.0f;
 p->effect_scalar_364=value;
 if(ssx3_native_float_equal(value,1.0f)&&greater(amount,0.0f)&&p->effect_value_ad4){
  if(ssx3_native_float_equal(p->effect_intensity_35c,0.0f)){
   e=ssx3_player_queue_reaction(p,players,5,0.0f);if(e)return e;
  }
  if(p->effect_mode_360<1)++p->effect_mode_360;
  if(p->effect_mode_360>=1&&p->effect_mode_360<10&&less(p->effect_intensity_35c,20.0f))
   p->effect_intensity_35c=20.0f;
  return 0;
 }
 if(less(amount,0.0f)&&p->effect_mode_360<10)p->effect_intensity_35c=0.0f;
 return 0;
}
void ssx3_player_control_steer_channel(struct ssx3_player *p,const struct ssx3_player_process *t,float input)
{
 __m128 x=_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->velocity));
 x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(_mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e))));
 double denominator=ssx3_native_pc24_mul_pair_extended(t->control_steer_speed,0x1.bc71c8p+4f);
 float fraction=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(
  ssx3_native_pc24_load_extended(speed),denominator));
 if(less(fraction,1.0f))input=ssx3_native_original_mul_f32(fraction,input);
 struct ssx3_player_channel *c=&p->channels[SSX3_PLAYER_BEND_260];
 float rate=ssx3_native_original_mul_f32(t->control_steer_rate,magnitude(ssx3_native_original_sub_f32(input,c->current)));
 if(less(rate,0.1f))rate=0.1f;else if(greater(rate,t->control_steer_limit))rate=t->control_steer_limit;
 if(p->surface_material_index==2||p->surface_material_index==3||p->surface_material_index==13)
  rate=ssx3_native_original_mul_f32(t->control_steer_surface,rate);
 c->target=input;c->step=ssx3_native_original_mul_f32(rate,0x1.111112p-6f);
}
void ssx3_player_control_channel_29c(struct ssx3_player *p,const struct ssx3_player_process *t,float input)
{
 struct ssx3_player_channel *c=&p->channels[SSX3_PLAYER_CHANNEL_5]; /*Player+29C. */
 float rate=ssx3_native_original_mul_f32(t->control_29c_rate,magnitude(ssx3_native_original_sub_f32(input,c->current)));
 if(less(rate,0.1f))rate=0.1f;else if(greater(rate,t->control_29c_limit))rate=t->control_29c_limit;
 c->target=input;c->step=ssx3_native_original_mul_f32(rate,0x1.111112p-6f);
}
void ssx3_player_control_pose_channels(struct ssx3_player *p,const struct ssx3_player_process *t,float first,float second)
{
 struct ssx3_player_channel *bend=&p->channels[SSX3_PLAYER_BEND_284];
 struct ssx3_player_channel *camera=&p->channels[SSX3_PLAYER_CAMERA_290];
 /*2C950's early returns intentionally leave the other channel alone. */
 if(greater(first,0.0f)&&!ssx3_native_float_equal(bend->current,0.0f)){
  bend->target=0.0f;bend->step=step(1.0f,t->control_bend_rate);return;
 }
 if(greater(second,0.0f)&&!ssx3_native_float_equal(camera->current,0.0f)){
  camera->target=0.0f;camera->step=step(1.0f,t->control_camera_rate);return;
 }
 float distance=magnitude(ssx3_native_original_sub_f32(first,camera->current));
 if(greater(0.1f,distance))distance=0.1f;
 camera->target=first;camera->step=step(distance,t->control_camera_rate);
 if(greater(second,0.0f)){
  if(greater(camera->current,0.0f)||less(dot4(p->velocity,p->surface_tangent),0.0f))second=0.0f;
 }
 enum ssx3_numeric_order absolute=ssx3_native_original_compare_f32(magnitude(bend->current),0.1f);
 float lean=p->channels[SSX3_PLAYER_BEND_260].current;
 if(((absolute==SSX3_NUM_LESS||absolute==SSX3_NUM_EQUAL)&&less(lean,0.0f))||
    (less(bend->current,-0.1f)&&less(lean,0.1f)))second=ssx3_native_original_negate_f32(second);
 distance=magnitude(ssx3_native_original_sub_f32(second,bend->current));
 if(less(distance,0.1f))distance=0.1f;
 else if(!less(distance,1.0f)&&ssx3_native_original_compare_f32(distance,1.0f)!=SSX3_NUM_UNORDERED)distance=1.0f;
 bend->target=second;bend->step=step(distance,t->control_bend_rate);
}
int ssx3_player_control_boost_timed(struct ssx3_player *p,const struct ssx3_player_process *t,int held,int pressed,const struct ssx3_player_step_time *time)
{
 if(!p||!t||!time||!p->physics.constructed)return EINVAL;
 int validation=ssx3_player_step_time_validate(time);if(validation)return validation;
 /*13FAC0 only queues the real effect flag; its eventual update is separate. */
 if(pressed)ssx3_player_special_event(&p->physics.effects.special,0);
 struct ssx3_native_sound_context *sound=NULL;int e;
 if(held){
  if(greater(p->effect_scalar_364,0.0f)){
   if(ssx3_native_float_equal(p->camera_scalar_368,0.0f)){
    p->camera_scalar_368=greater(p->effect_scalar_364,0x1.555556p-1f)?1.0f:
     greater(p->effect_scalar_364,0x1.555556p-2f)?0.625f:0.25f;
    e=ssx3_player_sound_binding(p,&sound);if(e)return e;
    e=ssx3_sound_player_special_begin(sound,&sound->player_special,p,pressed);if(e)return e;
   }
   if(ssx3_native_float_equal(p->effect_intensity_354,0.0f)&&p->effect_value_370&&p->effect_mode_360<10){
    double drain=ssx3_native_pc24_mul_pair_extended(t->control_boost_drain,time->seconds);
    p->effect_scalar_364=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(drain,p->effect_scalar_364));
   }
   return 0;
  }
  if(pressed){
   e=ssx3_player_sound_binding(p,&sound);if(e)return e;
   e=ssx3_sound_player_special_empty(sound,&sound->player_special,p);if(e)return e;
  }
 }
 if(greater(p->camera_scalar_368,0.0f)){
  e=ssx3_player_sound_binding(p,&sound);if(e)return e;
  return ssx3_player_script_clear_sound_state(sound,&sound->player_special,p);
 }
 p->camera_scalar_368=0.0f;return 0;
}
int ssx3_player_control_boost_step(struct ssx3_player *p,const struct ssx3_player_process *t,int held,int pressed,const struct ssx3_player_reset_services *s)
{
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_read(s,&time);if(e)return e;
 return ssx3_player_control_boost_timed(p,t,held,pressed,&time);
}
int ssx3_player_control_boost(struct ssx3_player *p,const struct ssx3_player_process *t,int held,int pressed)
{
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_init(&time,60);if(e)return e;
 return ssx3_player_control_boost_timed(p,t,held,pressed,&time);
}
