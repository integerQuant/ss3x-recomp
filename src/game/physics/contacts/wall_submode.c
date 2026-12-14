#include "physics/contacts/wall_submode.h"
#include "player/state/owner.h"
#include "player/state/process.h"
#include "player/state/reset.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/animation/owner.h"
#include "player/animation/initial_animation.h"
#include "player/animation/ops.h"
#include "player/state/lifecycle.h"
#include "audio/gameplay/sound_player_special.h"
#include "player/animation/pose_math.h"
#include "physics/ground/ground_contact.h"
#include "physics/control/input.h"
#include "physics/air/recovery.h"
#include "player/state/transition.h"
#include "physics/ground/ground_reaction.h"
#include "physics/contacts/contact_physics.h"
#include "frontend/scenes/mesh_scene.h"
#include "gameplay/metrics/scores.h"
#include "grid/objects/object.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "player/physics/step_time.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static const struct {uint32_t selection;uint8_t turn;} animations[7][2]={
 {{0x1b6u,0},{0x1b6u,0}},{{0x2cu,0},{0x27u,0}},{{0x2du,0},{0x28u,0}},
 {{0x2eu,1},{0x29u,1}},{{0x2fu,0},{0x2au,0}},{{0x30u,1},{0x2bu,1}},{{0x2fu,0},{0x2au,0}}
};
int ssx3_player_wall_submode_configure(struct ssx3_player_wall_submode *o,const struct ssx3_player *p,
 const struct ssx3_player_process *t,float duration,const struct ssx3_player_ground_contact *contact,int reverse)
{
 if(!o||!p||!t||!contact)return EINVAL;
 o->duration=duration;o->reverse=reverse!=0;
 __m128 v=_mm_loadu_ps(p->velocity),q=_mm_mul_ps(v,v);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(q));
 o->fast=ssx3_native_pc24_compare_registers(ssx3_native_pc24_mul_pair_extended(t->wall_high_speed,0x1.bc71c8p+4f),speed)==SSX3_NUM_LESS;
 o->object_flag=contact->object&&(contact->object->draw.lighting_subject.flags&1u);return 0;
}
int ssx3_player_wall_select_animation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,unsigned kind,unsigned reverse)
{
 if(!p||!s||!s->render_world||kind>=7||reverse>=2)return EINVAL;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;if(!a)return ENODATA;
 const struct ssx3_render_world *w=s->render_world;
 if(animations[kind][reverse].turn){
  float axis[4]={p->transform[8],p->transform[9],p->transform[10],0.0f},orientation[4];
  ssx3_animation_quaternion_product(orientation,axis,p->orientation);memcpy(p->orientation,orientation,sizeof orientation);
  int e=ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);if(e)return e;
  e=ssx3_player_script_animation_turn(a,0x1.921fb6p+1f,w->unit_axes[2],w->homogeneous_origin);if(e)return e;
 }
 return ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,animations[kind][reverse].selection,w->identity_transform);
}
int ssx3_player_wall_submode_enter(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->module||!s->module->process||!s->render_world)return EINVAL;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;if(!a||!a->lists)return ENODATA;
 const struct ssx3_player_process *t=&s->module->process->player;
 struct ssx3_player_wall_submode *o=&p->physics.wall_submode;
 p->channels[SSX3_PLAYER_CHANNEL_1].target=0.0f;p->channels[SSX3_PLAYER_CHANNEL_1].step=t->submode11_exit_step;
 p->channels[SSX3_PLAYER_BEND_260].target=0.0f;p->channels[SSX3_PLAYER_BEND_260].step=t->submode11_exit_step;
 p->reset.value_394=1;
 struct ssx3_native_sound_context *sound;int e=ssx3_player_sound_binding(p,&sound);if(e)return e;
 e=ssx3_sound_player_wall_cue(sound,p);if(e)return e;
 if(o->reverse>=2)return EINVAL;
 float duration;e=ssx3_player_initial_animation_duration(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,animations[1][o->reverse].selection,&duration);if(e)return e;
 float rate=ssx3_native_original_div_f32(duration,o->duration);
 /*Rider+2C and node+90 share the existing raw rate backing. A duplicate
  *owner float would silently lose this value during20DC80 installation. */
 memcpy(&a->transform_parameter,&rate,sizeof rate);
 e=ssx3_player_wall_select_animation(p,s,p->reset.value_394,o->reverse);if(e)return e;
 a->transform_parameter=UINT32_C(0x3f800000);o->elapsed=0.0f;
 e=ssx3_menu_animation_list_fade(a,1,0.33f);if(e)return e;
 return ssx3_menu_animation_list_fade(a,0,0.33f);
}
static float absolute(float x)
{uint32_t b;memcpy(&b,&x,4);b&=0x7fffffffu;memcpy(&x,&b,4);return x;}
static int less(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static int greater(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
int ssx3_player_wall_balance_timed(struct ssx3_player *p,const struct ssx3_player_process *t,
 const struct ssx3_replay_input_record *packet,int *departed,const struct ssx3_player_step_time *time)
{
 if(!p||!t||!packet||!departed)return EINVAL;
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 struct ssx3_player_wall_submode *o=&p->physics.wall_submode;
 struct ssx3_player_channel *roll=&p->channels[SSX3_PLAYER_ROLL_2C0],*axis=&p->channels[SSX3_PLAYER_CHANNEL_7];
 float dt=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.111112p-6f);
 float elapsed=time->rate==60?dt:ssx3_native_original_mul_f32(p->reset.value_36c,time->seconds);
 o->duration=ssx3_native_original_add_f32(o->duration,elapsed);*departed=0;
 if(!(packet->first&0x2000u)||!less(absolute(roll->current),1.0f)){
  p->reset.value_394=o->object_flag&&less(absolute(roll->current),0.25f)?6:
   less(roll->current,-0.05f)?4:5;*departed=1;return 0;
 }
 float input=ssx3_player_input_axis6(packet->first,14);
 if(p->current_stance)input=ssx3_native_original_negate_f32(input);
 if(o->reverse==1)input=ssx3_native_original_negate_f32(input);
 axis->target=input;axis->step=ssx3_native_original_mul_f32(dt,5.0f);
 o->elapsed=ssx3_player_channel_approach(o->elapsed,input,ssx3_native_original_mul_f32(t->wall_balance[6],elapsed));
 float sign=o->elapsed;
 if(less(sign,0.0f))sign=-1.0f;
 else if(greater(sign,0.0f))sign=1.0f;
 else if(greater(o->duration,t->wall_balance[0])||!ssx3_native_float_equal(roll->current,0.0f))
  sign=less(roll->current,0.0f)?-1.0f:1.0f;
 double fraction=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),t->wall_balance[1]);
 float blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(fraction,o->duration));
 /*The actual TEST05 clamps unordered values here as well. */
 if(!less(blend,1.0f))blend=1.0f;
 float inverse=ssx3_native_original_sub_f32(1.0f,blend);
 float low=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(
  ssx3_native_pc24_mul_pair_extended(inverse,t->wall_balance[2]),ssx3_native_pc24_mul_pair_extended(t->wall_balance[4],blend)));
 float high=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(
  ssx3_native_pc24_mul_pair_extended(inverse,t->wall_balance[3]),ssx3_native_pc24_mul_pair_extended(t->wall_balance[5],blend)));
 float amount=absolute(roll->current);
 double first=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,amount),low);
 double second=ssx3_native_pc24_mul_pair_extended(high,amount);
 float rate=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(first,second));
 roll->target=sign;roll->step=ssx3_native_original_mul_f32(rate,dt);return 0;
}
int ssx3_player_wall_balance(struct ssx3_player *p,const struct ssx3_player_process *t,
 const struct ssx3_replay_input_record *packet,int *departed)
{
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_init(&time,60);if(e)return e;
 return ssx3_player_wall_balance_timed(p,t,packet,departed,&time);
}
static int select_wall_return(struct ssx3_player *p,const struct ssx3_player_reset_services *s,uint32_t choice)
{return ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
 p->load_prefix.character_mask,choice,s->render_world->identity_transform);}
int ssx3_player_wall_submode_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet||!s->module||!s->module->process||!s->render_world||p->load_state!=7||p->physics.submode!=11)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!p->metrics)return ENODATA;
 struct ssx3_player_wall_submode *o=&p->physics.wall_submode;
 int taken=0,e=ssx3_player_recovery_handoff(p,s,(packet->first>>12)&1u,0,&taken);if(e||taken)goto done;
 struct ssx3_menu_animation_node *node=a->lists[2].head;if(!node){e=ENODATA;goto done;}
 if(p->reset.value_394==1){
  if(!node->events_wrapped)goto done;
  p->reset.value_394=(!(packet->first&0x2000u)||o->fast)?3:2;
  e=ssx3_player_apply_score_gain(p,ssx3_rider_metrics_begin_wall(p->metrics,p->reset.value_394==3?2:1),1);if(e)goto done;
  e=ssx3_player_wall_select_animation(p,s,p->reset.value_394,o->reverse);if(e)goto done;
  o->duration=0.0f;goto done;
 }
 if(p->reset.value_394==2){
  struct ssx3_player_step_time time;e=ssx3_player_step_time_read(s,&time);if(e)goto done;
  e=ssx3_player_wall_balance_timed(p,&s->module->process->player,packet,&taken,&time);if(e||!taken)goto done;
  if(!a->scene){e=ENODATA;goto done;}
  float root[8];e=ssx3_player_bent_root(p,a->scene,s->render_world,root);if(e)goto done;
  memcpy(p->motion.position,root,4*sizeof(float));memcpy(p->orientation,root+4,4*sizeof(float));
  e=ssx3_player_update_transform(p,s->render_world->normalization_refinement,s->render_world->normalization_half);if(e)goto done;
  p->channels[SSX3_PLAYER_BEND_260]=(struct ssx3_player_channel){0};
  p->channels[SSX3_PLAYER_BEND_278]=(struct ssx3_player_channel){0};
  p->channels[SSX3_PLAYER_ROLL_2C0]=(struct ssx3_player_channel){0};
  e=ssx3_player_wall_select_animation(p,s,p->reset.value_394,o->reverse);goto done;
 }
 if(p->physics.mode==5){
  float contribution;e=ssx3_player_finish_wall_score(p,&contribution);if(e)goto done;
  e=ssx3_player_apply_score_gain(p,contribution,1);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,s,1);if(e)goto done;
 }
 /*20D7B0(2) selects the first real node; the separate1 is24230's bit. */
 node=a->lists[2].head;if(!node){e=ENODATA;goto done;}
 if(node->event_active&(UINT64_C(1)<<1)){
  e=ssx3_player_ground_reaction(p,s,&s->module->process->player,&taken);if(e||taken)goto done;
  if(p->physics.mode==0){e=select_wall_return(p,s,0x3du);if(!e)e=ssx3_player_physics_change_submode(p,s,0);goto done;}
 }else if(p->physics.mode==1){
  struct ssx3_player_contact_physics *c=p->contact_physics;if(!c){e=ENODATA;goto done;}
  if(c->state==1||c->state==3){
   float depth=ssx3_native_original_sub_f32(c->depth,c->depth_reference);
   if(greater(depth,0.0f)){
    double remaining=ssx3_native_pc24_sub_extended(node->channel[0].end_time,node->channel[0].time);
    float rate=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(remaining,depth));
    if(less(rate,0.5f))rate=0.5f;else if(greater(rate,2.0f))rate=2.0f;
    memcpy(&node->transform_parameter,&rate,sizeof rate);
   }
  }
 }
 node=a->lists[2].head;if(!node){e=ENODATA;goto done;}
 if(node->events_wrapped){
  int air=p->physics.mode==1;e=select_wall_return(p,s,air?0x11fu:0x3du);
  if(!e)e=ssx3_player_physics_change_submode(p,s,air?4:0);
 }
done:if(e)p->physics.input_failure=e;return e;
}
