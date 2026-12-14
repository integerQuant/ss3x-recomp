#include "gameplay/views/position.h"
#include "player/state/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float store(double x){return ssx3_native_pc24_store_extended(x);}
static float add(float a,float b){return store(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(a),b));}
static float sub(float a,float b){return store(ssx3_native_pc24_sub_extended(a,b));}
static float mul(float a,float b){return store(ssx3_native_pc24_mul_pair_extended(a,b));}
static float root(float x){return store(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(x)));}
static int less(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static int greater(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
static __m128 squared(__m128 v){__m128 a=_mm_mul_ps(v,v),b=_mm_shuffle_ps(a,a,0xb1);a=_mm_add_ps(a,b);b=_mm_shuffle_ps(a,a,0x4e);return _mm_add_ps(a,b);}
/* 642A0 re-reads the actual Player head and direction only on its real
 * out-of-range branch; it does not replace an unordered comparison. */
int ssx3_game_view_position_guard(struct ssx3_game_view_position *o,const float up[4])
{
 struct ssx3_game_view_calculation *c=o->calculation;
 __m128 difference=_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_loadu_ps(c->camera_position));
 float length=_mm_cvtss_f32(_mm_sqrt_ps(squared(difference)));
 if(!less(length,20.0f)&&!greater(length,0x1.5af1d8p+66f))return 0;
 struct ssx3_player *p=c->target.player;
 struct ssx3_menu_mesh_scene *scene=p->scene_lifetime?ssx3_menu_scene_lifetime_scene(p->scene_lifetime):p->scene_load.scene;
 int32_t head=p->load_prefix.binding.head;
 if(!scene||!scene->bone_transforms||head<0||(size_t)head>=scene->pose_count)return ENODATA;
 __m128 position=_mm_loadu_ps(scene->bone_transforms[head]);
 _mm_storeu_ps(c->target_position,position);
 __m128 direction=_mm_loadu_ps(p->transform+4);
 position=_mm_add_ps(_mm_sub_ps(position,_mm_mul_ps(direction,_mm_set1_ps(200.0f))),
                     _mm_mul_ps(_mm_loadu_ps(up),_mm_set1_ps(50.0f)));
 _mm_storeu_ps(c->camera_position,position);o->fallback_applied=1;return 0;
}
static int admit(struct ssx3_game_view_position *o,const struct ssx3_game_view_sample *s,const void *t,const float *up)
{return o&&o->calculation&&o->calculation->target.player&&s&&t&&up?0:EINVAL;}
static float ratio(float low,float high,float value)
{
 if(less(value,low))return 0.0f;if(greater(value,high))return 1.0f;
 return store(ssx3_native_pc24_divide_registers(ssx3_native_pc24_sub_extended(value,low),ssx3_native_pc24_sub_extended(high,low)));
}
/* 64760, including both independently supplied smoothing parameters. */
int ssx3_game_view_apply_distance(struct ssx3_game_view_position *o,const struct ssx3_game_view_sample *s,const struct ssx3_game_view_distance_tuning *t,const float up[4])
{
 int e=admit(o,s,t,up);if(e)return e;
 float excess=sub(s->speed,t->speed_threshold);if(less(excess,0.0f))excess=0.0f;
 float sq=root(excess);
 double d=ssx3_native_pc24_mul_pair_extended(sq,excess);d=ssx3_native_pc24_mul_extended(d,t->speed_scale);
 d=ssx3_native_pc24_mul_extended(d,0x1.a36e2ep-14f);
 float distance=store(ssx3_native_pc24_add_memory_extended(d,t->base));
 float floored=greater(t->base,distance)?t->base:distance;
 float maximum=mul(t->base,5.0f);
 if(less(floored,maximum)){if(greater(t->base,distance))distance=t->base;}else distance=maximum;
 if(greater(s->scalar,o->previous_scalar))o->peak_decay=mul(root(s->scalar),t->scalar_scale);
 o->previous_scalar=s->scalar;
 float peak=sub(o->peak_decay,t->scalar_decay);if(less(peak,0.0f))peak=0.0f;o->peak_decay=peak;
 float desired=add(peak,distance);
 float weight=less(desired,o->distance)?t->retreat:t->approach;
 double retained=ssx3_native_pc24_mul_pair_extended(weight,o->distance);
 double incoming=ssx3_native_pc24_sub_extended(1.0f,weight);
 incoming=ssx3_native_pc24_mul_extended(incoming,desired);
 o->distance=store(ssx3_native_pc24_add_registers(incoming,retained));
 __m128 direction=_mm_loadu_ps(s->direction),squares=squared(direction);
 float length=_mm_cvtss_f32(_mm_sqrt_ps(squares));
 float scale=ssx3_native_original_div_f32(o->distance,length);
 __m128 position=_mm_sub_ps(_mm_loadu_ps(o->calculation->target_position),_mm_mul_ps(direction,_mm_set1_ps(scale)));
 _mm_storeu_ps(o->calculation->camera_position,position);
 return ssx3_game_view_position_guard(o,up);
}
/* 64A50. Actual mode-one retention and process inputs remain live. */
int ssx3_game_view_apply_height(struct ssx3_game_view_position *o,const struct ssx3_game_view_sample *s,const struct ssx3_game_view_height_tuning *t,const float up[4])
{
 int e=admit(o,s,t,up);if(e)return e;
 float excess=sub(s->speed,0x1.5b38e4p+10f);if(less(excess,0.0f))excess=0.0f;
 float r=ratio(0x1.a0aaacp+9f,0x1.a0aaacp+10f,s->speed);
 float r2=mul(r,r);
 float second=o->stored_height;
 if(!s->mode1){double v=ssx3_native_pc24_sub_extended(s->second_scalar,0.5f);
  v=ssx3_native_pc24_mul_extended(v,r2);second=store(ssx3_native_pc24_mul_extended(v,t->second_scale));}
 o->stored_height=second;
 float floor=mul(root(s->scalar),t->scalar_scale);if(less(second,floor))second=floor;
 double wanted=ssx3_native_pc24_mul_pair_extended(root(excess),excess);
 wanted=ssx3_native_pc24_mul_extended(wanted,t->speed_scale);
 wanted=ssx3_native_pc24_mul_extended(wanted,0x1.a36e2ep-14f);
 wanted=ssx3_native_pc24_sub_memory_extended(wanted,t->offset);
 float desired=store(ssx3_native_pc24_add_memory_extended(wanted,second));
 double incoming=ssx3_native_pc24_sub_extended(1.0f,t->smoothing);
 incoming=ssx3_native_pc24_mul_extended(incoming,desired);
 double retained=ssx3_native_pc24_mul_pair_extended(t->smoothing,o->height);
 o->height=store(ssx3_native_pc24_add_registers(incoming,retained));
 _mm_storeu_ps(o->calculation->camera_position,_mm_sub_ps(_mm_loadu_ps(o->calculation->camera_position),_mm_mul_ps(_mm_loadu_ps(up),_mm_set1_ps(o->height))));
 return ssx3_game_view_position_guard(o,up);
}
/* 64BB0: camera projection is updated before the actual 642A0 guard. */
int ssx3_game_view_apply_fov(struct ssx3_game_view_position *o,const struct ssx3_game_view_sample *s,const struct ssx3_game_view_fov_tuning *t,const float up[4])
{
 int e=admit(o,s,t,up);if(e)return e;
 double v=ssx3_native_pc24_mul_pair_extended(s->speed,s->speed);
 v=ssx3_native_pc24_mul_extended(v,t->speed_scale);v=ssx3_native_pc24_mul_extended(v,0x1.ad7f2ap-24f);
 float base=store(ssx3_native_pc24_add_memory_extended(v,1.0f));
 double desired=ssx3_native_pc24_sub_extended(t->scalar_scale,1.0f);
 desired=ssx3_native_pc24_mul_extended(desired,s->scalar);float next=store(ssx3_native_pc24_add_memory_extended(desired,base));
 float w=s->physics_mode==1?1.0f:s->physics_mode?0x1.ff7ceep-1f:t->smoothing;
 double incoming=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,w),next);
 double retained=ssx3_native_pc24_mul_pair_extended(w,o->fov_factor);
 o->fov_factor=store(ssx3_native_pc24_add_registers(incoming,retained));
 v=ssx3_native_pc24_mul_pair_extended(o->fov_factor,t->scale);
 o->field_of_view=store(ssx3_native_pc24_mul_extended(v,0x1.921fb6p-1f));
 return ssx3_game_view_position_guard(o,up);
}
/* 627B0 stores its square and final result, with PC24 stages between. */
static float smooth_step(float input)
{
 float square=mul(input,input);
 double three=ssx3_native_pc24_mul_pair_extended(square,3.0f);
 double cubic=ssx3_native_pc24_mul_pair_extended(square,input);
 cubic=ssx3_native_pc24_add_registers(cubic,cubic);
 float result=store(ssx3_native_pc24_sub_registers(three,cubic));
 return greater(result,1.0f)?1.0f:result;
}
int ssx3_game_view_apply_mode5(struct ssx3_game_view_position *o,const struct ssx3_game_view_sample *s,const struct ssx3_game_view_mode5_tuning *t,const float up[4])
{
 int e=admit(o,s,t,up);if(e)return e;
 struct ssx3_game_view_calculation *c=o->calculation;
 if(s->mode5){
  _mm_storeu_ps(o->mode5_difference,_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_loadu_ps(c->camera_position)));
  o->mode5_time=0.0f;
 }else if(less(o->mode5_time,5.0f)){
  o->mode5_time=add(o->mode5_time,0x1.111112p-6f);
  if(less(o->mode5_time,t->duration)){
   float fraction=ssx3_native_original_div_f32(o->mode5_time,t->duration);
   float weight=smooth_step(fraction),remaining=sub(1.0f,weight);
   __m128 old=_mm_mul_ps(_mm_loadu_ps(c->camera_position),_mm_set1_ps(weight));
   __m128 base=_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_loadu_ps(o->mode5_difference));
   _mm_storeu_ps(c->camera_position,_mm_add_ps(_mm_mul_ps(base,_mm_set1_ps(remaining)),old));
  }
 }
 memcpy(o->mode5_target,s->head_position,sizeof o->mode5_target);
 if(s->mode5){
  double incoming=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,t->smoothing),t->offset);
  double retained=ssx3_native_pc24_mul_pair_extended(t->smoothing,o->vertical);
  o->vertical=store(ssx3_native_pc24_add_registers(incoming,retained));
 }else o->vertical=mul(t->decay,o->vertical);
 c->camera_position[2]=add(o->vertical,c->camera_position[2]);
 return ssx3_game_view_position_guard(o,up);
}
int ssx3_game_view_apply_target_height(struct ssx3_game_view_position *o,const struct ssx3_game_view_sample *s,const struct ssx3_game_view_target_height_tuning *t,const float up[4])
{
 int e=admit(o,s,t,up);if(e)return e;
 float excess=sub(s->speed,0x1.5b38e4p+10f);if(less(excess,0.0f))excess=0.0f;
 excess=mul(excess,0x1.0da242p-11f);if(greater(excess,1.0f))excess=1.0f;
 float second=s->mode1?o->stored_target_scalar:s->second_scalar;o->stored_target_scalar=second;
 double wanted=ssx3_native_pc24_mul_pair_extended(t->scalar_scale,s->scalar);
 double speed=ssx3_native_pc24_mul_pair_extended(excess,t->speed_scale);
 wanted=ssx3_native_pc24_add_registers(wanted,speed);
 double second_part=ssx3_native_pc24_mul_pair_extended(second,t->second_scale);
 wanted=ssx3_native_pc24_add_registers(wanted,second_part);
 float desired=store(ssx3_native_pc24_add_memory_extended(wanted,t->base));
 double incoming=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,t->smoothing),desired);
 double retained=ssx3_native_pc24_mul_pair_extended(t->smoothing,o->scalar_peak);
 o->scalar_peak=store(ssx3_native_pc24_add_registers(incoming,retained));
 struct ssx3_game_view_calculation *c=o->calculation;
 _mm_storeu_ps(c->target_position,_mm_add_ps(_mm_loadu_ps(c->target_position),_mm_mul_ps(_mm_loadu_ps(up),_mm_set1_ps(o->scalar_peak))));
 return ssx3_game_view_position_guard(o,up);
}
