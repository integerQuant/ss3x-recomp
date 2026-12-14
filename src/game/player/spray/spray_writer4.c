#include "player/spray/spray.h"
#include "player/state/owner.h"
#include "player/animation/process.h"
#include "frontend/animation/owner.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_lifetime.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "player/effects/effect_process.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static __m128 transform(const float *m,float x,float y,float z,float w)
{
 __m128 a=_mm_mul_ps(_mm_loadu_ps(m+4),_mm_set1_ps(y));
 a=_mm_add_ps(a,_mm_mul_ps(_mm_loadu_ps(m),_mm_set1_ps(x)));
 a=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(m+8),_mm_set1_ps(z)),a);
 return _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(m+12),_mm_set1_ps(w)),a);
}
/* 141F90: head emitter, with live scene weather, animation and renderer RNG. */
int ssx3_player_spray_writer4(struct ssx3_player_spray *s,const struct ssx3_player *p,
 const struct ssx3_animation_process *animations,struct ssx3_render_world *world,const struct ssx3_player_spray_tuning *t)
{
 if(!s||!p||!world||!t||!s->preset||!p->scene_lifetime)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 int32_t bone=p->load_prefix.binding.head;
 if(!scene||!scene->pose_current||bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 const float *mat=scene->pose_current[bone];float position[4];_mm_storeu_ps(position,transform(mat,-3.0f,0,4.0f,1.0f));
 if(ssx3_native_original_compare_f32(s->abs_speed,0x1.15c71cp+10f)==SSX3_NUM_GREATER){
  s->emission_accumulator=0;return ssx3_game_derived_particle_update(&s->emitter[4],position,NULL,NULL,0,0x1.111112p-6f);
 }
 const struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;uint32_t category;
 if(!animations||!a||!ssx3_animation_process_category(animations,a,2,&category))return ENODATA;
 float target=category==30?1.0f:0.0f;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(target,s->value_28);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)s->value_28=ssx3_native_original_sub_f32(s->value_28,0x1.b4e81ep-10f);else s->value_28=target;
 s->toggle_elapsed=ssx3_native_original_add_f32(s->toggle_elapsed,0x1.111112p-6f);
 order=ssx3_native_original_compare_f32(s->toggle_elapsed,s->toggle_period);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED){
  s->toggle_active=!s->toggle_active;s->toggle_elapsed=0;
  if(s->toggle_active)s->toggle_period=0.4f;
  else{double x=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(1.0f),s->value_28);
   s->toggle_period=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(x,0.6f),0.4f);}
 }
 if(p->selection_index<0||p->selection_index>=8)return ERANGE;
 const struct ssx3_player_effect_setting *setting=world->player_effects.records[p->selection_index].settings[8];
 if(!setting||setting->kind!=12||!setting->world)return ENODATA;
 double x=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(setting->current[5]),5.0f);
 x=ssx3_native_pc24_divide_memory(x,25.0f);
 float factor=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(x,1.0f));
 x=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(s->value_28),0.5f);
 float alpha=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(x,factor));
 if(ssx3_native_original_compare_f32(alpha,0.0f)==SSX3_NUM_LESS)alpha=0;
 else if(ssx3_native_original_compare_f32(alpha,2.0f)==SSX3_NUM_GREATER)alpha=2;
 if(!s->toggle_active||ssx3_native_original_compare_f32(alpha,0x1.47ae14p-6f)!=SSX3_NUM_GREATER){
  s->emission_accumulator=0;return ssx3_game_derived_particle_update(&s->emitter[4],position,NULL,NULL,0,0x1.111112p-6f);
 }
 uint32_t *rng=&world->particle_inputs.lcg_state;
 *rng=((*rng*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 float draw;memcpy(&draw,rng,4);
 double frac=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(draw),1.0f);
 double rate=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_extended(frac,6.0f),18.0f);
 rate=ssx3_native_pc24_mul_extended(rate,0x1.111112p-6f);
 s->emission_accumulator=ssx3_native_pc24_add_store(rate,s->emission_accumulator);
 if(ssx3_native_original_compare_f32(s->emission_accumulator,1.0f)!=SSX3_NUM_GREATER)
  return ssx3_game_derived_particle_update(&s->emitter[4],position,NULL,NULL,0,0x1.111112p-6f);
 s->emission_accumulator=ssx3_native_original_sub_f32(s->emission_accumulator,1.0f);
 __m128 normal=_mm_loadu_ps(p->surface_normal);
 __m128 v=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(s->preset[4].extra[0])),_mm_mul_ps(normal,_mm_set1_ps(s->preset[4].extra[1])));
 __m128 extra=_mm_mul_ps(normal,_mm_set1_ps(s->preset[4].extra[2]));extra=_mm_mul_ps(extra,_mm_set1_ps(s->abs_speed));v=_mm_add_ps(v,extra);
 float rotated[16];memcpy(rotated,mat,sizeof rotated);memcpy(rotated+12,world->homogeneous_origin,16);
 v=_mm_add_ps(v,transform(rotated,t->parameter_1960,0,0,1));float velocity[4];_mm_storeu_ps(velocity,v);
 const float color[4]={1,1,1,alpha};
 return ssx3_game_derived_particle_update(&s->emitter[4],position,velocity,color,1,0x1.111112p-6f);
}
