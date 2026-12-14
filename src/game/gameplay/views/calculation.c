#include "gameplay/views/calculation.h"
#include "player/state/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/scenes/direction.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static __m128 squared_length(__m128 v)
{
 __m128 a=_mm_mul_ps(v,v),b=_mm_shuffle_ps(a,a,0xb1);
 a=_mm_add_ps(a,b);b=_mm_shuffle_ps(a,a,0x4e);return _mm_add_ps(a,b);
}
static float interpolate_ratio(float low,float high,float value)
{
 enum ssx3_numeric_order a=ssx3_native_original_compare_f32(value,low);
 if(a==SSX3_NUM_LESS)return 0.0f;
 enum ssx3_numeric_order b=ssx3_native_original_compare_f32(value,high);
 if(b==SSX3_NUM_GREATER)return 1.0f;
 double n=ssx3_native_pc24_sub_extended(value,low);
 double d=ssx3_native_pc24_sub_extended(high,low);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(n,d));
}
int ssx3_game_view_calculate_velocity(struct ssx3_game_view_calculation *o,
 const struct ssx3_game_view_velocity_tuning *t,const float zero[4],
 const float refinement[4],const float half[4],struct ssx3_game_view_sample *out)
{
 if(!o||!o->target.player||!t||!zero||!refinement||!half||!out)return EINVAL;
 struct ssx3_player *p=o->target.player;
 struct ssx3_menu_mesh_scene *scene=p->scene_lifetime?
  ssx3_menu_scene_lifetime_scene(p->scene_lifetime):p->scene_load.scene;
 int32_t head=p->load_prefix.binding.head;
 if(!scene||!scene->bone_transforms||head<0||(size_t)head>=scene->pose_count)return ENODATA;
 int32_t mode=ssx3_player_physics_mode(&p->physics);
 __m128 velocity=_mm_loadu_ps(p->velocity);
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(squared_length(velocity)));
 if(ssx3_native_original_compare_f32(speed,0x1.bc71c8p+4f)==SSX3_NUM_LESS)
  velocity=_mm_loadu_ps(o->previous_velocity);
 _mm_storeu_ps(o->previous_velocity,velocity);
 float horizontal[4],delta[4],normalized[4];
 _mm_storeu_ps(horizontal,velocity);horizontal[2]=0.0f;
 _mm_storeu_ps(delta,_mm_sub_ps(velocity,_mm_loadu_ps(horizontal)));
 __m128 length2=squared_length(velocity);
 float length_squared=_mm_cvtss_f32(length2);
 enum ssx3_numeric_order positive=ssx3_native_original_compare_f32(length_squared,0.0f);
 if(positive==SSX3_NUM_GREATER){
  __m128 inverse=_mm_rsqrt_ps(length2);
  __m128 factor=_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(refinement),
   _mm_mul_ps(_mm_mul_ps(length2,inverse),inverse)),inverse),_mm_loadu_ps(half));
  _mm_storeu_ps(normalized,_mm_mul_ps(factor,velocity));
 }else memcpy(normalized,zero,sizeof normalized);
 uint32_t bits;memcpy(&bits,&normalized[2],4);bits&=0x7fffffffu;
 float elevation;memcpy(&elevation,&bits,4);
 int alt=p->surface_material_index==2||p->surface_material_index==3||p->surface_material_index==13;
 float lo=alt?t->alternate_low_factor:t->low_factor;
 float hi=alt?t->alternate_high_factor:t->high_factor;
 float lower=alt?t->alternate_low_threshold:t->low_threshold;
 float upper=alt?t->alternate_high_threshold:t->high_threshold;
 float ratio=interpolate_ratio(lower,upper,elevation);
 double change=ssx3_native_pc24_sub_extended(hi,lo);
 change=ssx3_native_pc24_mul_extended(change,ratio);
 float blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(change,lo));
 if(mode==1){
  float horizontal_speed=_mm_cvtss_f32(_mm_sqrt_ps(squared_length(_mm_loadu_ps(horizontal))));
  if(ssx3_native_original_compare_f32(horizontal_speed,0x1.bc71c8p+4f)==SSX3_NUM_LESS)
   memcpy(horizontal,o->previous_horizontal,sizeof horizontal);
 }
 float remaining=ssx3_native_original_sub_f32(1.0f,blend);
 __m128 smoothed=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(o->previous_horizontal),_mm_set1_ps(blend)),
                             _mm_mul_ps(_mm_loadu_ps(horizontal),_mm_set1_ps(remaining)));
 _mm_storeu_ps(o->previous_horizontal,smoothed);
 _mm_storeu_ps(out->velocity,_mm_add_ps(smoothed,_mm_loadu_ps(delta)));
 memcpy(out->camera_position,o->camera_position,sizeof out->camera_position);
 memcpy(out->head_position,scene->bone_transforms[head],sizeof out->head_position);
 out->physics_mode=mode;out->mode2=mode==2;out->mode5=mode==5;
 out->mode1=mode==1;out->mode4=mode==4;
 out->speed=_mm_cvtss_f32(_mm_sqrt_ps(squared_length(_mm_loadu_ps(out->velocity))));
 out->scalar=p->camera_scalar_368;out->second_scalar=p->channels[SSX3_PLAYER_CAMERA_290].current;
 enum ssx3_numeric_order scalar=ssx3_native_original_compare_f32(out->scalar,0.0f);
 if(scalar==SSX3_NUM_GREATER){
  double v=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(out->scalar),1.0f);
  out->half_scalar=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(v,0.5f));
 }else out->half_scalar=0.0f;
 o->published_scalar=out->scalar;o->published_half_scalar=out->half_scalar;
 o->published_mode5=out->mode5;return 0;
}

void ssx3_game_view_update_fade(struct ssx3_game_view_calculation *o,struct ssx3_game_view_sample *sample)
{
 if(sample->mode5){o->fade_ticks=0;sample->fade=1.0f;return;}
 if(o->fade_ticks<820)o->fade_ticks++;
 if(o->fade_ticks<120){sample->fade=1.0f;return;}
 float count=ssx3_native_original_i32_f32(o->fade_ticks);
 double v=ssx3_native_pc24_sub_extended(count,120.0f);
 v=ssx3_native_pc24_divide_memory(v,700.0f);
 float fade=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,1.0f));
 sample->fade=ssx3_native_original_compare_f32(fade,0.0f)==SSX3_NUM_LESS?0.0f:fade;
}
void ssx3_game_view_update_mode1(struct ssx3_game_view_calculation *o,
 const struct ssx3_game_view_sample *sample,uint32_t tick)
{
 if(sample->mode1){
  if(!o->mode1_entered){
   if(ssx3_native_original_compare_f32(sample->speed,0.0f)==SSX3_NUM_GREATER){
    __m128 v=_mm_loadu_ps(sample->velocity),length=_mm_sqrt_ps(squared_length(v));
    __m128 reciprocal=_mm_rcp_ps(length);
    __m128 norm=_mm_mul_ps(v,_mm_sub_ps(_mm_add_ps(reciprocal,reciprocal),
     _mm_mul_ps(_mm_mul_ps(length,reciprocal),reciprocal)));
    float components[4];_mm_storeu_ps(components,norm);
    if(ssx3_native_original_compare_f32(components[2],0.85f)==SSX3_NUM_GREATER&&
       ssx3_native_original_compare_f32(o->target.player->surface_previous_normal[2],0.1f)==SSX3_NUM_LESS){
     o->mode1_triggered=1;o->mode1_elapsed_22c=0.0f;
    }
   }
   o->mode1_entered=1;
   uint32_t bits=tick-(uint32_t)o->last_mode1_tick;int32_t elapsed;memcpy(&elapsed,&bits,4);
   if(!o->mode1_suppress_delay&&elapsed>30)o->mode1_delay=15;
  }
  memcpy(&o->last_mode1_tick,&tick,4);
 }else if(o->mode1_entered){o->mode1_entered=0;o->mode1_triggered=0;o->mode1_aux=0;}
}
void ssx3_game_view_capture_target(struct ssx3_game_view_calculation *o,
 const struct ssx3_game_view_sample *sample)
{memcpy(o->target_position,sample->head_position,sizeof o->target_position);}

/* 62A00: the three five-cell histories and cursor are the real camera
 * filter. No frame or elapsed time is fabricated here. */
static float heading_filter(struct ssx3_game_view_filter *f,float input)
{
 int index=f->cursor,previous=(index+4)%5;
 float delta=ssx3_native_original_sub_f32(input,f->outputs[previous]);
 float sum=0.0f;
 for(unsigned i=0;i<5;i++)sum=ssx3_native_original_add_f32(sum,f->errors[i]);
 double d=ssx3_native_pc24_sub_extended(f->inputs[previous],input);
 d=ssx3_native_pc24_mul_extended(d,f->derivative);
 double integral=ssx3_native_pc24_mul_pair_extended(sum,f->integral);
 d=ssx3_native_pc24_add_registers(d,integral);
 double proportional=ssx3_native_pc24_mul_pair_extended(delta,f->proportional);
 d=ssx3_native_pc24_add_registers(d,proportional);
 float output=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(d,f->outputs[previous]));
 f->inputs[index]=input;f->outputs[index]=output;
 f->errors[index]=ssx3_native_original_sub_f32(input,output);
 f->cursor=(index+1)%5;return output;
}
static __m128 normalize_11290(__m128 v)
{
 __m128 length=_mm_sqrt_ps(squared_length(v));
 __m128 r=_mm_rcp_ps(length);
 return _mm_mul_ps(v,_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(length,r),r)));
}
int ssx3_game_view_update_heading(struct ssx3_game_view_calculation *o,
 struct ssx3_game_view_sample *sample,const struct ssx3_game_view_heading_tuning *t)
{
 if(!o||!sample||!t||!o->target.player)return EINVAL;
 __m128 result=_mm_loadu_ps(o->heading);
 if(ssx3_native_original_compare_f32(sample->speed,0x1.bc71c8p+4f)==SSX3_NUM_GREATER){
  if(o->heading_filter.cursor<0||o->heading_filter.cursor>=5)return EINVAL;
  __m128 current=_mm_loadu_ps(o->target.player->velocity);
  if(ssx3_native_original_compare_f32(_mm_cvtss_f32(squared_length(current)),1.0f)==SSX3_NUM_LESS)
   current=_mm_loadu_ps(o->previous_fast_velocity);
  _mm_storeu_ps(o->previous_fast_velocity,current);
  float angle=ssx3_menu_direction_angle_between(o->heading,o->previous_fast_velocity);
  angle=ssx3_native_original_sub_f32(angle,t->dead_angle);
  if(ssx3_native_original_compare_f32(angle,0.0f)==SSX3_NUM_LESS)angle=0.0f;
  float ratio=ssx3_native_original_div_f32(heading_filter(&o->heading_filter,angle),t->angle_scale);
  if(ssx3_native_original_compare_f32(ratio,0.0f)==SSX3_NUM_LESS)ratio=0.0f;
  else if(ssx3_native_original_compare_f32(ratio,1.0f)==SSX3_NUM_GREATER)ratio=1.0f;
  double span=ssx3_native_pc24_sub_extended(t->max_blend,t->min_blend);
  double reverse=ssx3_native_pc24_sub_extended(1.0f,ratio);
  float blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
   ssx3_native_pc24_mul_registers(span,reverse),t->min_blend));
  int32_t kind=o->target.player->surface_kind;
  if(kind>=11&&kind<=13){
   blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(blend)));
   blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(blend)));
  }
  float inv=ssx3_native_original_div_f32(1.0f,sample->speed);
  __m128 desired=_mm_mul_ps(_mm_loadu_ps(sample->velocity),_mm_set1_ps(inv));
  float remaining=ssx3_native_original_sub_f32(1.0f,blend);
  result=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(o->heading),_mm_set1_ps(blend)),
                    _mm_mul_ps(desired,_mm_set1_ps(remaining)));
  _mm_storeu_ps(o->heading,result);
 }
 _mm_storeu_ps(sample->direction,normalize_11290(result));return 0;
}
