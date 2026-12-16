#include "physics/ground/ground_frame.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "player/physics/step.h"
#include "player/manager/manager.h"
#include "player/manager/frame.h"
#include "player/state/transition.h"
#include "physics/ground/ground_reaction.h"
#include "physics/air/recovery.h"
#include "physics/control/control.h"
#include "physics/control/input.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include "frontend/animation/owner.h"
#include "player/animation/process.h"
#include "player/animation/initial_animation.h"
#include "physics/control/button_animation.h"
#include "player/physics/computer_receipt.h"
#include "services/numeric/game_random.h"
#include "physics/contacts/wall_contact.h"
#include "physics/air/landing_animation.h"
#include "scripts/actions/math.h"
#include "player/state/lifecycle.h"
#include "player/animation/ops.h"
#include "gameplay/metrics/metrics.h"
#include "gameplay/metrics/scores.h"
#include "audio/gameplay/sound_player_special.h"
#include "player/state/special_trick.h"
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float absolute(float x)
{uint32_t bits;memcpy(&bits,&x,4);bits&=0x7fffffffu;memcpy(&x,&bits,4);return x;}
/*16E30 tests the lower bound first and retains unordered input. */
static float clamp(float value,float low,float high)
{
 if(ssx3_native_original_compare_f32(value,low)==SSX3_NUM_LESS)return low;
 if(ssx3_native_original_compare_f32(value,high)==SSX3_NUM_GREATER)return high;
 return value;
}
static void return_channel(struct ssx3_player_channel *c,float rate,float target)
{c->step=rate;c->target=target;}
static int ground_select(struct ssx3_player *p,const struct ssx3_player_reset_services *s,float posture,float steer,struct ssx3_player_ground_receipt *receipt,int repeat)
{
 if(!p||!s||!s->module||!s->module->process||!s->animations||!s->render_world)return EINVAL;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;if(!a)return ENODATA;
 const struct ssx3_player_process *t=&s->module->process->player;
 struct ssx3_player_channel *first=&p->channels[SSX3_PLAYER_CHANNEL_1],
  *bend=&p->channels[SSX3_PLAYER_BEND_284],*camera=&p->channels[SSX3_PLAYER_CAMERA_290];
 float rate=t->ground_animation_rate;uint32_t selected=a->current[2],choice=selected,kind;
 int e=0,taken=0;
 if(selected==0x16u){
  return_channel(first,rate,0.0f);return_channel(bend,rate,0.0f);return_channel(camera,rate,0.0f);goto choose;
 }
 if(selected==0x15u)goto reverse;
 if(!repeat&&ssx3_native_float_equal(p->rotation_348,0.0f)){
  e=ssx3_player_reverse_stance(p,s->render_world,&taken);if(e)return e;if(taken)goto reverse;
 }
 if(!ssx3_animation_process_category(s->animations,a,2,&kind))return ENODATA;
 if(kind==10){return_channel(first,rate,0.0f);return 0;}
 if(!ssx3_animation_process_category(s->animations,a,2,&kind))return ENODATA;
 if(kind==5){
  return_channel(first,rate,p->channels[SSX3_PLAYER_BEND_260].current);return_channel(bend,rate,0.0f);return 0;
 }
 __m128 v=_mm_loadu_ps(p->velocity),q=_mm_mul_ps(v,v);
 q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(q));
 if(ssx3_native_float_equal(bend->current,0.0f)){
  float lean=absolute(p->channels[SSX3_PLAYER_BEND_260].current);
  return_channel(first,rate,p->channels[SSX3_PLAYER_BEND_260].current);
  if(ssx3_native_original_compare_f32(speed,0x1.a0aaacp+9f)==SSX3_NUM_LESS&&
   (ssx3_native_original_compare_f32(posture,0.0f)==SSX3_NUM_GREATER||
    ssx3_native_original_compare_f32(absolute(steer),0.2f)==SSX3_NUM_GREATER)){choice=0x16u;goto choose;}
  double threshold=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,lean),0.5f);
  enum ssx3_numeric_order below=ssx3_native_pc24_compare_registers(threshold,camera->current);
  int crouched=below==SSX3_NUM_LESS||below==SSX3_NUM_UNORDERED;
  if(p->surface_material_index==4){
   if(!crouched)choice=0xeu;
   else if(ssx3_native_original_compare_f32(p->camera_scalar_368,0.0f)==SSX3_NUM_GREATER&&
           ssx3_native_original_compare_f32(lean,0.3f)==SSX3_NUM_LESS)choice=8;
   else choice=0xfu;
  }else{
   if(ssx3_native_original_compare_f32(absolute(first->current),0.6f)==SSX3_NUM_GREATER&&
      ssx3_native_original_compare_f32(absolute(p->surface_lateral[2]),0.7f)==SSX3_NUM_GREATER){
    if(repeat)goto choose;
    if(!s->random)return ENODATA;
    if(!(ssx3_game_random_next(s->random)&1u)){
     float turn=p->current_stance?ssx3_native_original_negate_f32(first->current):first->current;
     choice=ssx3_native_original_compare_f32(turn,0.0f)==SSX3_NUM_LESS?0x10u:0x11u;goto choose;
    }
   }
   if(!crouched)choice=5;
   else if(ssx3_native_original_compare_f32(p->camera_scalar_368,0.0f)==SSX3_NUM_GREATER)choice=8;
   else if(ssx3_native_original_compare_f32(speed,0x1.a0aaacp+10f)==SSX3_NUM_LESS||
           p->surface_material_index==2||p->surface_material_index==3)choice=7;
   else choice=6;
  }
 }else{
  return_channel(first,rate,0.0f);
  uint32_t threshold_bits=selected==0xcu||selected==0xdu?0x44730e39u:0x442d9c72u;
  float threshold;memcpy(&threshold,&threshold_bits,sizeof threshold);
  if(ssx3_native_original_compare_f32(speed,threshold)!=SSX3_NUM_GREATER&&
     ssx3_native_original_compare_f32(absolute(bend->current),0.8f)!=SSX3_NUM_LESS){
   choice=ssx3_native_original_compare_f32(bend->current,0.0f)==SSX3_NUM_GREATER?
    0xdu-(p->current_stance!=0):0xcu+(p->current_stance!=0);
  }else choice=0xbu;
 }
 goto choose;
reverse:
 return_channel(first,rate,0.0f);return_channel(bend,rate,0.0f);choice=0x15u;
choose:
 if(repeat)return receipt->has_choice?0:ENOTSUP;
 if(receipt){receipt->has_choice=1;receipt->choice=choice;}
 if(choice==selected)return 0;
 return ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,choice,s->render_world->identity_transform);
}
void ssx3_player_ground_receipts_clear(struct ssx3_player_manager *m)
{if(m)memset(m->ground_receipts,0,sizeof m->ground_receipts);}
static int ground_retain_current(const struct ssx3_player *p,const struct ssx3_player_reset_services *s,struct ssx3_player_ground_receipt *r)
{
 if(!s->animations)return EINVAL;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists)return ENODATA;
 uint32_t choice=a->current[2],category;
 if(choice==0x1b6u||!ssx3_animation_process_category(s->animations,a,2,&category))return ENODATA;
 struct ssx3_menu_animation_node *node=a->lists[2].head;
 while(node&&node->identifier!=choice)node=node->next;
 if(!node)return ENODATA;
 r->choice=choice;r->has_choice=1;return 0;
}
int ssx3_player_ground_select_animation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,float posture,float steer)
{
 if(!p||!s)return EINVAL;
 struct ssx3_player_manager *m=s->players;
 if(!s->physics_step||s->physics_step->time.rate==60)return ground_select(p,s,posture,steer,NULL,0);
 if(s->physics_step->time.rate!=90)return ENOTSUP;
 if(!m||!m->frame.domain)return EBUSY;
 int e=ssx3_player_step_validate(m);if(e)return e;
 if(s->physics_step!=&m->state3_pose_frame||!m->state3_pose_frame.executing||!m->frame.active||
    m->frame.stage!=3||!m->frame.domain_owner||m->frame.tick!=m->tick)return EBUSY;
 unsigned index=0;while(index<m->frame.count&&m->frame.roster[index]!=p)++index;
 if(index==m->frame.count||index>=6||!ssx3_player_manager_frame_owns(m,index,p))return ENODATA;
 struct ssx3_player_ground_receipt *r=&m->ground_receipts[index];
 if(r->active){
  if(r->player!=p||r->owner!=m->frame.domain_owner||r->generation!=m->physics_generation||r->epoch!=m->physics_epoch||r->tick!=m->tick)return EBUSY;
  if(r->error)return r->error;if(!r->complete)return EBUSY;
  e=ground_retain_current(p,s,r);if(!e)e=ground_select(p,s,posture,steer,r,1);if(e)r->error=e;return e;
 }
 int repeat=m->physics_since_legacy!=0;
 r->active=1;r->player=p;r->owner=m->frame.domain_owner;r->generation=m->physics_generation;r->epoch=m->physics_epoch;r->tick=m->tick;
 if(repeat)e=ground_retain_current(p,s,r);
 if(!e)e=ground_select(p,s,posture,steer,r,repeat);if(e){r->error=e;return e;}r->complete=1;return 0;
}
int ssx3_player_ground_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s,const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet||!s->module||!s->module->process||p->load_state!=7||p->physics.submode!=0)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 const struct ssx3_player_process *t=&s->module->process->player;
 float steer=ssx3_player_input_axis6(packet->first,20),posture=ssx3_player_input_axis6(packet->first,26),
  normal=ssx3_player_input_axis6(packet->second,0);
 __m128 q=_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->surface_tangent));
 q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
 if(ssx3_native_original_compare_f32(_mm_cvtss_f32(q),0.0f)==SSX3_NUM_LESS)normal=0.0f;
 int taken=0,e=ssx3_player_contact_recovery(p,s,&taken);if(e||taken)goto done;
 e=ssx3_player_recovery_handoff(p,s,(packet->first>>12)&1u,0,&taken);if(e||taken)goto done;
 /*385E0 is the complete airborne decline/transition, before2B240. */
 if(p->physics.mode==1){e=ssx3_player_physics_change_submode(p,s,4);goto done;}
 if(packet->first&0x2000u){
  e=ssx3_player_wall_attempt(p,s,&taken);if(e||taken)goto done;
  steer=clamp(steer,-0.5f,0.5f);
 }
 e=ssx3_player_ground_reaction(p,s,t,&taken);if(e||taken)goto done;
 e=ssx3_player_jump_buttons(p,s,(packet->first>>15)&1u,(packet->first>>14)&1u,&taken);if(e||taken)goto done;
 if(packet->first&0x8000u){posture=1.0f;normal=0.0f;}
 e=ssx3_player_ground_lean(p,s,packet,&taken);if(e||taken)goto done;
 int selected=0;e=ssx3_player_update_button_animation_outcome(p,s,(packet->first>>18)&1u,(packet->first>>19)&1u,&taken,&selected);
 if(selected)ssx3_player_computer_shove_consumed(p,s);if(e)goto done;
 if(taken)steer=clamp(steer,-0.5f,0.5f);
 e=ssx3_player_control_boost_step(p,t,(packet->first>>17)&1u,(packet->first>>16)&1u,s);if(e)goto done;
 ssx3_player_control_steer_channel(p,t,steer);ssx3_player_control_pose_channels(p,t,posture,normal);
 e=ssx3_player_update_reaction(p,s);if(e)goto done;
 e=ssx3_player_update_nearby_reaction(p,s);if(e)goto done;
 e=ssx3_player_ground_select_animation(p,s,posture,steer);
done:if(e)p->physics.input_failure=e;return e;
}
int ssx3_player_ground_lean_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet||!s->module||!s->module->process||p->load_state!=7||p->physics.submode!=1)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 const struct ssx3_player_process *t=&s->module->process->player;
 int taken=0,e=ssx3_player_contact_recovery(p,s,&taken);if(e||taken)goto done;
 e=ssx3_player_recovery_handoff(p,s,(uint8_t)(packet->first>>12)&1u,0,&taken);if(e||taken)goto done;
 e=ssx3_player_ground_reaction(p,s,t,&taken);if(e||taken)goto done;
 e=ssx3_player_ground_lean_air(p,s,&taken);if(e||taken)goto done;
 e=ssx3_player_jump_buttons(p,s,(uint8_t)(packet->first>>15)&1u,(uint8_t)(packet->first>>16)&1u,&taken);if(e||taken)goto done;
 e=ssx3_player_control_boost_step(p,t,(packet->first>>14)&1u,(packet->first>>13)&1u,s);if(e)goto done;
 ssx3_player_control_pose_channels(p,t,0.0f,0.0f);
 if(p->reset.value_390){
  float input=clamp(ssx3_player_input_axis6(packet->first,24),-0.5f,0.5f);
  ssx3_player_control_channel_29c(p,t,input);
 }else{
  float magnitude=absolute(p->channels[SSX3_PLAYER_CHANNEL_12].current);
  float limit=ssx3_native_original_compare_f32(magnitude,0.5f)==SSX3_NUM_GREATER?
   ssx3_native_original_sub_f32(magnitude,0.5f):ssx3_native_original_sub_f32(0.5f,magnitude);
  float input=clamp(ssx3_player_input_axis6(packet->first,18),ssx3_native_original_negate_f32(limit),limit);
  ssx3_player_control_steer_channel(p,t,input);
 }
 e=ssx3_player_update_reaction(p,s);if(e)goto done;
 e=ssx3_player_update_nearby_reaction(p,s);if(e)goto done;
 switch(p->physics.ground_lean.phase){
 case 0:e=ssx3_player_ground_lean_begin(p,s,packet);break;
 case 1:e=ssx3_player_ground_lean_active(p,s,packet);break;
 case 2:p->physics.ground_lean.phase=1;break; /*368B0. */
 case 3:e=ssx3_player_ground_lean_return(p,s,packet);break;
 default:break;
 }
done:if(e)p->physics.input_failure=e;return e;
}

/*383E0: the submode3 packet consumer. Replay dispatch remains guarded. */
int ssx3_player_trick_return_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet||!s->module||!s->module->process||p->load_state!=7||p->physics.submode!=3)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 const struct ssx3_player_process *t=&s->module->process->player;
 int taken=0,e=ssx3_player_contact_recovery(p,s,&taken);if(e||taken)goto done;
 e=ssx3_player_recovery_handoff(p,s,(packet->first>>12)&1u,0,&taken);if(e||taken)goto done;
 e=ssx3_player_ground_reaction(p,s,t,&taken);if(e||taken)goto done;
 if(p->physics.mode==1){
  e=ssx3_player_control_boost_step(p,t,0,0,s);if(e)goto done;
  ssx3_player_control_steer_channel(p,t,0.0f);
 }else{
  e=ssx3_player_control_boost_step(p,t,(packet->first>>14)&1u,(packet->first>>13)&1u,s);if(e)goto done;
  if(p->physics.mode==4)ssx3_player_control_channel_29c(p,t,ssx3_player_input_axis6(packet->first,21));
  else{
   float steer=ssx3_player_input_axis6(packet->first,15);
   __m128 q=_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->surface_tangent));
   q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
   /* FCOMPS/test 05/JP executes FCHS only for ordered less. */
   if(ssx3_native_original_compare_f32(_mm_cvtss_f32(q),0.0f)==SSX3_NUM_LESS)
    steer=ssx3_native_original_negate_f32(steer);
   ssx3_player_control_steer_channel(p,t,steer);
  }
 }
 ssx3_player_control_pose_channels(p,t,0.0f,0.0f);
 return_channel(&p->channels[SSX3_PLAYER_CHANNEL_1],t->trick_animation_return_rate,0.0f);
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!a->lists[2].head){e=ENODATA;goto done;}
 if(!a->lists[2].head->events_wrapped)goto done;
 if(p->physics.mode==4){
  e=ssx3_player_landing_animation(p,s,0);if(!e)e=ssx3_player_physics_change_submode(p,s,7);
 }else{
  e=ssx3_player_finish_posture(p,s);if(!e)e=ssx3_player_physics_change_submode(p,s,p->physics.mode==1?4:0);
 }
done:if(e)p->physics.input_failure=e;return e;
}

/*3A4A0: Physics submode4 airborne-input frame. */
int ssx3_player_air_input_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet||!s->module||!s->module->process||!s->animations||!s->render_world||p->load_state!=7||p->physics.submode!=4)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 const struct ssx3_player_process *t=&s->module->process->player;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists)return ENODATA;
 int taken=0,e=ssx3_player_recovery_handoff(p,s,(packet->first>>12)&1u,0,&taken);if(e||taken)goto done;
 int shared=p->local_human_index>=0&&p->physics.special_motion.active&&
  (packet->first&0x2000u)&&(packet->first&0xc000u);
 if(shared){e=ssx3_player_wall_attempt(p,s,&taken);if(e||taken)goto done;}
 if(p->physics.special_motion.active){
  p->physics.special_motion.active=(packet->first&0xc000u)!=0;
  e=ssx3_player_update_button_animation(p,s,(packet->first>>14)&1u,(packet->first>>15)&1u,&taken);
  if(e||taken)goto done;
 }else{
  e=ssx3_player_update_button_animation(p,s,0,0,&taken);if(e)goto done;
 }
 float x=ssx3_player_input_axis6(packet->first,24),y=ssx3_player_input_axis6(packet->second,0);
 if(packet->first&0x2000u){
  if(!shared){e=ssx3_player_wall_attempt(p,s,&taken);if(e||taken)goto done;}
  y=1.0f;
 }
 e=ssx3_player_ground_reaction(p,s,t,&taken);if(e||taken)goto done;
 e=ssx3_player_control_boost_step(p,t,0,0,s);if(e)goto done;
 int32_t input_index=(int8_t)(packet->first>>16);
 if(p->physics.special_motion.phase&&p->physics.special_motion.index==-1)p->physics.special_motion.index=input_index;
 if(input_index!=p->physics.special_motion.index||input_index==-1)p->physics.special_motion.phase=0;
 if(!p->physics.special_motion.phase&&p->physics.special_motion.index!=-1)p->physics.special_motion.magnitude=-1.0f;
 float magnitude=ssx3_native_original_compare_f32(y,absolute(x))==SSX3_NUM_GREATER?y:absolute(x);
 float angle=ssx3_action_atan2(y,x);
 int preserve=0;
 if(ssx3_native_original_compare_f32(p->physics.special_motion.magnitude,0.0f)!=SSX3_NUM_LESS){
  float threshold=ssx3_native_original_sub_f32(p->physics.special_motion.magnitude,0.5f);
  if(ssx3_native_original_compare_f32(threshold,0.0f)==SSX3_NUM_LESS)threshold=0.0f;
  if(ssx3_native_original_compare_f32(magnitude,threshold)==SSX3_NUM_GREATER||
     ssx3_native_original_compare_f32(magnitude,threshold)==SSX3_NUM_UNORDERED){
   float diff=absolute(ssx3_action_wrap_angle(ssx3_native_original_sub_f32(angle,p->physics.special_motion.angle)));
   if(ssx3_native_original_compare_f32(diff,0x1.921fb6p+0f)!=SSX3_NUM_GREATER)preserve=1;
  }
 }
 if(!preserve){x=y=0.0f;p->physics.special_motion.magnitude=-1.0f;}
 return_channel(&p->channels[SSX3_PLAYER_BEND_260],t->air_input_rate[0],x);
 return_channel(&p->channels[SSX3_PLAYER_CHANNEL_1],t->air_input_rate[0],p->channels[SSX3_PLAYER_BEND_260].current);
 return_channel(&p->channels[SSX3_PLAYER_CHANNEL_5],t->air_input_rate[1],y);
 return_channel(&p->channels[SSX3_PLAYER_BEND_284],t->air_input_rate[2],0.0f);
 uint32_t selected=a->current[2],kind;
 if(!ssx3_animation_process_category(s->animations,a,2,&kind)){e=ENODATA;goto done;}
 if(ssx3_native_float_equal(p->channels[SSX3_PLAYER_CHANNEL_5].current,0.0f)&&
    ssx3_native_float_equal(p->channels[SSX3_PLAYER_BEND_284].current,0.0f)&&
    ssx3_native_float_equal(p->channels[SSX3_PLAYER_BEND_260].current,0.0f)&&!p->physics.special_motion.phase){
  if(selected!=0x11fu&&kind!=9){e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
   p->load_prefix.character_mask,0x11fu,s->render_world->identity_transform);if(e)goto done;}
  e=ssx3_player_physics_change_submode(p,s,5);goto done;
 }
 if(kind!=9){
  float boundary=ssx3_native_original_mul_f32(ssx3_native_original_sub_f32(1.0f,absolute(p->channels[SSX3_PLAYER_BEND_260].current)),0.5f);
  uint32_t choice=ssx3_native_original_compare_f32(boundary,p->channels[SSX3_PLAYER_CHANNEL_5].current)==SSX3_NUM_LESS?10u:9u;
  if(choice!=selected)e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
   p->load_prefix.character_mask,choice,s->render_world->identity_transform);
 }
done:if(e)p->physics.input_failure=e;return e;
}

/*38EF0: complete four-phase contact-recovery owner. Its packet is unused. */
int ssx3_player_contact_recovery_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->module||!s->module->process||!s->animations||!s->render_world||p->load_state!=7||p->physics.submode!=10)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists)return ENODATA;
 const struct ssx3_player_process *t=&s->module->process->player;
 uint32_t selected=a->current[2],choice=selected,kind;int e=0,taken=0;
 return_channel(&p->channels[SSX3_PLAYER_CHANNEL_1],t->contact_recovery_return_rate,p->channels[SSX3_PLAYER_BEND_260].current);
 switch(p->physics.contact_recovery_phase){
 case 0:
  if(selected==0x15u)goto reverse;
  if(ssx3_native_float_equal(p->rotation_348,0.0f)){
   e=ssx3_player_reverse_stance(p,s->render_world,&taken);if(e)goto done;if(taken)goto reverse;
  }
  if(p->physics.mode!=0)goto done;
  ssx3_player_control_steer_channel(p,t,ssx3_native_original_compare_f32(p->channels[SSX3_PLAYER_BEND_260].current,0.0f)==SSX3_NUM_GREATER?0.1f:-0.1f);
  e=ssx3_player_control_boost_step(p,t,0,0,s);if(e)goto done;
  p->rotation_348=0.0f;choice=0xbu;
  if(ssx3_native_original_compare_f32(p->surface_normal[2],0.8f)==SSX3_NUM_LESS)
   ssx3_player_control_pose_channels(p,t,0.0f,0.0f);
  else{
   _mm_storeu_ps(p->velocity,_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(0.97f)));
   __m128 v=_mm_loadu_ps(p->velocity),q=_mm_mul_ps(v,v);
   q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
   float speed=_mm_cvtss_f32(_mm_sqrt_ps(q));
   if(!ssx3_native_float_equal(absolute(p->channels[SSX3_PLAYER_BEND_284].current),1.0f)&&
      ssx3_native_original_compare_f32(speed,t->contact_recovery_speed)!=SSX3_NUM_LESS)
    ssx3_player_control_pose_channels(p,t,0.0f,1.0f);
   else p->physics.contact_recovery_phase=1;
  }
  break;
reverse:
  ssx3_player_control_pose_channels(p,t,0.0f,0.0f);choice=0x15u;break;
 case 1:
  ssx3_player_control_pose_channels(p,t,0.0f,0.0f);ssx3_player_control_steer_channel(p,t,0.0f);
  _mm_storeu_ps(p->velocity,_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(0.93f)));
  if(ssx3_native_original_compare_f32(absolute(p->channels[SSX3_PLAYER_BEND_284].current),0.2f)!=SSX3_NUM_LESS||
     !ssx3_native_float_equal(p->channels[SSX3_PLAYER_BEND_260].current,0.0f))goto done;
  p->physics.contact_recovery_phase=2;
  e=ssx3_player_queue_reaction(p,s->players,p->score_winner_178==1?1:4,0.0f);if(e)goto done;
  choice=4;break;
 case 2:{
  memcpy(p->velocity,s->render_world->zero_vector,sizeof p->velocity);
  a->transform_parameter=UINT32_C(0x3f400000);
  e=ssx3_player_update_reaction(p,s);
  a->transform_parameter=UINT32_C(0x3f800000);if(e)goto done;
  if(!ssx3_animation_process_category(s->animations,a,1,&kind)){e=ENODATA;goto done;}
  if(kind)goto done;
  if(ssx3_native_original_compare_f32(p->contact_elapsed_4d0,10.0f)!=SSX3_NUM_GREATER){
   if(getenv("SSX3_NATIVE_TEST_HUD47_FINISH_TRACE"))fprintf(stderr,"HUD47_FINISH_REASON reason=recovery player=%d contact=%g submode=%d phase=%d position=%g/%g/%g\n",p->selection_index,(double)p->contact_elapsed_4d0,p->physics.submode,p->physics.contact_recovery_phase,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2]);
   p->contact_elapsed_4d0=10.0f;
  }
  p->physics.contact_recovery_phase=3;goto done;
 }
 case 3:memcpy(p->velocity,s->render_world->zero_vector,sizeof p->velocity);goto done;
 default:goto done;
 }
 if(choice!=selected)e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,choice,s->render_world->identity_transform);
done:if(e)p->physics.input_failure=e;return e;
}

/*3B320: real landing turn, Rider future transform and score mutation. */
static int landing_turn(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int negative)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!p->metrics||!s->render_world)return ENODATA;
 p->physics.landing.value=negative?ssx3_native_original_sub_f32(p->physics.landing.value,0x1.921fb6p+0f):
  ssx3_native_original_add_f32(p->physics.landing.value,0x1.921fb6p+0f);
 uint32_t state=p->reset.value_390,selection=0,newstate=state;float angle=0.0f;int change_stance=0,stance=0;
 switch(state){
 case 1:angle=negative?-0x1.921fb6p+0f:0x1.921fb6p+0f;selection=negative?0x31u:0x32u;newstate=negative?3u:4u;break;
 case 2:angle=negative?0x1.921fb6p+0f:-0x1.921fb6p+0f;selection=negative?0x35u:0x34u;newstate=negative?4u:3u;change_stance=1;break;
 case 3:angle=negative?0x1.921fb6p+1f:0.0f;selection=0x33u;newstate=negative?2u:1u;change_stance=negative;stance=1;break;
 case 4:angle=negative?0.0f:0x1.921fb6p+1f;selection=0x36u;newstate=negative?1u:2u;change_stance=!negative;stance=1;break;
 default:break;
 }
 int e=0;
 if(selection){
  if(change_stance){p->current_stance=(uint8_t)stance;a->transform_enabled=(uint8_t)stance;
   struct ssx3_player_channel *c=&p->channels[SSX3_PLAYER_CHANNEL_6];
   c->current=ssx3_native_original_negate_f32(c->current);c->target=ssx3_native_original_negate_f32(c->target);
  }
  e=ssx3_player_animation_future_turn(a,angle,s->render_world->unit_axes[2],s->render_world->homogeneous_origin);if(e)return e;
  e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
   p->load_prefix.character_mask,selection,s->render_world->identity_transform);if(e)return e;
  p->reset.value_390=newstate;
 }
 p->metrics->trick.air_state=(int32_t)p->reset.value_390;
 float amount=ssx3_rider_metrics_set_rotation(p->metrics,p->physics.landing.value);
 return ssx3_player_apply_score_gain(p,amount,1);
}

/*3B870: landing input, including the real score, Rider and Sound calls.
 *The special-action transfer joins its real embedded submode12 owner. */
int ssx3_player_landing_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet||!s->module||!s->module->process||!s->animations||!s->render_world||p->load_state!=7||p->physics.submode!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 const struct ssx3_player_process *t=&s->module->process->player;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists)return ENODATA;
 int taken=0,e=ssx3_player_recovery_handoff(p,s,(packet->first>>12)&1u,0,&taken);if(e||taken)goto done;
 uint32_t kind;
 if(p->physics.mode==1){
  if(!ssx3_animation_process_category(s->animations,a,2,&kind)){e=ENODATA;goto done;}
  if(kind==14&&!a->lists[2].head){e=ENODATA;goto done;}
  if(kind!=14||(a->lists[2].head->event_active&1u)){
   e=ssx3_player_finish_posture(p,s);if(e)goto done;
   e=ssx3_player_physics_change_submode(p,s,ssx3_native_float_equal(ssx3_player_input_axis6(packet->second,0),0.0f)?4:5);goto done;
  }
 }
 e=ssx3_player_jump_buttons(p,s,(packet->first>>14)&1u,(packet->first>>13)&1u,&taken);if(e||taken)goto done;
 int32_t index=(int32_t)((packet->first>>17)&255u);if(index&128)index-=256;
 if(index!=-1){
  if(ssx3_native_original_compare_f32(p->effect_intensity_35c,0.0f)==SSX3_NUM_GREATER&&(p->effect_value_ad4&2u)){
   p->physics.special_trick.index=index;
   e=ssx3_player_physics_change_submode(p,s,12);goto done;
  }
  if(index!=p->physics.landing.index){struct ssx3_native_sound_context *sound;
   e=ssx3_player_sound_binding(p,&sound);if(!e)e=ssx3_sound_player_landing_input_cue(sound,p);if(e)goto done;
  }
 }
 p->physics.landing.index=index;
 e=ssx3_player_control_boost_step(p,t,(packet->first>>16)&1u,(packet->first>>15)&1u,s);if(e)goto done;
 ssx3_player_control_channel_29c(p,t,ssx3_player_input_axis6(packet->first,25));
 ssx3_player_control_pose_channels(p,t,0.0f,0.0f);
 e=ssx3_player_update_reaction(p,s);if(e)goto done;
 e=ssx3_player_update_nearby_reaction(p,s);if(e)goto done;
 if(!ssx3_animation_process_category(s->animations,a,2,&kind)){e=ENODATA;goto done;}
 float lean=ssx3_player_input_axis6(packet->second,6),turn=ssx3_player_input_axis6(packet->second,0);
 if(kind==14){
  if(!a->lists[2].head){e=ENODATA;goto done;}
  if(!(a->lists[2].head->event_active&1u))goto done;
  e=ssx3_player_ground_lean_axis(p,s,lean,&taken);if(e||taken)goto done;
  if(!ssx3_native_float_equal(turn,0.0f))e=landing_turn(p,s,ssx3_native_original_compare_f32(turn,0.0f)==SSX3_NUM_LESS);
  goto done;
 }
 e=ssx3_player_ground_lean_axis(p,s,lean,&taken);if(e||taken)goto done;
 if(ssx3_native_float_equal(turn,0.0f))turn=lean;
 if(!ssx3_native_float_equal(turn,0.0f)){
  return_channel(&p->channels[SSX3_PLAYER_CHANNEL_6],t->landing_transition_step,0.0f);
  e=landing_turn(p,s,ssx3_native_original_compare_f32(turn,0.0f)==SSX3_NUM_LESS);goto done;
 }
 if(!ssx3_animation_process_category(s->animations,a,2,&kind)){e=ENODATA;goto done;}
 if(kind==10){return_channel(&p->channels[SSX3_PLAYER_CHANNEL_6],t->landing_transition_step,0.0f);goto done;}
 float target=clamp(ssx3_native_original_mul_f32(p->physics.mode4_contact.value_18,1.2f),-1.0f,1.0f);
 return_channel(&p->channels[SSX3_PLAYER_CHANNEL_6],t->landing_transition_step,target);
 uint32_t choice=p->reset.value_390==4?0x14u:p->reset.value_390==3?0x13u:0x12u;
 if(choice!=a->current[2])e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,choice,s->render_world->identity_transform);
done:if(e)p->physics.input_failure=e;return e;
}

/*3F4F0: complete special-trick packet owner over its authored four rows. */
int ssx3_player_special_trick_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet||!s->module||!s->module->process||!s->animations||!s->render_world||p->load_state!=7||p->physics.submode!=12)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 int32_t index=p->physics.special_trick.index;if(index<0||index>=4)return ENOTSUP;
 const uint32_t *row=ssx3_player_special_trick_table[index];
 const struct ssx3_player_process *t=&s->module->process->player;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;if(!a||!a->lists)return ENODATA;
 int e=0,taken=0;
 e=ssx3_player_recovery_handoff(p,s,(packet->first>>12)&1u,0,&taken);if(e||taken)goto done;
 e=ssx3_player_ground_reaction(p,s,t,&taken);if(e)goto done;
 if(taken){
  if(p->physics.special_trick.phase==1)e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
   p->load_prefix.character_mask,row[6],s->render_world->identity_transform);
  goto done;
 }
 e=ssx3_player_control_boost_step(p,t,(packet->first>>14)&1u,(packet->first>>13)&1u,s);if(e)goto done;
 ssx3_player_control_channel_29c(p,t,ssx3_player_input_axis6(packet->first,23));
 ssx3_player_control_pose_channels(p,t,0.0f,0.0f);
 struct ssx3_player_channel *c=&p->channels[SSX3_PLAYER_CHANNEL_6];
 if(p->physics.special_trick.phase==0){
  return_channel(c,t->special_trick_return_rate,0.0f);
  struct ssx3_menu_animation_node *node=a->lists[2].head;if(!node){e=ENODATA;goto done;}
  if(node->events_wrapped){
   e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
    p->load_prefix.character_mask,row[4],s->render_world->identity_transform);if(e)goto done;
   node=a->lists[2].head;if(!node){e=ENODATA;goto done;}
   node->transform_parameter=UINT32_C(0x3f800000);p->physics.special_trick.phase=1;
  }
 }
 if(p->physics.special_trick.phase==1){
  int32_t packet_index=(int32_t)((packet->first>>15)&255u);if(packet_index&128)packet_index-=256;
  if(packet_index==index&&p->physics.mode!=0){
   struct ssx3_menu_animation_node *node=a->lists[2].head;if(!node){e=ENODATA;goto done;}
   if(a->current[2]!=row[6]||node->events_wrapped){
    return_channel(c,t->special_trick_return_rate,p->physics.mode==4?p->physics.mode4_contact.value_18:0.0f);
    uint32_t selection=ssx3_native_original_compare_f32(absolute(c->current),0.1f)==SSX3_NUM_LESS?row[4]:row[5];
    if(a->current[2]!=selection)e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
      p->load_prefix.character_mask,selection,s->render_world->identity_transform);
    if(e)goto done;
   }
  }else{
   e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
    p->load_prefix.character_mask,row[7],s->render_world->identity_transform);if(e)goto done;
   struct ssx3_menu_animation_node *node=a->lists[2].head;if(!node){e=ENODATA;goto done;}
   node->transform_parameter=UINT32_C(0x3f800000);p->physics.special_trick.phase=2;
  }
 }
 if(p->physics.special_trick.phase==2){
  return_channel(c,t->special_trick_return_rate,0.0f);
  uint32_t kind;if(!ssx3_animation_process_category(s->animations,a,2,&kind)){e=ENODATA;goto done;}
  if(kind==21){struct ssx3_menu_animation_node *node=a->lists[2].head;if(!node){e=ENODATA;goto done;}
   if(!node->events_wrapped&&!(node->event_active&1u))goto done;
  }
  if(p->physics.mode==4){e=ssx3_player_landing_animation(p,s,0);if(!e)e=ssx3_player_physics_change_submode(p,s,7);}
  else{e=ssx3_player_finish_posture(p,s);if(!e)e=ssx3_player_physics_change_submode(p,s,p->physics.mode==1?5:0);}
  if(e)goto done;
  float gain;e=ssx3_player_finish_special_score(p,(int32_t)p->reset.value_390,&gain);if(e)goto done;
  e=ssx3_player_apply_score_gain(p,gain,1);if(e)goto done;
  if(p->effect_mode_360<10){++p->effect_mode_360;if(p->effect_mode_360==10)p->effect_intensity_35c=60.0f;}
 }
done:if(e)p->physics.input_failure=e;return e;
}
