#include "physics/air/launch.h"
#include "player/state/owner.h"
#include "player/state/process.h"
#include "player/manager/manager.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

static int less(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static int greater(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
static __m128 sum4(__m128 x)
{x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));return _mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));}
static float dot(__m128 a,__m128 b){return _mm_cvtss_f32(sum4(_mm_mul_ps(a,b)));}
static float length(__m128 a){return _mm_cvtss_f32(_mm_sqrt_ps(sum4(_mm_mul_ps(a,a))));}
/*147F0, also inlined at2CEF9: preserve RSQRT and both refinement products,
 * including the original zero-vector NaNs. No replacement unit vector. */
static __m128 normalized(__m128 v,const struct ssx3_render_world *w)
{
 __m128 square=sum4(_mm_mul_ps(v,v)),inverse=_mm_rsqrt_ps(square);
 square=_mm_mul_ps(_mm_mul_ps(square,inverse),inverse);
 __m128 factor=_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),square);
 factor=_mm_mul_ps(_mm_mul_ps(factor,inverse),_mm_loadu_ps(w->normalization_half));
 return _mm_mul_ps(factor,v);
}
static float absolute(float v)
{uint32_t b;memcpy(&b,&v,4);b&=0x7fffffffu;memcpy(&v,&b,4);return v;}
static __m128 cross(__m128 a,__m128 b)
{
 __m128 yzx=_mm_shuffle_ps(b,b,0xc9),product=_mm_mul_ps(a,yzx);
 __m128 zxy=_mm_shuffle_ps(a,a,0xd2);
 return _mm_sub_ps(_mm_shuffle_ps(product,product,0xc9),_mm_mul_ps(yzx,zxy));
}
int ssx3_player_launch_motion_begin(struct ssx3_player *p,const struct ssx3_player_process *t,
 const struct ssx3_render_world *w,float charge,struct ssx3_player_launch_motion *m)
{
 if(!p||!t||!w||!m||!p->physics.constructed)return EINVAL;
 __m128 velocity=_mm_loadu_ps(p->velocity);
 _mm_storeu_ps(m->previous_velocity,velocity);m->previous_speed=length(velocity);
 m->charge=charge;m->redirected=0;
 float launch;
 if(less(charge,0.0f)){
  launch=ssx3_native_original_mul_f32(t->jump_fixed,0x1.bc71c8p+4f);
  p->physics.ground.previous_tick=UINT32_MAX;
 }else{
  float squared=ssx3_native_original_mul_f32(charge,charge);
  double speed=ssx3_native_pc24_mul_pair_extended(t->jump_speed,0x1.bc71c8p+4f);
  if(ssx3_native_pc24_compare_registers(speed,ssx3_native_pc24_load_extended(m->previous_speed))==SSX3_NUM_GREATER){
   double factor=ssx3_native_pc24_sub_extended(t->jump_maximum,t->jump_minimum);
   factor=ssx3_native_pc24_divide_memory(factor,t->jump_speed);
   factor=ssx3_native_pc24_mul_extended(factor,m->previous_speed);
   double minimum=ssx3_native_pc24_mul_pair_extended(t->jump_minimum,0x1.bc71c8p+4f);
   factor=ssx3_native_pc24_add_registers(factor,minimum);
   launch=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(factor,squared));
  }else launch=ssx3_native_original_mul3_f32(t->jump_maximum,squared,0x1.bc71c8p+4f);
  float maximum=ssx3_native_original_mul_f32(t->jump_maximum,0x1.bc71c8p+4f);
  float minimum=ssx3_native_original_mul_f32(t->jump_minimum,0x1.bc71c8p+4f);
  if(less(launch,minimum))launch=minimum;else if(greater(launch,maximum))launch=maximum;
 }
 /*These native hardware FCOS/F32 stores use the fixed thread FP policy. */
 m->cosine_50=ssx3_native_original_cos_f32(0x1.becde6p-1f);
 m->cosine_70=ssx3_native_original_cos_f32(0x1.38c354p+0f);
 if(p->physics.mode==4){
  _mm_storeu_ps(p->velocity,_mm_add_ps(velocity,_mm_mul_ps(_mm_loadu_ps(p->transform+8),_mm_set1_ps(launch))));return 0;
 }
 double denominator=ssx3_native_pc24_sub_extended(m->cosine_70,m->cosine_50);
 double reciprocal=ssx3_native_pc24_divide_reverse_memory(denominator,1.0f);
 double slope=ssx3_native_pc24_sub_extended(p->surface_normal[2],m->cosine_50);
 float blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_registers(slope,reciprocal));
 __m128 tangent=_mm_loadu_ps(p->surface_tangent);
 __m128 direction=normalized(_mm_add_ps(_mm_loadu_ps(p->surface_normal),_mm_mul_ps(tangent,_mm_set1_ps(0.2f))),w);
 /*Source TEST AH,05 / JNP rejects LESS only. Equal and unordered follow
  * the projected branch; in particular a zero horizontal normal yields NaN. */
 if(less(p->surface_tangent[2],0.0f)||less(blend,0.0f)||less(p->velocity[2],0.0f)){
  _mm_storeu_ps(p->velocity,_mm_add_ps(velocity,_mm_mul_ps(direction,_mm_set1_ps(launch))));return 0;
 }
 __m128 horizontal=normalized(_mm_setr_ps(p->surface_normal[0],p->surface_normal[1],0.0f,0.0f),w);
 float projection=dot(tangent,horizontal);
 __m128 uphill=normalized(_mm_sub_ps(tangent,_mm_mul_ps(horizontal,_mm_set1_ps(projection))),w);
 projection=dot(velocity,horizontal);
 __m128 travel=normalized(_mm_sub_ps(velocity,_mm_mul_ps(horizontal,_mm_set1_ps(projection))),w);
 float sine0=ssx3_native_original_sin_f32(0.0f);
 float sine20=ssx3_native_original_sin_f32(0x1.657184p-2f);
 float uphill_values[4];_mm_storeu_ps(uphill_values,uphill);
 denominator=ssx3_native_pc24_sub_extended(sine20,sine0);
 reciprocal=ssx3_native_pc24_divide_reverse_memory(denominator,1.0f);
 slope=ssx3_native_pc24_sub_extended(uphill_values[2],sine0);
 double product=ssx3_native_pc24_mul_registers(slope,reciprocal);
 float weight=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(product,blend));
 if(less(weight,0.0f))weight=0.0f;else if(greater(weight,0.95f))weight=0.95f;
 float remaining=ssx3_native_original_sub_f32(1.0f,weight);
 direction=normalized(_mm_add_ps(_mm_mul_ps(direction,_mm_set1_ps(remaining)),_mm_mul_ps(uphill,_mm_set1_ps(weight))),w);
 __m128 impulse=_mm_mul_ps(_mm_mul_ps(direction,_mm_set1_ps(launch)),_mm_set1_ps(0.5f));
 __m128 retained=_mm_mul_ps(travel,_mm_set1_ps(ssx3_native_original_mul_f32(m->previous_speed,weight)));
 /*14880's third parameter is the vector, first is OUTPUT. Its middle
  * argument is1-weight:2D0BD overwrites the earlier projection's local. */
 __m128 residual=_mm_mul_ps(velocity,_mm_set1_ps(remaining));
 _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_add_ps(residual,retained),impulse));
 m->redirected=1;return 0;
}
int ssx3_player_launch_motion_finish(struct ssx3_player *p,const struct ssx3_player_process *t,
 const struct ssx3_render_world *w,const struct ssx3_player_manager *players,uint32_t flags,
 const struct ssx3_player_launch_motion *m)
{
 if(!p||!t||!w||!players||!m||!p->physics.constructed)return EINVAL;
 __m128 velocity=_mm_loadu_ps(p->velocity);
 double threshold=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(m->cosine_70),0.02f);
 if(ssx3_native_pc24_compare_registers(threshold,ssx3_native_pc24_load_extended(p->surface_normal[2]))==SSX3_NUM_LESS){
  float previous[4],delta[4];memcpy(previous,m->previous_velocity,sizeof previous);
  _mm_storeu_ps(delta,_mm_sub_ps(velocity,_mm_loadu_ps(previous)));previous[2]=delta[2]=0.0f;
  if(less(dot(_mm_loadu_ps(previous),_mm_loadu_ps(delta)),0.0f)){
   float high=ssx3_native_original_mul_f32(p->speed_limit_350,0.7f);
   float low=ssx3_native_original_mul_f32(p->speed_limit_350,0.5f),weight;
   if(less(m->previous_speed,low))weight=0.0f;
   else if(greater(m->previous_speed,high))weight=1.0f;
   else weight=ssx3_native_original_sub_mul_div_f32(m->previous_speed,low,1.0f,ssx3_native_original_sub_f32(high,low));
   velocity=_mm_sub_ps(velocity,_mm_mul_ps(_mm_loadu_ps(delta),_mm_set1_ps(weight)));
  }
 }
 float normal[4];memcpy(normal,p->surface_previous_normal,sizeof normal);float z=normal[2];normal[2]=0.0f;
 __m128 horizontal;
 if(greater(absolute(normal[0]),0.0f)||greater(absolute(normal[1]),0.0f)){
  /*11290 differs from147F0: SQRTPS then RCPPS and its exact refinement. */
  horizontal=_mm_loadu_ps(normal);
  __m128 size=_mm_set1_ps(length(horizontal)),inverse=_mm_rcp_ps(size);
  __m128 product=_mm_mul_ps(_mm_mul_ps(size,inverse),inverse);
  horizontal=_mm_mul_ps(horizontal,_mm_sub_ps(_mm_add_ps(inverse,inverse),product));
 }else horizontal=_mm_loadu_ps(w->unit_axes[0]); /*224D90's37E0F0. */
 _mm_storeu_ps(p->camera_contact_axis_420,horizontal);
 if(less(z,0.05f)&&greater(z,-0.05f)){
  /*2C5F0 projects onto a possibly non-unit vector using its true dot. */
  float factor=ssx3_native_original_div_f32(dot(velocity,horizontal),dot(horizontal,horizontal));
  velocity=_mm_sub_ps(velocity,_mm_mul_ps(horizontal,_mm_set1_ps(factor)));
  _mm_storeu_ps(p->motion.position,_mm_add_ps(_mm_loadu_ps(p->motion.position),_mm_mul_ps(horizontal,_mm_set1_ps(4.0f))));
  if(!(flags&0x20u))velocity=_mm_mul_ps(velocity,_mm_set1_ps(t->jump_wall_retention));
 }
 float speed=length(velocity);
 if(greater(speed,p->speed_limit_350))velocity=_mm_mul_ps(velocity,_mm_set1_ps(ssx3_native_original_div_f32(p->speed_limit_350,speed)));
 if(!less(m->charge,0.0f)&&(p->surface_kind<11||p->surface_kind>13)){
  uint32_t bits=ssx3_player_manager_tick(players)-p->physics.ground.entered_tick;int32_t ticks;memcpy(&ticks,&bits,4);
  float elapsed=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(ticks),0x1.111112p-6f),factor;
  /*TEST AH,41 / JP: greater/unordered interpolates, less/equal chooses
   * the minimum. No clamp below zero is present in the original. */
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(elapsed,t->jump_ground_low_seconds);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)factor=t->jump_ground_minimum;
  else{
   float span=ssx3_native_original_sub_f32(t->jump_ground_full_seconds,t->jump_ground_low_seconds);
   float fraction=ssx3_native_original_sub_mul_div_f32(elapsed,t->jump_ground_low_seconds,1.0f,span);
   if(greater(fraction,1.0f))fraction=1.0f;
   double scaled=ssx3_native_pc24_sub_extended(1.0f,fraction);
   scaled=ssx3_native_pc24_mul_extended(scaled,t->jump_ground_minimum);
   factor=ssx3_native_pc24_add_store(scaled,fraction);
  }
  velocity=_mm_mul_ps(velocity,_mm_set1_ps(factor));
 }
 _mm_storeu_ps(p->velocity,velocity);
 __m128 sideways=cross(_mm_loadu_ps(w->unit_axes[2]),velocity);speed=length(sideways);
 if(greater(speed,0.0f)){
  sideways=_mm_mul_ps(sideways,_mm_set1_ps(ssx3_native_original_div_f32(1.0f,speed)));
  __m128 normal_vector=_mm_loadu_ps(p->surface_normal);
  p->camera_contact_value_604=ssx3_native_original_mul_f32(dot(velocity,normal_vector),length(cross(sideways,normal_vector)));
 }else p->camera_contact_value_604=0.0f;
 p->reset.flag_608=greater(m->charge,0.0f);return 0;
}
