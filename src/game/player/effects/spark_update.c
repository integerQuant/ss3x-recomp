#include "player/effects/spark.h"
#include "player/state/owner.h"
#include "player/physics/physics.h"
#include "physics/world/surface_properties.h"
#include "services/process/game_loop.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "player/effects/effect_process.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/particles.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

static double spark_random_fraction(uint32_t *state,int alternate)
{
 *state=(alternate?(*state*UINT32_C(0x1e29d5)+UINT32_C(0x43a4)):
  (*state*UINT32_C(0x18fcd)-UINT32_C(0x16af84)))&UINT32_C(0x7fffff);
 *state|=UINT32_C(0x3f800000);
 float v;memcpy(&v,state,sizeof v);
 return ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(v),1.0f);
}

/* 13A220: source-ordered curve advance, emitter and board Spark updates. */
int ssx3_player_spark_update(struct ssx3_player_spark *s,struct ssx3_player *p,
 const struct ssx3_player_spark_tuning *t,struct ssx3_render_world *world,
 const struct ssx3_native_game_loop *loop,const struct ssx3_surface_properties_cache *surfaces,
 const struct ssx3_player_effect_process *process)
{
 if(!s||!p||!t||!world||!loop||!surfaces||!surfaces->rows||!process||!s->board_spark||!s->emitter)return EINVAL;
 int32_t material=p->surface_material_index;if(material<0||material>=SSX3_SURFACE_PROPERTY_COUNT)return ERANGE;
 float delta=ssx3_native_original_div_f32(1.0f,ssx3_native_original_i32_f32(loop->frequency));
 /* 13AB8E draws this curve only under flags[0]; that same update has
  * fully overwritten its target/motion/color vectors at13A867..13AA0B.
  * Before then its native internal backing is unobserved. Original1C89D0
  * still advances elapsed/origin and the real random cursor while idle. */
 int e=ssx3_particle_curve_advance_loop(s->board_spark,delta);if(e)return e;
 /* +6C reconfiguration invokes the real virtual emitter setup. */
 if(s->enabled) {
  if(!world->renderer||!world->renderer->globals||!s->emitter->base||!s->emitter_data)return ENODATA;
  float selector;memcpy(&selector,&s->emitter->base->curve.random_cursor,sizeof selector);
  if(!ssx3_menu_particle_effect_configure(s->emitter->base,s->emitter_data,selector,
     world->identity_matrix,world->zero_vector,&world->renderer->globals->default_state,&world->random))return EIO;
  s->enabled=1;
 }

 s->flags[0]=s->flags[1]=s->flags[2]=0;
 __m128 v=_mm_loadu_ps(p->velocity),sq=_mm_mul_ps(v,v);
 __m128 pair=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(_mm_add_ps(pair,_mm_shuffle_ps(pair,pair,0x4e))));
 float limit;uint32_t bits=0x438ae38e;memcpy(&limit,&bits,sizeof limit);
 if(ssx3_native_original_compare_f32(speed,limit)==SSX3_NUM_GREATER){
  if(surfaces->rows[material].word8c){s->flags[0]=1;if(p->physics.mode==4)s->flags[1]=1;}
  if(material==9||(p->physics.mode==4&&surfaces->rows[material].word88))s->flags[2]=1;
 }
 _mm_storeu_ps(s->orientation,_mm_add_ps(_mm_loadu_ps(p->surface_contact_position),_mm_mul_ps(v,_mm_set1_ps(0.01f))));
 if(s->flags[2]) {
  float color[4],velocity[4];float cap=0.6f;
  if(material==9){
   const float c[4]={0x1.b98c7ep-3f,0x1.70a3d8p-3f,0x1.189374p-3f,1.0f};
   memcpy(color,c,sizeof c);cap=0.1f;
  } else {
   if(p->selection_index<0||p->selection_index>=8)return ERANGE;
   const float *argb=process->records[p->selection_index].color;
   __m128 c=_mm_setr_ps(argb[1],argb[2],argb[3],argb[0]);
   _mm_storeu_ps(color,_mm_mul_ps(c,_mm_set1_ps(2.0f)));color[3]=1.0f;
  }
  __m128 forward=_mm_mul_ps(_mm_loadu_ps(p->transform),_mm_set1_ps(speed));
  forward=_mm_mul_ps(forward,_mm_set1_ps(t->forward_scale));
  double draw=spark_random_fraction(&world->particle_inputs.lcg_state,0);
  float sample=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_extended(draw,2.0f),0.0f));
  __m128 correction=_mm_mul_ps(forward,_mm_set1_ps(sample));
  __m128 current=_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(t->velocity_scale));
  current=_mm_add_ps(current,forward);current=_mm_sub_ps(current,correction);
  _mm_storeu_ps(velocity,current);
  double rate=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(speed),0x1.a0aaacp+10f);
  float threshold=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(rate,0.1f));
  enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(threshold,cap);
  if(cmp==SSX3_NUM_GREATER||cmp==SSX3_NUM_UNORDERED)threshold=cap;
  double choice=spark_random_fraction(&world->particle_inputs.lcg_state,0);
  uint8_t active=ssx3_native_pc24_compare_registers(choice,ssx3_native_pc24_load_extended(threshold))==SSX3_NUM_LESS;
  e=ssx3_game_derived_particle_update(s->emitter,s->orientation,velocity,color,active,0x1.111112p-6f);
 } else e=ssx3_game_derived_particle_update(s->emitter,s->orientation,NULL,NULL,0,0x1.111112p-6f);
 if(e)return e;
 if(s->flags[0]) {
  if(!p->scene_lifetime)return ENODATA;
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
  int32_t bone=p->load_prefix.binding.board_child;
  if(!scene||!scene->scaled_pose||bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
  const float *mat=scene->scaled_pose[bone];
  float start[4],end[4],zero[4]={0,0,0,0};
  if(t->force_color_190||t->force_color_194||
     ssx3_native_original_compare_f32(p->effect_intensity_35c,0.0f)==SSX3_NUM_GREATER) {
   const float a[4]={255,0,255,153},b[4]={255,0,255,102};
   memcpy(start,a,sizeof a);memcpy(end,b,sizeof b);
  } else {
   const float a[4]={77,77,255,153},b[4]={255,51,51,102};
   memcpy(start,a,sizeof a);memcpy(end,b,sizeof b);
  }
  ssx3_particle_curve_set_color(s->board_spark,start,end,zero,zero,0x1.8d4fep-3f);
  const float motion[4]={0,0,400,0},ma[4]={600,0,0,0},mb[4]={0,600,0,0},mc[4]={0,0,600,0};
  ssx3_particle_curve_set_motion_direct(s->board_spark,motion,ma,mb,mc);
  float a[4],b[4];
  _mm_storeu_ps(a,_mm_mul_ps(_mm_loadu_ps(mat),_mm_set1_ps(p->physics.mode==4?10.0f:90.0f)));
  _mm_storeu_ps(b,_mm_mul_ps(_mm_loadu_ps(mat+8),_mm_set1_ps(p->physics.mode==4?10.0f:15.0f)));
  ssx3_particle_curve_set_target_direct(s->board_spark,s->orientation,a,b);
 }
 if(s->flags[1]) {
  uint32_t *rng=&world->particle_inputs.lcg_state;
  double sample=spark_random_fraction(rng,0);
  if(ssx3_native_pc24_compare_registers(sample,ssx3_native_pc24_load_extended(0.7f))==SSX3_NUM_GREATER){
   for(unsigned i=0;i<3;i++){
    sample=spark_random_fraction(rng,0);
    s->spark_size[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_extended(sample,10.0f),20.0f));
    sample=spark_random_fraction(rng,1);
    float offset=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_mul_extended(sample,8.0f),4.0f));
    _mm_storeu_ps(s->spark_position[i],_mm_add_ps(_mm_loadu_ps(s->orientation),_mm_setr_ps(offset,offset,offset,0.0f)));
   }
   return 0;
  }
 }
 s->flags[1]=0;return 0;
}
