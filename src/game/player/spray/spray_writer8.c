#include "player/spray/spray.h"
#include "player/spray/spray_internal.h"
#include "player/spray/spray_internal.h"
#include "player/state/owner.h"
#include "physics/world/surface_properties.h"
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
/* 142D40: surface-driven rise and airborne decay of the real emitter. */
int ssx3_player_spray_writer8(struct ssx3_player_spray *s,const struct ssx3_player *p,
 const struct ssx3_surface_properties *surface,struct ssx3_render_world *w)
{
 if(!s||!p||!surface||!w||!s->preset)return EINVAL;
 int rising=0;
 if(s->tracks_active&&ssx3_native_original_compare_f32(surface->parameter5c,0x1.47ae14p-7f)!=SSX3_NUM_LESS){
  float next=ssx3_native_original_add_f32(s->value_1c,0x1.47ae16p-7f);
  s->value_1c=ssx3_native_original_compare_f32(surface->parameter5c,next)==SSX3_NUM_LESS?surface->parameter5c:next;rising=1;
 }else{
  float next=ssx3_native_original_sub_f32(s->value_1c,0x1.111112p-6f);
  s->value_1c=ssx3_native_original_compare_f32(next,0.0f)==SSX3_NUM_LESS?0.0f:next;
 }
 if((!s->tracks_active&&ssx3_native_original_compare_f32(p->velocity[2],-0x1.a0aaacp+11f)==SSX3_NUM_LESS)||
    ssx3_native_original_compare_f32(s->abs_speed,0x1.15c71cp+8f)==SSX3_NUM_LESS)s->value_1c=0;
 if(rising||ssx3_native_original_compare_f32(s->value_1c,0.0f)!=SSX3_NUM_GREATER)
  return ssx3_game_derived_particle_update(&s->emitter[8],s->board_position,NULL,NULL,0,0x1.111112p-6f);
 float alpha=clamp01(ssx3_native_original_div_f32(s->value_1c,0x1.99999ap-1f));
 if(ssx3_native_original_compare_f32(p->velocity[2],0.0f)==SSX3_NUM_LESS){
  float ratio=ssx3_native_pc24_div_store(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(p->velocity[2]),0x1.a0aaacp+11f),0x1.a0aaacp+11f);
  alpha=ssx3_native_original_mul_f32(clamp01(ratio),alpha);
 }
 float color[4],point[4],velocity[4];memcpy(color,s->rider_color,sizeof color);color[3]=alpha;memcpy(point,s->board_position,sizeof point);
 __m128 axis=_mm_loadu_ps(s->basis1);
 __m128 extra=_mm_mul_ps(axis,_mm_set1_ps(s->preset[8].extra[2]));extra=_mm_mul_ps(extra,_mm_set1_ps(s->abs_speed));
 __m128 v=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(s->preset[8].extra[0])),_mm_mul_ps(axis,_mm_set1_ps(s->preset[8].extra[1])));
 _mm_storeu_ps(velocity,_mm_add_ps(v,extra));ssx3_player_spray_scatter(s,w,point);
 return ssx3_game_derived_particle_update(&s->emitter[8],point,velocity,color,1,0x1.111112p-6f);
}
