#include "player/spray/spray.h"
#include "player/spray/spray_internal.h"
#include "player/state/owner.h"
#include "frontend/animation/owner.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_lifetime.h"
#include "physics/world/surface_properties.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "player/effects/effect_process.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
/* 143760 through 143C6D. The downstream writers must run after this phase,
 * in Source order; this is not the complete spray update. */
int ssx3_player_spray_prepare(struct ssx3_player_spray *s,const struct ssx3_player *p,
 struct ssx3_renderer *r,const struct ssx3_surface_properties_cache *surfaces)
{
 if(!s||!p||!r||!r->owner||!r->owner->world||!surfaces||!surfaces->rows)return EINVAL;
 if(s->dirty){int e=ssx3_player_spray_configure_all(s,r);if(e)return e;}
 if(!s->bound){int e=ssx3_player_spray_bind_bones(s,p);if(e)return e;}
 const struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a)return ENODATA;
 s->direction_13c=0.0f;
 if(p->animation_state_398){
  uint32_t n=a->current[2];int reverse=(n>=0x17u&&n<=0x1cu)||n==0x25u||n==0x26u;
  s->direction_13c=(reverse==!p->current_stance)?1.0f:-1.0f;
 }
 float bend=p->channels[SSX3_PLAYER_BEND_284].current;uint32_t bits;memcpy(&bits,&bend,4);bits&=UINT32_C(0x7fffffff);memcpy(&bend,&bits,4);
 double value=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(1.0f),bend);
 value=ssx3_native_pc24_mul_extended(value,p->channels[SSX3_PLAYER_BEND_260].current);
 s->bend=ssx3_native_original_negate_f32(ssx3_native_pc24_store_extended(value));
 if(p->current_stance)s->bend=ssx3_native_original_negate_f32(s->bend);
 __m128 v=_mm_loadu_ps(p->velocity),sq=_mm_mul_ps(v,v);
 sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0x4e));
 s->speed=_mm_cvtss_f32(_mm_sqrt_ps(sq));memcpy(&bits,&s->speed,4);bits&=UINT32_C(0x7fffffff);memcpy(&s->abs_speed,&bits,4);
 if(ssx3_native_original_compare_f32(s->speed,0.0f)==SSX3_NUM_GREATER){
  __m128 q=_mm_set1_ps(s->speed),recip=_mm_rcp_ps(q);
  recip=_mm_sub_ps(_mm_add_ps(recip,recip),_mm_mul_ps(_mm_mul_ps(q,recip),recip));v=_mm_mul_ps(v,recip);
 }
 _mm_storeu_ps(s->velocity,v);s->mode=p->physics.mode;
 s->tracks_active=!(s->mode==1||s->mode==2||s->mode==4||p->physics.submode==9||
  (p->effect_owner_active&&(!p->effect_flag_aad||p->effect_flag_a87||!p->effect_flag_aac)));
 if(!p->scene_lifetime)return ENODATA;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 int32_t bone=p->load_prefix.binding.board_child;
 if(!scene||!scene->pose_current||bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 const float *matrix=scene->pose_current[bone];
 memcpy(s->basis0,matrix,16);memcpy(s->basis1,matrix+4,16);memcpy(s->basis2,matrix+8,16);memcpy(s->board_position,matrix+12,16);
 int32_t material=p->surface_material_index;if(material<0||material>=SSX3_SURFACE_PROPERTY_COUNT)return ERANGE;
 float acceleration=ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(s->previous_speed,s->speed),0x1.111112p-6f);
 int impact=ssx3_native_original_compare_f32(acceleration,0x1.15c71cp+9f)==SSX3_NUM_GREATER&&
  ssx3_native_original_compare_f32(s->speed,0x1.15c71cp+9f)==SSX3_NUM_GREATER&&p->physics.submode!=9;
 float strength=ssx3_native_original_div_f32(acceleration,2.0f);
 if(p->effect_owner_active&&!p->effect_flag_a87&&p->effect_flag_aac){
  strength=acceleration;impact=ssx3_native_original_compare_f32(acceleration,0x1.bc71c8p+4f)!=SSX3_NUM_LESS;
 }
 if(s->tracks_active&&impact){
  float point[4];_mm_storeu_ps(point,_mm_add_ps(_mm_loadu_ps(s->board_position),_mm_mul_ps(_mm_loadu_ps(p->surface_normal),_mm_set1_ps(10.0f))));
  int accepted,e=ssx3_player_spray_impact(s,p,point,p->surface_normal,strength,material,1,&accepted);if(e)return e;
 }
 s->previous_speed=s->speed;
 if(s->previous_bone!=p->effect_distance_class)ssx3_player_spray_select_emitters(s,p->effect_distance_class,p->effect_owner_active);
 if(p->selection_index<0||p->selection_index>=8)return ERANGE;
 const float *argb=r->owner->world->player_effects.records[p->selection_index].color;
 _mm_storeu_ps(s->rider_color,_mm_mul_ps(_mm_setr_ps(argb[1],argb[2],argb[3],argb[0]),_mm_set1_ps(2.0f)));s->rider_color[3]=1.0f;
 return 0;
}
