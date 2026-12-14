#include "physics/player_start_input.h"
#include "replay/player_domain_timing.h"
#include "physics/player_ground_frame.h"
#include "physics/player_jump_frame.h"
#include "physics/player_wall_submode.h"
#include "physics/player_recovery.h"
#include "physics/player_ground_frame.h"
#include "physics/player_jump_frame.h"
#include "physics/player_recovery.h"
#include "physics/player_wall_submode.h"
#include "player/player_owner.h"
#include "physics/player_input.h"
#include "player/player_process.h"
#include "player/player_manager.h"
#include "player/player_service_scale.h"
#include "player/player_transition.h"
#include "player/player_step_time.h"
#include "frontend/menu_animation_owner.h"
#include "rendering/renderer_owner.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <xmmintrin.h>

static int greater(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
void ssx3_player_set_start_delay(struct ssx3_player *p,int delay){p->start_delay_ad8=delay;}
static int less(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static float magnitude(float value)
{uint32_t bits;memcpy(&bits,&value,4);bits&=0x7fffffffu;memcpy(&value,&bits,4);return value;}
static float step(float amount,float rate,float seconds)
{
 double x=ssx3_native_pc24_mul_pair_extended(amount,rate);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(x,seconds));
}
static int select_animation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,uint32_t selection)
{
 return ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,
  s->random,p->load_prefix.character_mask,selection,s->render_world->identity_transform);
}
/*394B0/39650: sign-extend the original six-bit field, not the repetition
 * count in the low twelve bits. The divide retains PC24 range until stored. */
static float input_axis(const struct ssx3_replay_input_record *packet)
{return ssx3_player_input_axis6(packet->first,12);}
static int start_pose(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 float scale;int e=ssx3_player_service_scale(s->characters,s->mode,(unsigned)p->selection_index,&scale);if(e)return e;
 double value=ssx3_native_pc24_mul_pair_extended(scale,90.0f);
 value=ssx3_native_pc24_subtract_reverse_memory(value,75.0f);
 /*Subowner+34C is Player+338, not Player+2CC/channel9. */
 struct ssx3_player_channel *c=&p->channels[SSX3_PLAYER_CHANNEL_18];
 c->current=c->target=ssx3_native_pc24_store_extended(value);c->step=0.0f;return 0;
}
static void velocity(struct ssx3_player *p,float speed)
{_mm_storeu_ps(p->velocity,_mm_mul_ps(_mm_loadu_ps(p->transform+4),_mm_set1_ps(speed)));}
static int leave_start(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{return ssx3_player_physics_change_submode(p,s,p->physics.mode==1?4:0);}
static int released(struct ssx3_player *p,const struct ssx3_player_reset_services *s,const struct ssx3_player_process *t)
{
 ssx3_player_control_pose_channels(p,t,1.0f,0.0f);
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(a->current[2]==2){
  if(p->physics.mode==3){
   struct ssx3_menu_animation_node *n=a->lists[2].head;if(!n)return ENODATA;
   double progress=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(n->channel[0].time),n->channel[0].end_time);
   if(ssx3_native_pc24_compare_registers(progress,0.5)==SSX3_NUM_GREATER){
    float speed=ssx3_native_original_mul_f32(t->start_speed,0x1.bc71c8p+4f);
    velocity(p,speed);return ssx3_player_physics_change_mode(p,s,0);
   }
  }
  return 0;
 }
 int e=leave_start(p,s);if(!e)p->physics.animation_state.selection_state=0;return e;
}
int ssx3_player_start_input(struct ssx3_player *p,const struct ssx3_replay_input_record *packet,
 const struct ssx3_player_reset_services *s,const struct ssx3_player_process *t)
{
 if(!p||!packet||!s||!t||!s->players||!s->render_world||
    !p->physics.constructed||p->physics.submode!=6)return EINVAL;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;if(!a||!a->lists)return ENODATA;
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_read(s,&time);if(e)return e;
 /*399D0 calls the same real2CBC0(0,0), including its conditional Sound end. */
 e=ssx3_player_control_boost_step(p,t,0,0,s);if(e)return e;
 int32_t state=p->physics.animation_state.selection_state;
 if(state==2){
  if(greater(input_axis(packet),0.0f)){
   e=select_animation(p,s,2);if(e)return e;p->physics.animation_state.selection_state=3;
  }
  return 0;
 }
 if(state==3)return released(p,s,t);
 if(state!=0&&state!=1)return 0;
 e=start_pose(p,s);if(e)return e;
 float old=p->physics.animation_state.current;
 float amount;
 if(state==1){
  p->physics.animation_state.current=ssx3_player_channel_approach(old,1.0f,
   step(t->start_minimum_step,t->start_response,time.seconds));
  ssx3_player_control_pose_channels(p,t,1.0f,0.0f);
   enum ssx3_numeric_order ready=ssx3_native_original_compare_f32(p->physics.animation_state.current,t->start_input_level);
   if(p->physics.mode==3&&(ready==SSX3_NUM_GREATER||ready==SSX3_NUM_EQUAL)){
   velocity(p,p->physics.animation_state.high);e=ssx3_player_physics_change_mode(p,s,0);if(e)return e;
  }
  uint32_t bits;memcpy(&bits,&p->physics.animation_state.current,4);
  if(bits==0x3f800000u){
   e=select_animation(p,s,6);if(e)return e;return leave_start(p,s);
  }
  return 0;
 }
 float axis=input_axis(packet);
 amount=greater(axis,0.0f)?t->start_input_level:less(axis,0.0f)?0.0f:
  ssx3_native_original_mul_f32(t->start_input_level,0.5f);
 float change=ssx3_native_original_sub_f32(amount,old),distance=magnitude(change);
 if(greater(t->start_minimum_step,distance))distance=t->start_minimum_step;
 float rate=ssx3_native_original_mul_f32(distance,t->start_response);
 float next=ssx3_player_channel_approach(old,amount,ssx3_native_original_mul_f32(rate,time.seconds));
 p->physics.animation_state.current=next;
 p->physics.animation_state.elapsed=ssx3_native_original_add_f32(p->physics.animation_state.elapsed,time.seconds);
 if(!ssx3_native_float_equal(old,next)){
  p->physics.animation_state.elapsed=0.0f;
  if(less(old,next))p->physics.animation_state.high=next;else p->physics.animation_state.low=next;
 }
 /*39420 uses actual PlayerManager state5/+10 and Player+AD8; state time
  * is owned by that manager, not manufactured by this input operation. */
 if(s->players->state!=5)return 0;
 float ticks=ssx3_native_original_i32_f32(s->players->state_ticks);
 uint32_t elapsed_bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(ticks,0x1.111112p-6f));
 int32_t elapsed;memcpy(&elapsed,&elapsed_bits,4);if(elapsed<p->start_delay_ad8)return 0;
 float launch=0.0f;
 if(greater(amount,0.5f)&&less(p->physics.animation_state.elapsed,0.4f)){
  double v=ssx3_native_pc24_sub_extended(p->physics.animation_state.high,p->physics.animation_state.low);
  v=ssx3_native_pc24_mul_registers(v,ssx3_native_pc24_sub_extended(1.0f,next));
  v=ssx3_native_pc24_mul_extended(v,t->start_pump_gain);
  v=ssx3_native_pc24_mul_extended(v,0x1.bc71c8p+4f);
  v=ssx3_native_pc24_divide_registers(v,ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(p->physics.animation_state.elapsed),1.0f));
  launch=ssx3_native_pc24_store_extended(v);
 }
 float minimum=ssx3_native_original_mul_f32(t->start_speed,0x1.bc71c8p+4f);
 if(less(launch,minimum))launch=minimum;
 p->physics.animation_state.high=launch;p->physics.animation_state.selection_state=1;return 0;
}
int ssx3_player_update_input(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *t)
{
 if(!p||!s||!t||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 int32_t mode_before=p->physics.mode,submode_before=p->physics.submode;
 int timed=s->physics_step&&s->physics_step->time.rate==90;
 struct ssx3_replay_input_record packet={0};int e=timed&&s->players&&s->players->domain_timing.playback?0:ssx3_player_read_input(p,&packet);
 if(!e&&timed)e=ssx3_player_domain_packet(s->players,p,&packet);
 if(e)fprintf(stderr,"PLAYER_INPUT_FAILURE selection=%d stage=read error=%d mode=%d submode=%d mode_after=%d submode_after=%d\n",
  p->selection_index,e,mode_before,submode_before,p->physics.mode,p->physics.submode);
 int read_error=e;
 if(!e)switch(p->physics.submode){
 case 0:e=ssx3_player_ground_frame(p,s,&packet);break;
 case 1:e=ssx3_player_ground_lean_frame(p,s,&packet);break;
 case 2:e=ssx3_player_jump_frame(p,s,&packet);break;
 case 3:e=ssx3_player_trick_return_frame(p,s,&packet);break;
 case 4:e=ssx3_player_air_input_frame(p,s,&packet);break;
 case 5:e=ssx3_player_rotation_frame(p,s,&packet);break;
 case 6:e=ssx3_player_start_input(p,&packet,s,t);break;
 case 7:e=ssx3_player_landing_frame(p,s,&packet);break;
 case 8:e=ssx3_player_bailout_frame(p,s,&packet);break;
 case 9:e=ssx3_player_recovery_frame(p,s);break;
 case 10:e=ssx3_player_contact_recovery_frame(p,s);break;
 case 11:e=ssx3_player_wall_submode_frame(p,s,&packet);break;
 case 12:e=ssx3_player_special_trick_frame(p,s,&packet);break;
 case 13:break; /* 309A5: real packet is read, then Source returns. */
 default:break;
 }
 if(e&&!read_error)fprintf(stderr,"PLAYER_INPUT_FAILURE selection=%d stage=consumer error=%d mode=%d submode=%d mode_after=%d submode_after=%d\n",
  p->selection_index,e,mode_before,submode_before,p->physics.mode,p->physics.submode);
 if(e)p->physics.input_failure=e;return e;
}
