#include "physics/contacts/pair_response.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "player/state/reset.h"
#include "player/state/process.h"
#include "player/state/service_scale.h"
#include "frontend/animation/owner.h"
#include "player/animation/process.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services_data.h"
#include "services/game/game_services.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

static float pair_dot(__m128 a,__m128 b)
{__m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));}
static float pair_length(__m128 v)
{__m128 q=_mm_mul_ps(v,v);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));return _mm_cvtss_f32(_mm_sqrt_ps(q));}
static __m128 pair_normal(__m128 v,const struct ssx3_render_world *w)
{
 __m128 q=_mm_mul_ps(v,v);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
 __m128 r=_mm_rsqrt_ps(q);
 __m128 factor=_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),
  _mm_mul_ps(_mm_mul_ps(q,r),r)),r),_mm_loadu_ps(w->normalization_half));
 return _mm_mul_ps(factor,v);
}
static __m128 project(struct ssx3_player *p,__m128 v)
{
 if(p->physics.mode!=0&&(p->physics.mode!=2||p->physics.board.state!=0))return v;
 __m128 n=_mm_loadu_ps(p->surface_normal);return _mm_sub_ps(v,_mm_mul_ps(n,_mm_set1_ps(pair_dot(v,n))));
}
static int32_t signed_tick(uint32_t value){int32_t result;memcpy(&result,&value,4);return result;}
static int category(const struct ssx3_player_reset_services *s,struct ssx3_player *p,uint32_t *kind,struct ssx3_menu_animation_node **node)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!s->animations)return ENODATA;
 if(!ssx3_animation_process_category(s->animations,a,1,kind))return ENODATA;
 *node=a->lists?a->lists[1].head:NULL;return 0;
}
/*2BCA0: the manager tick is read from its real owner; this operation never
 * advances it. Whole-frame admission remains with the enclosing caller. */
int ssx3_player_pair_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->players||!s->module||!s->module->process||!s->render_world)return EINVAL;
 struct ssx3_player_manager *m=s->players;
 if(!m->constructed||m->player_count<0||m->player_count>6||p->selection_index<0||p->selection_index>=6)return EINVAL;
 double weight_register;int e=ssx3_player_pair_weight(p,s,&weight_register);if(e)return e;
 float self_weight=ssx3_native_pc24_store_extended(weight_register);
 uint32_t kind;struct ssx3_menu_animation_node *node;
 e=category(s,p,&kind,&node);if(e)return e;
 /* 2BCC7 reads list 1 only after category 13. The 0x1B6 empty
  * selection returns category 0 without dereferencing a list node. */
 if(kind==13&&!node)return ENODATA;
 int special_enabled=kind==13 && !(node->event_active&2u) && (node->event_active&1u);
 for(int32_t i=0;i<6;i++){
  if(!p->proximity[i].active)continue;
  if(i>=m->player_count||!m->players[i])return ENODATA;
  struct ssx3_player *other=m->players[i];if(other->excluded_845)continue;
  if(other->selection_index<0||other->selection_index>=6)return ERANGE;
  struct ssx3_player_proximity *own=&p->proximity[other->selection_index],*peer=&other->proximity[p->selection_index];
  uint32_t tick=ssx3_player_manager_tick(m);
  if(signed_tick(peer->collision_tick)<signed_tick(tick)){
   own->collision_tick=ssx3_player_manager_tick(m);peer->collision_tick=ssx3_player_manager_tick(m);
   float displacement[4],point[4];int hit=0;
   e=ssx3_player_collision_pair(p->motion.rider,other->motion.rider,s->render_world->normalization_refinement,
    s->render_world->normalization_half,displacement,point,&hit);if(e)return e;
   if(hit){
    double other_register;e=ssx3_player_pair_weight(other,s,&other_register);if(e)return e;
    float other_weight=ssx3_native_pc24_store_extended(other_register);
    __m128 vector=_mm_loadu_ps(displacement),first=project(p,_mm_mul_ps(vector,_mm_set1_ps(-0x1.19999ap-1f))),
     second=project(other,_mm_mul_ps(vector,_mm_set1_ps(0x1.19999ap-1f)));
    float delta[4];_mm_storeu_ps(delta,first);e=ssx3_player_motion_displace(&p->motion,delta);if(e)return e;
    _mm_storeu_ps(delta,second);e=ssx3_player_motion_displace(&other->motion,delta);if(e)return e;
    tick=ssx3_player_manager_tick(m);
    if(signed_tick(own->value_9c)<signed_tick(tick-3u)){
     __m128 normal=pair_normal(vector,s->render_world);float direction[4];_mm_storeu_ps(direction,normal);
     float va=pair_dot(_mm_loadu_ps(p->velocity),normal),vb=pair_dot(_mm_loadu_ps(other->velocity),normal);
     double numerator=ssx3_native_pc24_sub_extended(vb,va);
     double denominator=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(other_weight),ssx3_native_pc24_load_extended(self_weight));
     float relative=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(numerator,denominator));
     float impulse=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(relative),self_weight));
     e=ssx3_player_pair_response(p,other,s,impulse,direction,0);if(e)return e;
     impulse=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(relative),other_weight));
     uint32_t bits;memcpy(&bits,&impulse,4);bits^=UINT32_C(0x80000000);memcpy(&impulse,&bits,4);
     e=ssx3_player_pair_response(other,p,s,impulse,direction,0);if(e)return e;
     own->value_9c=ssx3_player_manager_tick(m);peer->value_9c=ssx3_player_manager_tick(m);
    }
   }
  }
  if(!special_enabled)continue;
  tick=ssx3_player_manager_tick(m);if(signed_tick(peer->reaction_tick)>=signed_tick(tick-3u))continue;
  e=category(s,other,&kind,&node);if(e)return e;
  if(kind==3&&!node)return ENODATA;
  if(kind==3&&(node->event_active&1u)&&!(node->event_active&2u))continue;
  __m128 vector=_mm_sub_ps(_mm_loadu_ps(other->motion.position),_mm_loadu_ps(p->motion.position));
  float length=pair_length(vector);
  if(ssx3_native_original_compare_f32(length,150.0f)==SSX3_NUM_GREATER||
   ssx3_native_original_compare_f32(length,0.001f)==SSX3_NUM_LESS)continue;
  __m128 scalar=_mm_set1_ps(length),reciprocal=_mm_rcp_ps(scalar);
  __m128 factor=_mm_sub_ps(_mm_add_ps(reciprocal,reciprocal),_mm_mul_ps(_mm_mul_ps(scalar,reciprocal),reciprocal));
  __m128 direction=_mm_mul_ps(vector,factor);
  if(ssx3_native_original_compare_f32(pair_dot(direction,_mm_loadu_ps(p->reset.vector_3a0)),0.0f)!=SSX3_NUM_GREATER)continue;
  int present=0;e=ssx3_game_services_kind_access(s->service_data->owner,3,&present);if(e)return e;if(!present)return ENODATA;
  double ratio;e=ssx3_player_service_contact(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
  double scale=ssx3_native_pc24_sub_registers(ssx3_native_pc24_load_extended(s->module->process->player.player_impact_special_scale),1.0);
  float stat=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_registers(ratio,scale),1.0));
  double strength=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(p->effect_intensity_3b0),0.5);
  strength=ssx3_native_pc24_mul_extended(strength,s->module->process->player.player_impact_bailout);
  float impulse=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(strength,stat));
  float speed=pair_length(_mm_loadu_ps(p->velocity));
  if(ssx3_native_original_compare_f32(speed,0.001f)==SSX3_NUM_GREATER){
   float k=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(0.5f),speed));
   direction=_mm_add_ps(_mm_mul_ps(direction,_mm_set1_ps(0.5f)),_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(k)));
  }
  float d[4];_mm_storeu_ps(d,direction);e=ssx3_player_pair_response(other,p,s,impulse,d,1);if(e)return e;
  peer->reaction_tick=ssx3_player_manager_tick(m);
 }
 return 0;
}
