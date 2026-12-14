#include "player/spray/spray.h"
#include "player/state/owner.h"
#include "physics/world/surface_properties.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float clamp01(float x)
{
 if(ssx3_native_original_compare_f32(x,0.0f)==SSX3_NUM_LESS)return 0;
 if(ssx3_native_original_compare_f32(x,1.0f)==SSX3_NUM_GREATER)return 1;
 return x;
}
/* 1423A0: chooses the heavy/light impact track and retires the other. */
int ssx3_player_spray_writer56(struct ssx3_player_spray *s,const struct ssx3_player *p,
 const struct ssx3_surface_properties *surface,struct ssx3_render_world *w,
 const struct ssx3_game_splash_views *views,const struct ssx3_splash_tuning *st,const struct ssx3_player_spray_tuning *t)
{
 if(!s||!p||!surface||!w||!t)return EINVAL;
 if(ssx3_native_original_compare_f32(s->maximum,0x1.bc71c8p+4f)!=SSX3_NUM_GREATER||!surface->word60){
  int e=ssx3_game_derived_particle_update(&s->emitter[6],s->board_position,NULL,NULL,0,0x1.111112p-6f);if(e)return e;
  e=ssx3_game_derived_particle_update(&s->emitter[5],s->board_position,NULL,NULL,0,0x1.111112p-6f);if(e)return e;
  s->maximum=0;return 0;
 }
 int selected=6,other=5;
 if(surface->word64&&ssx3_native_original_compare_f32(s->maximum,0x1.15c71cp+8f)==SSX3_NUM_GREATER){
  selected=5;other=6;
  if(!p->effect_owner_active){int e=ssx3_splash_impact_all(views,st,s->maximum,s->impact_point);if(e)return e;}
 }
 float offset=selected==6?20.0f:45.0f;
 float point[4];_mm_storeu_ps(point,_mm_add_ps(_mm_loadu_ps(s->impact_point),_mm_mul_ps(_mm_loadu_ps(s->impact_normal),_mm_set1_ps(offset))));
 float impact=clamp01(ssx3_native_original_div_f32(s->maximum,0x1.a0aaacp+11f));
 float weight=selected==6?0.5f:1.0f;
 if(ssx3_native_original_compare_f32(s->timer_10,1.0f)==SSX3_NUM_LESS||selected==5){
  double next=ssx3_native_pc24_mul_pair_extended(impact,weight);
  if(s->mode==2){if(ssx3_native_original_compare_f32(s->timer_10,2.0f)==SSX3_NUM_LESS)next=ssx3_native_pc24_add_registers(next,next);else goto timer_done;}
  else if(!s->impact_flag){if(ssx3_native_original_compare_f32(s->timer_10,1.5f)==SSX3_NUM_LESS)next=ssx3_native_pc24_mul_extended(next,1.5f);else goto timer_done;}
  else if(ssx3_native_original_compare_f32(s->timer_10,1.0f)!=SSX3_NUM_LESS)goto timer_done;
  float v=ssx3_native_pc24_add_store(next,s->timer_10);
  s->timer_10=ssx3_native_original_compare_f32(v,t->timer_scale)==SSX3_NUM_GREATER?t->timer_scale:v;
 }
timer_done:;
 float spread=surface->word64&&s->initial_flag?60.0f:25.0f;
 uint32_t *rng=&w->particle_inputs.lcg_state;
 *rng=((UINT32_C(0x3007c8)-(*rng*UINT32_C(0x1f55d7)))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 float draw;memcpy(&draw,rng,4);draw=ssx3_native_original_sub_f32(draw,1.0f);
 float low=ssx3_native_original_negate_f32(spread);
 float jitter=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(spread,low),draw),low);
 _mm_storeu_ps(point,_mm_add_ps(_mm_loadu_ps(point),_mm_setr_ps(jitter,jitter,0.0f,0.0f)));
 __m128 velocity=_mm_loadu_ps(p->velocity),normal=_mm_loadu_ps(p->surface_normal);
 __m128 v=_mm_mul_ps(velocity,normal);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
 float projection=ssx3_native_original_mul_f32(_mm_cvtss_f32(v),0.75f);
 __m128 motion=_mm_sub_ps(velocity,_mm_mul_ps(normal,_mm_set1_ps(projection)));
 motion=_mm_mul_ps(motion,_mm_set1_ps(s->impact_flag?0.3f:0.4f));float vel[4];_mm_storeu_ps(vel,motion);
 float target=s->impact_flag?0.5f:1.0f;
 if(ssx3_native_original_compare_f32(target,s->phase_130)==SSX3_NUM_GREATER)s->phase_130=target;
 else{double a=ssx3_native_pc24_mul_pair_extended(s->phase_130,0.8f),b=ssx3_native_pc24_mul_pair_extended(target,0.2f);s->phase_130=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(a,b));}
 float color[4];memcpy(color,s->rider_color,sizeof color);color[3]=s->phase_130;
 int e=ssx3_game_derived_particle_update(&s->emitter[selected],point,vel,color,1,0x1.111112p-6f);if(e)return e;
 e=ssx3_game_derived_particle_update(&s->emitter[other],s->impact_point,NULL,NULL,0,0x1.111112p-6f);if(e)return e;
 if(ssx3_native_original_compare_f32(s->maximum,0x1.4d5556p+6f)==SSX3_NUM_LESS)s->maximum=0;
 else{float decay=surface->parameter68;if(!s->initial_flag)decay=ssx3_native_original_mul_f32(decay,0.4f);s->maximum=ssx3_native_original_mul_f32(decay,s->maximum);}
 return 0;
}
