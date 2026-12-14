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
static float spray3_abs(float f){uint32_t u;memcpy(&u,&f,4);u&=UINT32_C(0x7fffffff);memcpy(&f,&u,4);return f;}
static double spray3_random(struct ssx3_render_world *w)
{
 uint32_t *x=&w->particle_inputs.lcg_state;
 *x=((*x*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 float f;memcpy(&f,x,4);return ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(f),1.0f);
}
static float spray3_clamp(float v)
{
 if(ssx3_native_original_compare_f32(v,0.0f)==SSX3_NUM_LESS)return 0.0f;
 if(ssx3_native_original_compare_f32(v,1.0f)==SSX3_NUM_GREATER)return 1.0f;
 return v;
}
static __m128 spray3_cross(__m128 a,__m128 b)
{
 __m128 ay=_mm_shuffle_ps(a,a,_MM_SHUFFLE(3,0,2,1)),az=_mm_shuffle_ps(a,a,_MM_SHUFFLE(3,1,0,2));
 __m128 by=_mm_shuffle_ps(b,b,_MM_SHUFFLE(3,0,2,1)),bz=_mm_shuffle_ps(b,b,_MM_SHUFFLE(3,1,0,2));
 return _mm_sub_ps(_mm_mul_ps(ay,bz),_mm_mul_ps(by,az));
}
/* 140E90: update emitter 3, including both RNG gates and inactive track. */
int ssx3_player_spray_writer3(struct ssx3_player_spray *s,const struct ssx3_player *p,
 const struct ssx3_surface_properties *surface,struct ssx3_render_world *w,const struct ssx3_player_process *process)
{
 if(!s||!p||!surface||!w||!process||!s->preset)return EINVAL;
 if(!s->tracks_active)
  return ssx3_game_derived_particle_update(&s->emitter[3],s->board_position,NULL,NULL,0,0x1.111112p-6f);
 double gate_draw=spray3_random(w);
 if(ssx3_native_pc24_compare_registers(gate_draw,ssx3_native_pc24_load_extended(surface->parameter6c))!=SSX3_NUM_LESS)
  return ssx3_game_derived_particle_update(&s->emitter[3],s->board_position,NULL,NULL,0,0x1.111112p-6f);
 float point[4],velocity[4];
 _mm_storeu_ps(point,_mm_add_ps(_mm_loadu_ps(s->board_position),_mm_mul_ps(_mm_loadu_ps(s->basis1),_mm_set1_ps(15.0f))));
 ssx3_player_spray_scatter(s,w,point);
 __m128 v=_mm_mul_ps(_mm_loadu_ps(p->surface_lateral),_mm_loadu_ps(s->velocity));
 v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
 float dot=spray3_abs(_mm_cvtss_f32(v));const struct ssx3_player_spray_tuning *t=&w->player_effects_tuning.spray;
 double factor=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(dot),t->parameter_1950);
 float axis=ssx3_native_pc24_compare_registers(factor,ssx3_native_pc24_load_extended(1.0f))==SSX3_NUM_LESS?
  ssx3_native_pc24_store_extended(factor):1.0f;
 double bend=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(spray3_abs(s->bend),t->parameter_1958),t->parameter_195c);
 float drive=ssx3_native_pc24_add_store(bend,axis);
 float ctrl=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_sub_extended(spray3_abs(p->channels[SSX3_PLAYER_BEND_284].current),0x1.99999ap-3f),3.0f));
 float target=ssx3_native_original_mul_f32(spray3_clamp(ctrl),t->parameter_1934);
 float probability=spray3_clamp(drive);
 if(ssx3_native_original_compare_f32(probability,target)!=SSX3_NUM_GREATER)probability=target;
 double speed=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(s->speed),0x1.26e978p-5f);
 speed=ssx3_native_pc24_sub_memory_extended(speed,20.0f);
 float speed_gate=ssx3_native_pc24_div_store(speed,60.0f);
 probability=ssx3_native_original_mul_f32(spray3_clamp(speed_gate),probability);
 double draw=spray3_random(w);
 int active=ssx3_native_pc24_compare_registers(draw,ssx3_native_pc24_load_extended(probability))==SSX3_NUM_LESS;
 __m128 normal=_mm_loadu_ps(p->surface_normal),side=spray3_cross(_mm_loadu_ps(s->basis2),normal);
 if(ssx3_native_original_compare_f32(s->bend,0.0f)==SSX3_NUM_LESS)
  side=_mm_sub_ps(_mm_loadu_ps(process->impact_zero_direction),side);
 const float *k=s->preset[3].extra;
 __m128 lateral=_mm_mul_ps(_mm_mul_ps(side,_mm_set1_ps(k[3])),_mm_set1_ps(s->abs_speed));
 __m128 lift=_mm_mul_ps(_mm_mul_ps(normal,_mm_set1_ps(k[2])),_mm_set1_ps(s->abs_speed));
 __m128 base=_mm_mul_ps(normal,_mm_set1_ps(k[1]));
 __m128 motion=_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(k[0]));
 motion=_mm_add_ps(_mm_add_ps(_mm_add_ps(motion,base),lift),lateral);_mm_storeu_ps(velocity,motion);
 return ssx3_game_derived_particle_update(&s->emitter[3],point,velocity,s->rider_color,(uint8_t)active,0x1.111112p-6f);
}
