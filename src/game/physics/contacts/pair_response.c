#include "physics/contacts/pair_response.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "player/state/process.h"
#include "player/state/service_scale.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "physics/contacts/contact_physics.h"
#include "physics/contacts/impact.h"
#include "physics/air/bailout.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "services/numeric/game_random.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float dot4(__m128 a,__m128 b)
{__m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));}
static float absolute(float f)
{uint32_t bits;memcpy(&bits,&f,4);bits&=0x7fffffffu;memcpy(&f,&bits,4);return f;}
/* 1F130: both service calls use the live Player selection and +ADC
 * override. Preserve the x87 register result after the two stored operands. */
int ssx3_player_pair_weight(const struct ssx3_player *p,const struct ssx3_player_reset_services *s,double *out)
{
 if(!p||!s||!out||!s->characters||!s->service_data||!s->service_data->owner||!s->module||!s->module->process)return EINVAL;
 if(p->selection_index<0||p->selection_index>=19)return ERANGE;
 unsigned selection=(unsigned)p->selection_index;uint32_t slot=s->characters->active_selections[selection];if(slot>=6)return ERANGE;
 int present=0,e=ssx3_game_services_kind_access(s->service_data->owner,2,&present);if(e)return e;if(!present)return ENODATA;
 int character=s->characters->selections[slot].character;if(character<0||character>=10)return ERANGE;
 int32_t weight;memcpy(&weight,&s->characters->characters[character].attributes[0],4);
 e=ssx3_game_services_kind_access(s->service_data->owner,3,&present);if(e)return e;if(!present)return ENODATA;
 double ratio;e=ssx3_player_service_contact(s->characters,s->service_data,selection,p->speed_stat_override_adc,&ratio);if(e)return e;
 double scale=ssx3_native_pc24_sub_registers(ssx3_native_pc24_load_extended(s->module->process->player.player_impact_weight_scale),1.0);
 float stat=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_registers(ratio,scale),1.0));
 double value=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(p->camera_scalar_368),10.0),1.0);
 value=ssx3_native_pc24_mul_extended(value,ssx3_native_original_i32_f32(weight));
 *out=ssx3_native_pc24_mul_extended(value,stat);return 0;
}
int ssx3_player_pair_response(struct ssx3_player *p,struct ssx3_player *other,
 const struct ssx3_player_reset_services *s,float impulse,const float direction[4],uint8_t special)
{
 if(!p||!other||!s||!direction||!s->module||!s->module->process||!s->render_world)return EINVAL;
 if(!p->physics.constructed||!other->physics.constructed)return EBUSY;
 if(p->physics.submode==10)return 0;
 const struct ssx3_player_process *t=&s->module->process->player;
 float magnitude=absolute(impulse);
 if(ssx3_native_original_compare_f32(impulse,-0x1.15c71cp+9f)==SSX3_NUM_LESS)impulse=-0x1.15c71cp+9f;
 else if(ssx3_native_original_compare_f32(impulse,0x1.15c71cp+9f)==SSX3_NUM_GREATER)impulse=0x1.15c71cp+9f;
 __m128 n=_mm_loadu_ps(direction),delta=_mm_mul_ps(n,_mm_set1_ps(impulse));
 if(p->physics.mode==0||(p->physics.mode==2&&p->physics.board.state==0)){
  __m128 plane=_mm_loadu_ps(p->surface_normal);
  delta=_mm_sub_ps(delta,_mm_mul_ps(plane,_mm_set1_ps(dot4(delta,plane))));
  _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_loadu_ps(p->velocity),delta));
 }else{
  _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_loadu_ps(p->velocity),delta));
  if(p->physics.mode==1||(p->physics.mode==2&&p->physics.board.state==1)){
   if(!p->contact_physics)return ENODATA;
   const struct ssx3_render_world *w=s->render_world;
   ssx3_player_contact_physics_configure(p->contact_physics,p->motion.position,p->velocity,p->speed_limit_350,
    w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
   double side=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(dot4(n,_mm_loadu_ps(p->transform))),impulse);
   if(ssx3_native_pc24_compare_registers(side,ssx3_native_pc24_load_extended(0.0f))==SSX3_NUM_GREATER)magnitude=0.0f;
  }
 }
 if(p->physics.mode==2||p->physics.submode==9)return 0;
 if(ssx3_native_original_compare_f32(magnitude,t->player_impact_minimum)==SSX3_NUM_LESS)return 0;
 if(other->selection_index<0||other->selection_index>=6)return ERANGE;
 struct ssx3_player_impact impact;
 float offset=p->proximity[other->selection_index].distance;
 _mm_storeu_ps(impact.point,_mm_add_ps(_mm_loadu_ps(p->motion.position),_mm_mul_ps(n,_mm_set1_ps(offset))));
 __m128 v=_mm_loadu_ps(p->velocity),square=_mm_mul_ps(v,v);
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 __m128 reciprocal=_mm_rsqrt_ps(square);
 __m128 factor=_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(s->render_world->normalization_refinement),
  _mm_mul_ps(_mm_mul_ps(square,reciprocal),reciprocal)),reciprocal),_mm_loadu_ps(s->render_world->normalization_half));
 _mm_storeu_ps(impact.origin,_mm_mul_ps(factor,v));memcpy(impact.axis,direction,16);impact.strength=impulse;
 if(!s->module->process->frontend)return ENODATA;
 if(s->module->process->frontend->frontend_rules.flags&0x20u)magnitude=t->player_impact_bailout;
 enum ssx3_numeric_order threshold=ssx3_native_original_compare_f32(magnitude,t->player_impact_bailout);
 if(threshold!=SSX3_NUM_GREATER){
  int e=ssx3_player_impact_reaction(p,s,&impact,0);if(e)return e;
  return ssx3_player_pair_outcome(p,other,s,special,0);
 }
 float x=dot4(_mm_loadu_ps(p->board_transform),n),y=dot4(_mm_loadu_ps(p->board_transform+4),n);
 float z=dot4(_mm_loadu_ps(p->board_transform+8),n);
 float ax=absolute(x),ay=absolute(y),az=absolute(z);uint32_t selection;
 if(ssx3_native_original_compare_f32(ay,ax)==SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(ay,az)==SSX3_NUM_GREATER){
  if(ssx3_native_original_compare_f32(y,0.0f)!=SSX3_NUM_LESS)selection=0x14au|(ssx3_game_random_next(s->random)&1u);
  else{
   float speed=_mm_cvtss_f32(_mm_sqrt_ps(square));
   unsigned count=ssx3_native_original_compare_f32(speed,t->impact_speed_limit)==SSX3_NUM_GREATER?6u:3u;
   static const uint32_t choices[6]={0x14eu,0x14fu,0x151u,0x14du,0x150u,0x150u};
   selection=choices[ssx3_game_random_next(s->random)%count];
  }
 }else if(ssx3_native_original_compare_f32(az,ax)==SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(az,ay)==SSX3_NUM_GREATER)selection=0x14bu;
 else selection=ssx3_native_original_compare_f32(x,0.0f)==SSX3_NUM_LESS?0x149u:0x148u;
 struct ssx3_player_bailout_contact contact={.strength=impact.strength};
 memcpy(contact.point,impact.point,16);memcpy(contact.normal,impact.axis,16);
 int e=ssx3_player_bailout(p,s,selection,special,0,&contact);if(e)return e;
 return ssx3_player_pair_outcome(p,other,s,special,1);
}
