#include "player/physics/computer.h"
#include "player/physics/computer_input.h"
#include "rendering/renderer/owner.h"
#include "physics/control/human.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services.h"
#include "services/numeric/renderer_numeric.h"
#include "player/manager/manager.h"
#include "player/state/reset.h"
#include "physics/routes/track_data.h"
#include "services/numeric/game_random.h"
#include <xmmintrin.h>
#include <errno.h>
#include <string.h>
/* 27D140+3C/+40/+44 = 19690/196A0/196B0, all RET. These
 * callbacks are real no-ops, not Human measurement operations. */
static void reset_after_placement(struct ssx3_player *p){(void)p;}
static void observe_maximum(struct ssx3_player *p,float v){(void)p;(void)v;}
static void set_measurement(struct ssx3_player *p,float v){(void)p;(void)v;}
static uint8_t track_class(const struct ssx3_player *p){return !p->view_icon_class;} /*118D0*/
static float cost_bits(uint32_t bits){float value;memcpy(&value,&bits,4);return value;}
static float cost_speed(const float velocity[4])
{
 __m128 v=_mm_loadu_ps(velocity);v=_mm_mul_ps(v,v);
 v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
 return _mm_cvtss_f32(_mm_sqrt_ps(v));
}
/* 18C20: 16D30 property preference, speed admission, EAFF0 path distance,
 * live 143A0 roster occupancy, process tuning and actual 202C70 RNG. */
static int track_cost(const struct ssx3_player *p,const struct ssx3_player_track_path *path,
 const struct ssx3_player_reset_services *s,float *out)
{
 if(!p||!path||!s||!out||!s->players||!s->module||!s->module->process)return EINVAL;
 const struct ssx3_player_computer *c=(const struct ssx3_player_computer *)p;
 const struct ssx3_player_process *process=&s->module->process->player;
 if(!process->computer_tuning_prepared||p->manager_owner!=s->players)return ENODATA;
 uint32_t bits;memcpy(&bits,&path->property,4);
 unsigned a=(bits>>3)&1u,b=(bits>>2)&1u,d=(bits>>1)&1u,attribute=bits&1u;
 int allowed=c->value_e80==0?a:c->value_e80==1?b:c->value_e80==2?d:((a==b)==d);
 float preference=allowed?ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended((float)(4-(int)a-(int)b-(int)d),cost_bits(0x42053333u))):0.0f;
 if(ssx3_native_original_compare_f32(preference,0.0f)!=SSX3_NUM_GREATER||(!c->flag_e82&&attribute)){*out=0.0f;return 0;}
 unsigned group=(bits>>4)&7u,limit_index=(bits>>7)&7u;
 float speed=cost_speed(p->velocity);
 float speed_units=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(speed,cost_bits(0x3d1374bcu)));
 float limit=(float)(limit_index>=1&&limit_index<=6?20u*limit_index:0u);
 int order=ssx3_native_original_compare_f32(limit,speed_units);
 if((group==0&&order==SSX3_NUM_LESS)||(group==3&&order==SSX3_NUM_GREATER)){*out=0.0f;return 0;}
 if(!path->segment_count)return ENODATA;
 float ratio=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(process->recovery_track_ahead),speed);
 float predicted[4],nearest[4],separation,distance;
 _mm_storeu_ps(predicted,_mm_add_ps(_mm_loadu_ps(p->motion.position),_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(ratio))));
 int e=ssx3_player_track_nearest(path,predicted,nearest,&separation,1,&distance);if(e)return e;
 const float *t=process->computer_tuning;
 float radius=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(t[52],100.0f));
 double square=ssx3_native_pc24_mul_pair_extended(radius,radius);
 float inverse=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_reverse_memory(square,100.0f));
 double value=ssx3_native_pc24_mul_pair_extended(separation,separation);
 value=ssx3_native_pc24_mul_extended(value,inverse);
 float radial=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(value,100.0f));
 if(ssx3_native_original_compare_f32(radial,0.0f)==SSX3_NUM_LESS)radial=0.0f;
 double far=ssx3_native_pc24_mul_pair_extended(t[53],100.0f);
 if(ssx3_native_pc24_compare_registers(far,ssx3_native_pc24_load_extended(separation))==SSX3_NUM_LESS){*out=-1.0f;return 0;}
 float radial_term=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(radial,cost_bits(0x3e68ba2fu)));
 if(p->reset.flag_168){
  int index=p->reset.value_170;if(index<0||index>=s->players->player_count||!s->players->players[index])return ERANGE;
  if(s->players->players[index]->track.other_path==path){*out=100.0f;return 0;}
 }
 int32_t signed_property;memcpy(&signed_property,&bits,4);int32_t top=signed_property>>10;
 uint32_t high_bits=(uint32_t)top*10u;int32_t high;memcpy(&high,&high_bits,4);
 float high_float=ssx3_native_pc24_store_extended((double)high);
 double fraction=ssx3_native_pc24_mul_pair_extended(high_float,cost_bits(0x38d1b717u));
 fraction=ssx3_native_pc24_add_memory_extended(fraction,1.0f);
 fraction=ssx3_native_pc24_divide_reverse_memory(fraction,100.0f);
 fraction=ssx3_native_pc24_subtract_reverse_memory(fraction,100.0f);
 float attr=ssx3_native_pc24_store_extended(fraction);
 float attr_term=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(0.0f),22.0f),attr));
 float group_f=ssx3_native_pc24_store_extended((double)(int32_t)group);
 double group_term=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(group_f),3.0f);
 float difficulty=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(group_term,cost_bits(0x3d3a2e8cu)));
 int count=0;
 if(s->players->player_count<0||s->players->player_count>6)return ERANGE;
 for(int i=0;i<s->players->player_count;i++){
  const struct ssx3_player *other=s->players->players[i];if(!other||!other->player_class||!other->player_class->track_class)return ENODATA;
  if(other->player_class->track_class(other)&&other->track.other_path==path)++count;
 }
 count-=p->track.other_path==path;
 float occupancy=count<1?100.0f:count==1?25.0f:0.0f;
 occupancy=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(occupancy,cost_bits(0x3e68ba2fu)));
 float pref_term=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(preference),22.0f);
 float bonus=c->flag_e82&&attribute?cost_bits(0x41b5d175u):0.0f,random_term=0.0f;
 if(c->flag_e83){
  if(!s->random)return ENODATA;
  uint32_t sample=ssx3_game_random_next(s->random)%100u;
  float sample_f=ssx3_native_pc24_store_extended((double)sample);
  random_term=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(sample_f,cost_bits(0x3dba2e8cu)));
 }
 float result=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(radial_term),0.0f);
 result=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(result),attr_term);
 result=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(result),difficulty);
 result=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(result),occupancy);
 result=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(result),pref_term);
 result=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(result),bonus);
 *out=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(result),random_term);return 0;
}
static int update_vibration(struct ssx3_player *p,struct ssx3_native_gameplay_state *g)
{(void)p;(void)g;return 0;}
static const struct ssx3_player_class computer_class={
 .apply_impulse=ssx3_player_common_apply_impulse,.track_class=track_class,.track_cost=track_cost,.reset_after_placement=reset_after_placement,
 .read_input=ssx3_player_computer_read_input,
 .observe_maximum=observe_maximum,.set_measurement=set_measurement,.update_vibration=update_vibration
};
/* 16920. The first argument is Player selection index after Source's
 * negative-to-one normalization, the second is the live mode manager current. */
static uint16_t computer_type(int32_t index,int32_t current)
{
 switch(index){
 case 1:case 2:return current==1?1:current==2?1:2;
 case 3:return current==1?0:1;
 case 4:return current==1?0:current==2?0:1;
 default:return 0;
 }
}
int ssx3_player_computer_tune(struct ssx3_player_computer *c,struct ssx3_native_game_process_context *process,
 struct ssx3_character_process *characters,struct ssx3_game_services_owner *services)
{
 struct ssx3_game_mode_process *mode=&process->game_mode;
 int32_t current,round,elapsed;uint8_t a,b;
 int e=ssx3_game_mode_hud_state(mode,&current,&round,&b,&elapsed,&a);if(e)return e;
 int32_t index=c->player.selection_index;if(index<0)index=1;
 c->value_e80=computer_type(index,current);c->flag_e82=(index==1&&current==3);
 int present=0;e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;
 int category=mode->selection.category;
 c->flag_e83=(category==1||category==5||category==6);
 e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;if(!present)return ENODATA;
 if(!characters||characters->active_selections[0]>=6)return ENODATA;
 int character=characters->selections[characters->active_selections[0]].character;
 if(character<0||character>=10||characters->profiles_initialized!=30)return ENODATA;
 uint16_t raw=characters->profiles[0][character].current[category==0?0:1];
 int16_t skill;memcpy(&skill,&raw,sizeof skill);
 const float *t=process->player.computer_tuning;
 if(index>=1&&index<=5){
  unsigned i=(unsigned)index-1;
  c->value_e78=t[2+2*i];c->value_e7c=t[3+2*i];
  c->player.reset.value_154=ssx3_native_original_mul_f32(t[43+2*i],100.0f);
  c->player.reset.value_158=ssx3_native_original_mul_f32(t[42+2*i],100.0f);
  c->player.reset.value_15c=index==1?0:1;
  if(skill==0||skill==2){unsigned j=skill==0?12:27;unsigned k=skill==0?22:37;
   c->value_e78=t[j+2*i];c->value_e7c=t[j+2*i+1];
   c->player.reset.value_158=ssx3_native_original_mul_f32(t[k+i],100.0f);
  }
 }
 c->value_e7c=ssx3_native_original_div_f32(c->value_e7c,100.0f);
 e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;
 if(mode->selection.event==4)c->value_e80=0;
 else if(mode->selection.event==5)c->value_e80=2;
 if(!process->frontend)return ENODATA;
 if(process->frontend->frontend_rules.flags&4u){
  c->value_e7c=1.0f;c->flag_e82=1;c->value_e78=100.0f;
  c->player.reset.value_154=-100.0f;c->player.reset.value_158=100.0f;c->player.reset.value_15c=2;
  c->value_e80=index>0&&index<3?2:1;return 0;
 }
 int32_t course=mode->selection.course;
 if(course==4||course==2||course==3){
  float extra=course==4?t[1]:t[0];
  double added=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(extra),1.0f);
  c->value_e7c=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(added,c->value_e7c));
 }
 if(ssx3_native_original_compare_f32(c->value_e7c,1.0f)==SSX3_NUM_GREATER)c->value_e7c=1.0f;
 return 0;
}
int ssx3_player_computer_initialize(struct ssx3_player_computer *c,int mode,struct ssx3_native_game_process_context *process,
 struct ssx3_character_process *characters,struct ssx3_game_services_owner *services)
{
 if(!c||!process||!process->frontend||!process->gameplay||!process->gameplay->world||
    !process->gameplay->world->render||!process->player.computer_tuning_prepared||!services)return ENODATA;
 struct ssx3_render_world *render=process->gameplay->world->render;
 c->player.player_class=&computer_class;
 /* 19E80 first argument writes Player+845 only when nonzero. */
 if(mode)c->player.excluded_845=1;
 /* 196E0's stores before the call 18570 -> 183A0. */
 c->action_e84=-1;
 for(unsigned i=0;i<7;i++)c->flags_e88_e8e[i]=0;
 c->value_e90=c->value_e94=c->value_e98=c->value_e9c=c->value_ea0=0.0f;
 c->value_e70=0.0f;c->value_ed4=c->value_ed8=0;
 c->value_f96=0;c->value_f90=0;c->value_f94=0;
 memcpy(c->vector_eb0,render->homogeneous_origin,sizeof c->vector_eb0);
 memcpy(c->vector_ec0,render->homogeneous_origin,sizeof c->vector_ec0);c->value_ea4=0;
 /* 18570 -> 183A0 and 169B0 run before the remaining 196E0 stores. */
 int e=ssx3_player_computer_tune(c,process,characters,services);if(e)return e;
 c->value_e74=1.0f;c->value_ed0=-1;
 c->input_stage_fa8=process->player.computer_initial_input_stage;
 if(!c->input_stage_fa8)return ENODATA;
 c->value_f96=1;
 memset(c->samples_edc,0,sizeof c->samples_edc);
 memset(c->samples_f18,0,sizeof c->samples_f18);
 memset(c->samples_f54,0,sizeof c->samples_f54);
 return 0;
}
