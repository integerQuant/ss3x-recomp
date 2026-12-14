#include "player/spray/spray.h"
#include "player/spray/spray_internal.h"
#include "player/state/owner.h"
#include "player/state/process.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "physics/world/surface_properties.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float spray12_abs(float f){uint32_t u;memcpy(&u,&f,4);u&=UINT32_C(0x7fffffff);memcpy(&f,&u,4);return f;}
static double spray12_rng(struct ssx3_render_world *w,unsigned kind)
{
 uint32_t *s=&w->particle_inputs.lcg_state;
 uint32_t next=kind==1?*s*UINT32_C(0x1e29d5)+UINT32_C(0x43a4):kind==2?UINT32_C(0x3007c8)-*s*UINT32_C(0x1f55d7):*s*UINT32_C(0x18fcd)-UINT32_C(0x16af84);
 *s=(next&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 float f;memcpy(&f,s,4);return ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(f),1.0f);
}
static float spray12_random_range(struct ssx3_render_world *w,float low,float high)
{
 double span=ssx3_native_pc24_sub_extended(high,low),sample=spray12_rng(w,0);
 return ssx3_native_pc24_add_store(ssx3_native_pc24_mul_registers(span,sample),low);
}
static float spray12_clamp(float x,float upper)
{
 if(ssx3_native_original_compare_f32(x,0.0f)==SSX3_NUM_LESS)return 0.0f;
 if(ssx3_native_original_compare_f32(x,upper)==SSX3_NUM_GREATER)return upper;
 return x;
}
static float spray12_limit1(float x)
{ return ssx3_native_original_compare_f32(1.0f,x)==SSX3_NUM_LESS?1.0f:x; }
static __m128 spray12_cross(__m128 a,__m128 b)
{
 __m128 ay=_mm_shuffle_ps(a,a,_MM_SHUFFLE(3,0,2,1)),az=_mm_shuffle_ps(a,a,_MM_SHUFFLE(3,1,0,2));
 __m128 by=_mm_shuffle_ps(b,b,_MM_SHUFFLE(3,0,2,1)),bz=_mm_shuffle_ps(b,b,_MM_SHUFFLE(3,1,0,2));
 return _mm_sub_ps(_mm_mul_ps(ay,bz),_mm_mul_ps(by,az));
}
static float spray12_dot(__m128 a,__m128 b)
{
 __m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));
}
static float spray12_length(__m128 a)
{
 __m128 v=_mm_mul_ps(a,a);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 return _mm_cvtss_f32(_mm_sqrt_ps(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e))));
}
/* 141260 updates emitter 2 then emitter 1. */
int ssx3_player_spray_writer12(struct ssx3_player_spray *s,const struct ssx3_player *p,
 const struct ssx3_surface_properties *surface,struct ssx3_render_world *w,const struct ssx3_player_process *process)
{
 if(!s||!p||!surface||!w||!process||!s->preset)return EINVAL;
 const struct ssx3_player_spray_tuning *t=&w->player_effects_tuning.spray;
 const unsigned indices[2]={2,1};
 if(ssx3_native_original_compare_f32(s->maximum,0x1.bc71c8p+5f)==SSX3_NUM_GREATER&&!s->impact_flag){
  for(unsigned i=0;i<2;i++){
   __m128 point=_mm_loadu_ps(s->impact_point);
   if(s->mode==2){
    double jitter=ssx3_native_pc24_mul_extended(spray12_rng(w,2),110.0f);
    float a=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(jitter,55.0f));
    point=_mm_add_ps(point,_mm_setr_ps(a,a,0,0));
   }
   float f=spray12_limit1(ssx3_native_original_div_f32(s->speed,0x1.428f5cp+1f));
   f=ssx3_native_original_mul_f32(f,f);if(!surface->word64)f=ssx3_native_original_mul_f32(f,0x1.99999ap-2f);
   float g=spray12_limit1(ssx3_native_original_div_f32(s->maximum,0x1.a0aaacp+9f));
   double random=spray12_rng(w,1);
   float lo=ssx3_native_original_negate_f32(t->parameter_193c);
   double span=ssx3_native_pc24_sub_extended(t->parameter_193c,lo);
   float xy=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_registers(span,random),lo);
   float z=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(random,t->parameter_193c),0.0f);
   float weight=ssx3_native_original_mul_f32(g,f);
   __m128 variation=_mm_setr_ps(xy,xy,z,1.0f);
   __m128 velocity=_mm_add_ps(_mm_mul_ps(_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(s->impact_normal),_mm_set1_ps(t->parameter_1938)),variation),_mm_set1_ps(weight)),
                              _mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(t->parameter_1940)));
   float pos[4],vel[4];_mm_storeu_ps(pos,point);_mm_storeu_ps(vel,velocity);
   int e=ssx3_game_derived_particle_update(&s->emitter[indices[i]],pos,vel,s->rider_color,1,0x1.111112p-6f);if(e)return e;
  }
  return 0;
 }
 int enabled=(ssx3_native_original_compare_f32(surface->parameter70,0x1.47ae14p-7f)==SSX3_NUM_GREATER||
              ssx3_native_original_compare_f32(surface->parameter74,0x1.47ae14p-7f)==SSX3_NUM_GREATER);
 if(!s->tracks_active||!enabled){
  for(unsigned i=0;i<2;i++){int e=ssx3_game_derived_particle_update(&s->emitter[indices[i]],w->particle_zero_37e0a0,NULL,NULL,0,0x1.111112p-6f);if(e)return e;}
  return 0;
 }
 float d=spray12_abs(spray12_dot(_mm_loadu_ps(p->surface_lateral),_mm_loadu_ps(s->velocity)));
 double a=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(d),t->parameter_1950);
 float axis=ssx3_native_pc24_compare_registers(a,ssx3_native_pc24_load_extended(1.0f))==SSX3_NUM_LESS?ssx3_native_pc24_store_extended(a):1.0f;
 float steer=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(spray12_abs(s->bend),t->parameter_1958),t->parameter_195c),axis);
 steer=spray12_clamp(steer,1.0f);
 float turn=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(spray12_abs(p->channels[SSX3_PLAYER_BEND_284].current),0x1.99999ap-3f),3.0f));
 double wake_control=ssx3_native_pc24_sub_extended(spray12_abs(p->channels[SSX3_PLAYER_WAKE_2E4].current),0x1.99999ap-2f);
 if(ssx3_native_pc24_compare_registers(wake_control,ssx3_native_pc24_load_extended(turn))!=SSX3_NUM_LESS)turn=ssx3_native_pc24_store_extended(wake_control);
 int steering=ssx3_native_original_compare_f32(steer,turn)==SSX3_NUM_GREATER;
 float speed_gate=steering?ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(s->speed,0x1.15c71cp+9f),0x1.e61c72p+10f):
  ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(s->speed,0x1.a0aaacp+8f),0x1.a0aaacp+9f);
 float intensity=ssx3_native_original_mul_f32(spray12_clamp(speed_gate,0x1.333334p+0f),steering?steer:turn);
 __m128 normal=_mm_loadu_ps(p->surface_normal),side=spray12_cross(_mm_loadu_ps(s->basis2),normal);
 if(ssx3_native_original_compare_f32(s->bend,0.0f)==SSX3_NUM_LESS)side=_mm_sub_ps(_mm_loadu_ps(process->impact_zero_direction),side);
 for(unsigned i=0;i<2;i++){
  unsigned index=indices[i];float point[4],vel[4];memcpy(point,s->board_position,sizeof point);
  ssx3_player_spray_scatter(s,w,point);
  double sample=spray12_rng(w,0);
  double threshold=ssx3_native_pc24_mul_pair_extended(intensity,i?surface->parameter74:surface->parameter70);
  int active=ssx3_native_pc24_compare_registers(threshold,sample)==SSX3_NUM_GREATER;
  __m128 motion;
  const struct ssx3_player_board_wake *wake=&p->physics.effects.board_wake;
  if(steering&&surface->word78&&wake->used>0){
   if(!wake->lines||wake->capacity<1||wake->capacity>30||wake->used>wake->capacity||
      wake->cursor<0||wake->cursor>=wake->capacity||wake->tracks<1||wake->tracks>5)return ENODATA;
   const float *offset=wake->lines[wake->cursor].offsets[wake->tracks-1];
   __m128 history=_mm_setr_ps(offset[0],offset[1],offset[2],0.0f);
   float len=spray12_length(history);
   float k0=spray12_random_range(w,surface->parameter7c,surface->parameter80);
   float k1=spray12_random_range(w,-0.3f,0.5f);
   __m128 wobble=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(side,_mm_set1_ps(len)),_mm_set1_ps(k0)),_mm_set1_ps(k1));
   motion=_mm_add_ps(_mm_mul_ps(history,_mm_set1_ps(k0)),wobble);
   float lift=ssx3_native_original_mul_f32(len,t->parameter_1944);
   float k2=spray12_random_range(w,t->parameter_1948,t->parameter_194c);
   float k3=ssx3_native_original_mul_f32(k2,len);
   motion=_mm_add_ps(_mm_add_ps(motion,_mm_mul_ps(_mm_loadu_ps(s->basis2),_mm_set1_ps(k3))),_mm_mul_ps(normal,_mm_set1_ps(lift)));
  }else if(steering){
   const float *k=s->preset[index].extra;
   __m128 lateral=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(side,_mm_set1_ps(spray12_abs(s->bend))),_mm_set1_ps(k[3])),_mm_set1_ps(s->abs_speed));
   __m128 lift=_mm_mul_ps(_mm_mul_ps(normal,_mm_set1_ps(k[2])),_mm_set1_ps(s->abs_speed));
   motion=_mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(k[0])),_mm_mul_ps(normal,_mm_set1_ps(k[1]))),lift),lateral);
  }else{
   double r=spray12_rng(w,1);float lo=ssx3_native_original_negate_f32(t->parameter_1930);
   float xy=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_registers(ssx3_native_pc24_sub_extended(t->parameter_1930,lo),r),lo);
   float z=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(r,t->parameter_1930),0.0f);
   float scale=spray12_limit1(ssx3_native_original_div_f32(s->speed,1250.0f));
   __m128 jitter=_mm_mul_ps(_mm_setr_ps(xy,xy,z,1.0f),_mm_set1_ps(scale));
   __m128 lift=_mm_mul_ps(_mm_mul_ps(normal,_mm_set1_ps(t->parameter_1928)),_mm_set1_ps(scale));
   motion=_mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(t->parameter_192c)),lift),jitter);
  }
  _mm_storeu_ps(vel,motion);
  int e=ssx3_game_derived_particle_update(&s->emitter[index],point,vel,s->rider_color,(uint8_t)active,0x1.111112p-6f);if(e)return e;
 }
 return 0;
}
