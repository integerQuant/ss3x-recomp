#include "player/spray/spray.h"
#include "player/state/owner.h"
#include "player/state/process.h"
#include "physics/world/surface_properties.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float absbits(float x){uint32_t b;memcpy(&b,&x,4);b&=UINT32_C(0x7fffffff);memcpy(&x,&b,4);return x;}
static float dot(__m128 a,__m128 b){__m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));}
static double draw(struct ssx3_render_world *w)
{
 uint32_t *r=&w->particle_inputs.lcg_state;*r=((*r*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 float f;memcpy(&f,r,4);return ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(f),1.0f);
}
/* 1428B0: sliding snow spray, including the unconditional selection draw. */
int ssx3_player_spray_writer7(struct ssx3_player_spray *s,const struct ssx3_player *p,
 const struct ssx3_surface_properties *surface,struct ssx3_render_world *w,const struct ssx3_player_process *process,const struct ssx3_player_spray_tuning *t)
{
 if(!s||!p||!surface||!w||!process||!t||!s->preset)return EINVAL;
 float d=absbits(dot(_mm_loadu_ps(p->surface_lateral),_mm_loadu_ps(s->velocity)));
 double twice=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(d),ssx3_native_pc24_load_extended(d));
 float side;
 if(ssx3_native_pc24_compare_registers(twice,ssx3_native_pc24_load_extended(1.0f))==SSX3_NUM_GREATER)side=1.0f;
 else{d=absbits(dot(_mm_loadu_ps(p->surface_lateral),_mm_loadu_ps(s->velocity)));side=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(d),d);}
 double bend=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(absbits(side)),absbits(p->channels[SSX3_PLAYER_BEND_260].current));
 float intensity=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(bend,0.1f));
 float speed=ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(s->speed,0x1.a0aaacp+8f),1250.0f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(speed,1.0f);
 if(order!=SSX3_NUM_LESS)speed=1.0f;
 speed=ssx3_native_original_mul_f32(speed,speed);
 intensity=ssx3_native_original_mul_f32(speed,intensity);
 float sample=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(draw(w),0.4f));
 enum ssx3_numeric_order emission=ssx3_native_original_compare_f32(sample,intensity);
 if(!s->tracks_active||(emission!=SSX3_NUM_LESS&&emission!=SSX3_NUM_EQUAL)||!surface->word50||
    ssx3_native_original_compare_f32(absbits(s->direction_13c),0.2f)!=SSX3_NUM_LESS)
  return ssx3_game_derived_particle_update(&s->emitter[7],s->board_position,NULL,NULL,0,0x1.111112p-6f);
 float random=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(draw(w),1.0f),0.5f);
 __m128 velocity=_mm_loadu_ps(p->velocity),normal=_mm_loadu_ps(p->surface_normal);
 __m128 offset=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(velocity,_mm_set1_ps(3.0f)),_mm_set1_ps(0x1.111112p-6f)),_mm_set1_ps(random));
 float height=ssx3_native_original_mul_f32(random,surface->parameter54);
 float point[4];_mm_storeu_ps(point,_mm_add_ps(_mm_loadu_ps(s->board_position),_mm_sub_ps(_mm_mul_ps(normal,_mm_set1_ps(height)),offset)));
 __m128 basis=_mm_loadu_ps(s->basis0),np=_mm_shuffle_ps(normal,normal,0xc9);
 __m128 cross=_mm_sub_ps(_mm_shuffle_ps(_mm_mul_ps(basis,np),_mm_mul_ps(basis,np),0xc9),_mm_mul_ps(np,_mm_shuffle_ps(basis,basis,0xd2)));
 __m128 zero=_mm_loadu_ps(process->impact_zero_direction);
 if(ssx3_native_original_compare_f32(s->bend,0.0f)==SSX3_NUM_LESS)cross=_mm_sub_ps(zero,cross);
 __m128 axis=p->current_stance?_mm_sub_ps(zero,basis):basis;
 __m128 correction=_mm_sub_ps(_mm_mul_ps(_mm_sub_ps(zero,axis),_mm_set1_ps(s->speed)),_mm_sub_ps(zero,velocity));
 correction=_mm_mul_ps(correction,_mm_set1_ps(t->parameter_1964));
 __m128 slip=_mm_mul_ps(_mm_mul_ps(cross,_mm_set1_ps(s->speed)),_mm_set1_ps(t->parameter_369468));
 __m128 out=_mm_add_ps(_mm_mul_ps(velocity,_mm_set1_ps(s->preset[7].extra[0])),slip);
 out=_mm_add_ps(out,_mm_mul_ps(normal,_mm_set1_ps(s->preset[7].extra[1])));
 __m128 extra=_mm_mul_ps(normal,_mm_set1_ps(s->preset[7].extra[2]));extra=_mm_mul_ps(extra,_mm_set1_ps(s->abs_speed));
 out=_mm_add_ps(_mm_add_ps(out,extra),correction);float result[4];_mm_storeu_ps(result,out);
 return ssx3_game_derived_particle_update(&s->emitter[7],point,result,s->rider_color,1,0x1.111112p-6f);
}
