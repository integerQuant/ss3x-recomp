#include "player/state/owner.h"
#include "player/state/reset.h"
#include "player/physics/step_time.h"
#include "player/state/transition.h"
#include "physics/ground/ground_frame.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include <errno.h>


#include "player/animation/initial_animation.h"
#include "rendering/renderer/owner.h"
/* 3C060: the real stance switch also folds the current spin and installs
 * authored selection 0x120. Keep FRNDINT's floating result and parity test. */
static int rotation_reverse_stance(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int *taken)
{
 if(!p||!s||!s->render_world||!taken)return EINVAL;
 *taken=0;int switched=0;int e=ssx3_player_reverse_stance(p,s->render_world,&switched);if(e||!switched)return e;
 struct ssx3_player_rotation_pose *r=&p->physics.rotation_pose;
 float shifted=ssx3_native_original_add_f32(r->angle_current[0],0x1.921fb6p+1f);
 r->angle_current[0]=ssx3_action_wrap_angle(shifted);
 r->angle_current[1]=ssx3_native_original_negate_f32(r->angle_current[1]);
 r->angle_offset[1]=ssx3_native_original_negate_f32(r->angle_offset[1]);
 r->angle_history[0]=ssx3_native_original_negate_f32(r->angle_history[0]);
 r->angle_goal[0]=ssx3_native_original_negate_f32(r->angle_goal[0]);
 e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,0x120u,s->render_world->identity_transform);
 if(!e)*taken=1;return e;
}

#include "player/state/lifecycle.h"
#include "player/state/process.h"
#include "player/state/service_scale.h"
#include "player/animation/sound.h"
#include "gameplay/metrics/scores.h"
#include "frontend/animation/owner.h"
#include "player/animation/process.h"
#include "services/game/game_services.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "audio/gameplay/sound_player_special.h"
#include <string.h>

static int air_select(struct ssx3_player *p,const struct ssx3_player_reset_services *s,uint32_t choice,uint8_t restart)
{
 return ssx3_player_initial_animation_select_restart(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,choice,restart,s->render_world->identity_transform);
}
static int air_category(struct ssx3_player *p,const struct ssx3_player_reset_services *s,uint32_t *kind)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 return a&&s->animations&&ssx3_animation_process_category(s->animations,a,2,kind)?0:ENODATA;
}
static int air_rate(struct ssx3_player *p,unsigned list,float rate)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||list>=6||!a->lists[list].head)return ENODATA;
 memcpy(&a->lists[list].head->transform_parameter,&rate,4);return 0;
}
static int air_choice(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 int32_t group,uint8_t special,unsigned field,uint32_t *out)
{
 if(group<0||group>=15||p->selection_index<0)return ERANGE;
 return ssx3_player_service_trick_choice(s->characters,s->service_data,(unsigned)p->selection_index,
  (unsigned)group,special,field,out);
}
static int air_score_start(struct ssx3_player *p,int32_t id)
{
 float contribution;int e=ssx3_player_start_trick_score(p,id,&contribution);
 return e?e:ssx3_player_apply_score_gain(p,contribution,1);
}
static int air_score_end(struct ssx3_player *p,int32_t id)
{
 float contribution;int e=ssx3_rider_metrics_end_trick(p->metrics,id,&contribution);
 return e?e:ssx3_player_apply_score_gain(p,contribution,1);
}
/* 3CCC0: authored trick selection/progression over the actual animation,
 * profile catalog and RiderMetrix owners. This is a synchronous child of
 * 3D650; no independent timer, pending event or completion is invented. */
static int air_trick_update(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 int32_t action,uint8_t held,int *active)
{
 if(!p||!s||!s->module||!s->module->process||!s->render_world||!active)return EINVAL;
 struct ssx3_player_rotation_pose *r=&p->physics.rotation_pose;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!p->metrics||!s->characters||!s->service_data)return ENODATA;
 const struct ssx3_player_process *t=&s->module->process->player;
 int present=0,e=ssx3_player_service_kind_access(p,3,&present);if(e)return e;
 double ratio;e=ssx3_player_service_score_gain(s->characters,s->service_data,(unsigned)p->selection_index,
  p->speed_stat_override_adc,&ratio);if(e)return e;
 double rate=ssx3_native_pc24_sub_extended(t->trick_score_stat_multiplier,1.0f);
 rate=ssx3_native_pc24_mul_registers(rate,ratio);rate=ssx3_native_pc24_add_memory_extended(rate,1.0f);
 float playback=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(rate,t->trick_score_base));
 e=ssx3_player_service_kind_access(p,6,&present);if(e)return e;
 uint8_t special=p->effect_mode_360>=5;uint32_t category,choice;struct ssx3_menu_animation_node *node;
 if(r->trick_phase==0){
  if(action==-1){
   if(r->selection!=-1){e=air_rate(p,2,-1.0f);if(e)return e;e=air_select(p,s,0x11fu,0);if(e)return e;r->selection=-1;}
  }else if(action!=r->selection){
   r->selection=action;e=air_category(p,s,&category);if(e)return e;
   const struct ssx3_game_trick_group *row=ssx3_game_services_trick_group((unsigned)action);if(!row)return ERANGE;
   e=air_select(p,s,row->field[0],category==0x12u);if(e)return e;
   e=air_rate(p,2,playback);if(e)return e;
  }else{
   node=a->lists[2].head;if(!node)return ENODATA;
   if(node->event_active&UINT64_C(1))r->trick_phase=1;
  }
 }
 if(r->trick_phase==1){
  node=a->lists[2].head;if(!node)return ENODATA;
  if(node->event_active&UINT64_C(2)){
   const struct ssx3_game_trick_group *row=ssx3_game_services_trick_group((unsigned)r->selection);if(!row)return ERANGE;
   e=air_score_start(p,row->field[2]);if(e)return e;
   e=air_rate(p,2,0.0f);if(e)return e;
   if(row->field[1]!=0x1b6u){e=air_select(p,s,row->field[1],0);if(e)return e;e=air_rate(p,1,playback);if(e)return e;}
   r->trick_phase=2;
  }
 }
 if(r->trick_phase==2){
  const struct ssx3_game_trick_group *row=ssx3_game_services_trick_group((unsigned)r->selection);if(!row)return ERANGE;
  if(action!=r->selection){
   e=air_score_end(p,row->field[2]);if(e)return e;
   e=ssx3_menu_animation_list_fade(a,1,0.33f);if(e)return e;e=air_rate(p,2,playback);if(e)return e;r->trick_phase=5;
  }else if(held){
   e=ssx3_menu_animation_list_fade(a,1,0.1f);if(e)return e;
   e=ssx3_menu_animation_list_fade(a,2,0.1f);if(e)return e;
   choice=0x1b6u;
   if(!ssx3_native_float_equal(p->effect_intensity_35c,0.0f)&&(p->effect_value_ad4&1u)){
    e=air_choice(p,s,r->selection,special,0,&choice);if(e)return e;
   }
   if(choice==0x1b6u)choice=row->field[3];
   e=air_select(p,s,choice,0);if(e)return e;
   struct ssx3_native_sound_context *sound;e=ssx3_player_sound_binding(p,&sound);if(e)return e;
   e=ssx3_sound_player_air_trick_cue(sound,p);if(e)return e;
   e=air_rate(p,2,playback);if(e)return e;r->trick_phase=3;
  }
 }
 if(r->trick_phase==3){
  node=a->lists[2].head;if(!node)return ENODATA;
  if(action==r->selection&&held&&(node->event_active&UINT64_C(2))){
   e=air_rate(p,2,0.0f);if(e)return e;e=air_category(p,s,&category);if(e)return e;
   const struct ssx3_game_trick_group *row=ssx3_game_services_trick_group((unsigned)r->selection);if(!row)return ERANGE;
   if(category==0x13u)choice=row->field[5];
   else {e=air_choice(p,s,r->selection,special,2,&choice);if(e)return e;}
   e=air_score_start(p,(int32_t)choice);if(e)return e;
   if(category==0x13u)choice=row->field[4];
   else {e=air_choice(p,s,r->selection,special,1,&choice);if(e)return e;}
   if(choice!=0x1b6u){e=air_select(p,s,choice,0);if(e)return e;e=air_rate(p,1,playback);if(e)return e;}
   r->trick_phase=4;
  }else if(node->event_active&(UINT64_C(2)|UINT64_C(4)|UINT64_C(8))){
   e=air_category(p,s,&category);if(e)return e;
   const struct ssx3_game_trick_group *row=ssx3_game_services_trick_group((unsigned)r->selection);if(!row)return ERANGE;
   if(category==0x13u)choice=row->field[5];
   else {e=air_choice(p,s,r->selection,special,2,&choice);if(e)return e;}
   e=air_score_start(p,(int32_t)choice);if(e)return e;
   e=air_score_end(p,(int32_t)choice);if(e)return e;r->trick_phase=5;
  }
 }
 if(r->trick_phase==4&&(action!=r->selection||!held)){
  e=air_category(p,s,&category);if(e)return e;
  const struct ssx3_game_trick_group *row=ssx3_game_services_trick_group((unsigned)r->selection);if(!row)return ERANGE;
  if(category==0x13u)choice=row->field[5];
  else {e=air_choice(p,s,r->selection,special,2,&choice);if(e)return e;}
  e=air_score_end(p,(int32_t)choice);if(e)return e;
  e=ssx3_menu_animation_list_fade(a,1,0.33f);if(e)return e;
  e=air_rate(p,2,playback);if(e)return e;r->trick_phase=5;
 }
 e=air_category(p,s,&category);if(e)return e;
 if(r->trick_phase==5){
  node=a->lists[2].head;if(!node)return ENODATA;
  if(category==2u||(node->event_active&UINT64_C(8))){
   if(category==0x14u&&held&&action!=-1){
    e=air_choice(p,s,action,special,0,&choice);if(e)return e;
    if(choice!=0x1b6u){
     r->selection=action;e=ssx3_menu_animation_list_fade(a,1,0.33f);if(e)return e;
     e=air_select(p,s,choice,1);if(e)return e;e=air_rate(p,2,playback);if(e)return e;
     r->trick_phase=3;*active=1;return 0;
    }
   }
   r->selection=-1;r->trick_phase=0;
  }
 }
 *active=category==0x12u||category==0x13u||category==0x14u;return 0;
}

#include "physics/control/input.h"
#include "physics/air/recovery.h"
#include "physics/control/control.h"
#include "physics/ground/ground_reaction.h"
#include "physics/contacts/wall_contact.h"
#include "physics/air/jump_frame.h"
#include "replay/replay_input_history.h"
struct air_axes {float first,second,aux_first,aux_second,forced_step;int32_t direction,previous_state;int trick_active;};
/* 3D650's source-ordered packet prefix and rotation-start transition.
 * The remaining per-axis solver and authored selection are joined below
 * before this private operation can be offered for integration. */
static int air_input_prefix(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet,struct air_axes *axes,int *finished)
{
 struct ssx3_player_rotation_pose *r=&p->physics.rotation_pose;
 const struct ssx3_player_process *t=&s->module->process->player;
 int taken=0,e=ssx3_player_recovery_handoff(p,s,(uint8_t)((packet->first>>12)&1u),0,&taken);
 if(e||taken){*finished=1;return e;}
 if((packet->first&0x2000u)&&r->state==3){
  /* Source passes the boolean decoded from second+6; 29660 never reads it. */
  e=ssx3_player_wall_attempt(p,s,&taken);if(e||taken){*finished=1;return e;}
 }
 e=ssx3_player_ground_reaction(p,s,t,&taken);if(e||taken){*finished=1;return e;}
 axes->first=ssx3_player_input_axis6(packet->first,24);
 axes->second=ssx3_player_input_axis6(packet->second,0);
 axes->aux_first=ssx3_player_input_axis6(packet->second,6);
 axes->aux_second=ssx3_player_input_axis6(packet->second,12);
 int32_t action=(int8_t)(packet->first>>16),old_phase=r->phase;
 int pressed=(packet->first&0x8000u)!=0;
 if(!old_phase){
  if(pressed&&(!ssx3_native_float_equal(axes->aux_second,0.0f)||!ssx3_native_float_equal(axes->aux_first,0.0f)))r->phase=2;
 }else if(!ssx3_native_float_equal(axes->first,0.0f)||!ssx3_native_float_equal(axes->second,0.0f))r->phase=0;
 if(r->phase==2){if(pressed)action=-1;else r->phase=1;}
 if(r->phase==1||r->phase==2){
  if(ssx3_native_float_equal(axes->aux_second,0.0f)&&ssx3_native_float_equal(axes->aux_first,0.0f)&&
     ssx3_native_original_compare_f32(r->neutral_hold_time,0.3f)==SSX3_NUM_GREATER)r->phase=0;
  if(ssx3_native_float_equal(axes->first,0.0f))axes->first=axes->aux_second;
  if(ssx3_native_float_equal(axes->second,0.0f))axes->second=axes->aux_first;
  axes->aux_second=axes->aux_first=0.0f;
 }
 int trick=0;e=air_trick_update(p,s,action,(uint8_t)((packet->first>>14)&1u),&trick);if(e)return e;
 axes->trick_active=trick;if(!trick&&r->phase==3)r->phase=0;
 p->animation_state_398=0;
 uint32_t d=(packet->second>>18)&3u;axes->direction=(d&2u)?(int32_t)d-4:(int32_t)d;
 axes->forced_step=t->air_tuning_438;
 if(axes->direction==-1||axes->direction==1){
  axes->first=(float)axes->direction;axes->forced_step=t->air_tuning_43c;
  enum ssx3_numeric_order current=ssx3_native_original_compare_f32(r->angle_offset[1],0.0f);
  p->animation_state_398=(current==SSX3_NUM_LESS||
   (current==SSX3_NUM_EQUAL&&axes->direction<0))?2:1;
 }
 e=ssx3_player_control_boost_step(p,t,0,0,s);if(e)return e;
 axes->previous_state=r->state;
 if(trick)axes->aux_first=axes->aux_second=0.0f;
 if(!trick&&r->state==3){
  struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;if(!a)return ENODATA;
  if(a->current[2]!=0x120u){
   int reversed=0;e=rotation_reverse_stance(p,s,&reversed);if(e)return e;
   if(!reversed&&(!ssx3_native_float_equal(axes->first,0.0f)||!ssx3_native_float_equal(axes->second,0.0f))){
    e=ssx3_player_jump_quantize_axes(&axes->second,&axes->first,0x1.921fb6p-1f,0.0f);if(e)return e;
    ssx3_player_rotation_install_goals(r,axes->second,axes->first);
    r->phase_value[0]=r->phase_value[1]=0.0f;
    r->rate[0]=p->rotation_348=t->air_rotation_minimum;
    r->rate[1]=p->rotation_34c=ssx3_native_original_mul_f32(t->air_rotation_minimum,0x1.555556p-1f);
    r->state=0;float score;e=ssx3_player_begin_air_score(p,p->current_stance!=p->spawn_stance,&score);if(e)return e;
    e=ssx3_player_apply_score_gain(p,score,1);if(e)return e;
   }
  }
 }else if(trick&&r->phase==0)r->phase=3;
 *finished=0;return 0;
}

static float air_abs(float value)
{uint32_t bits;memcpy(&bits,&value,4);bits&=UINT32_C(0x7fffffff);memcpy(&value,&bits,4);return value;}
/* Rotation phase selection before 3E039. Each named F32 store corresponds to
 * the original owner cell or stack temporary; full solver follows this. */
static int air_rotation_state(struct ssx3_player *p,const struct ssx3_player_reset_services *s,struct air_axes *a,float seconds)
{
 struct ssx3_player_rotation_pose *r=&p->physics.rotation_pose;
 const struct ssx3_player_process *t=&s->module->process->player;
 int zero=ssx3_native_float_equal(a->first,0.0f)&&ssx3_native_float_equal(a->second,0.0f);
 if(r->state==0){
  if(ssx3_native_float_equal(r->angle_goal[1],0.0f)&&ssx3_native_float_equal(r->angle_goal[0],0.0f)){
   a->first=a->second=0.0f;
   if(ssx3_native_float_equal(r->angle_history[1],0.0f)&&ssx3_native_float_equal(r->angle_history[0],0.0f))r->state=3;
  }else{
   float first=air_abs(ssx3_native_original_sub_f32(r->angle_history[1],r->angle_goal[1]));
   float second=air_abs(ssx3_native_original_sub_f32(r->angle_history[0],r->angle_goal[0]));
   double limit1=ssx3_native_pc24_sub_extended(0x1.921fb6p+1f,t->air_tuning_430);
   double limit2=ssx3_native_pc24_sub_extended(0x1.921fb6p+2f,t->air_tuning_430);
   if(ssx3_native_pc24_compare_registers(limit1,ssx3_native_pc24_load_extended(first))==SSX3_NUM_GREATER&&
      ssx3_native_pc24_compare_registers(limit2,ssx3_native_pc24_load_extended(second))==SSX3_NUM_GREATER)r->state=1;
   else if(zero)r->angle_goal[1]=r->angle_goal[0]=0.0f;
  }
 }else if(r->state==1){
  if(zero){
   float goal1=r->angle_goal[1],goal0=r->angle_goal[0];
   r->neutral_hold_time=ssx3_native_original_add_f32(r->neutral_hold_time,seconds);
   if(ssx3_native_original_compare_f32(air_abs(ssx3_native_original_sub_f32(goal1,r->angle_history[1])),0x1.921fb6p+1f)==SSX3_NUM_GREATER){
    float offset=ssx3_native_original_compare_f32(r->angle_goal[1],0.0f)==SSX3_NUM_LESS?0x1.921fb6p+1f:-0x1.921fb6p+1f;
    goal1=ssx3_native_original_add_f32(offset,goal1);
   }
   if(ssx3_native_original_compare_f32(air_abs(ssx3_native_original_sub_f32(goal0,r->angle_history[0])),0x1.921fb6p+2f)==SSX3_NUM_GREATER){
    float offset=ssx3_native_original_compare_f32(r->angle_goal[0],0.0f)==SSX3_NUM_LESS?0x1.921fb6p+2f:-0x1.921fb6p+2f;
    goal0=ssx3_native_original_add_f32(offset,goal0);
   }
   float threshold=0.0f;
   if(ssx3_native_original_compare_f32(r->neutral_hold_time,0.3f)==SSX3_NUM_GREATER){r->angle_goal[1]=goal1;r->angle_goal[0]=goal0;threshold=t->air_tuning_42c;}
   enum ssx3_numeric_order d1=ssx3_native_original_compare_f32(air_abs(ssx3_native_original_sub_f32(goal1,r->angle_history[1])),threshold);
   enum ssx3_numeric_order d0=ssx3_native_original_compare_f32(air_abs(ssx3_native_original_sub_f32(goal0,r->angle_history[0])),threshold);
   if((d1==SSX3_NUM_LESS||d1==SSX3_NUM_EQUAL)&&(d0==SSX3_NUM_LESS||d0==SSX3_NUM_EQUAL))r->state=2;
  }else{
   r->neutral_hold_time=0.0f;
   r->hold_time[0]=ssx3_native_float_equal(a->first,0.0f)?0.0f:ssx3_native_original_add_f32(r->hold_time[0],seconds);
   r->hold_time[1]=ssx3_native_float_equal(a->second,0.0f)?0.0f:ssx3_native_original_add_f32(r->hold_time[1],seconds);
   float d1=air_abs(ssx3_native_original_sub_f32(r->angle_history[1],r->angle_goal[1]));
   enum ssx3_numeric_order d1_order=ssx3_native_original_compare_f32(d1,t->air_tuning_42c);
   if(d1_order==SSX3_NUM_LESS||d1_order==SSX3_NUM_EQUAL){
    float delay=ssx3_native_float_equal(r->angle_goal[1],0.0f)?0.2f:0.0f;
    if(ssx3_native_original_compare_f32(delay,r->hold_time[0])==SSX3_NUM_LESS){
     if(ssx3_native_float_equal(r->angle_goal[1],0.0f)){
      r->flag=1;r->angle_goal[1]=ssx3_native_original_compare_f32(a->first,0.0f)==SSX3_NUM_LESS?-0x1.921fb6p+1f:0x1.921fb6p+1f;
     }else r->angle_goal[1]=ssx3_native_original_add_f32(
      ssx3_native_original_compare_f32(r->angle_goal[1],0.0f)==SSX3_NUM_LESS?-0x1.921fb6p+1f:0x1.921fb6p+1f,r->angle_goal[1]);
     if(ssx3_native_original_compare_f32(air_abs(r->angle_goal[1]),t->air_tuning_440)==SSX3_NUM_GREATER){
      float speed=ssx3_native_original_mul_f32(t->air_tuning_3f8,r->rate[0]);
      r->rate[0]=ssx3_native_original_compare_f32(speed,t->air_tuning_404)==SSX3_NUM_LESS?t->air_tuning_404:speed;
     }
    }
   }
   float d0=air_abs(ssx3_native_original_sub_f32(r->angle_history[0],r->angle_goal[0]));
   enum ssx3_numeric_order d0_order=ssx3_native_original_compare_f32(d0,t->air_tuning_42c);
   if(d0_order==SSX3_NUM_LESS||d0_order==SSX3_NUM_EQUAL){
    float delay=ssx3_native_float_equal(r->angle_goal[0],0.0f)?0.2f:0.0f;
    if(ssx3_native_original_compare_f32(delay,r->hold_time[1])==SSX3_NUM_LESS){
     if(ssx3_native_float_equal(r->angle_goal[0],0.0f)){
      r->flag=1;r->angle_goal[0]=ssx3_native_original_compare_f32(a->second,0.0f)==SSX3_NUM_LESS?-0x1.921fb6p+2f:0x1.921fb6p+2f;
     }else r->angle_goal[0]=ssx3_native_original_add_f32(
      ssx3_native_original_compare_f32(r->angle_goal[0],0.0f)==SSX3_NUM_LESS?-0x1.921fb6p+2f:0x1.921fb6p+2f,r->angle_goal[0]);
     if(ssx3_native_original_compare_f32(air_abs(r->angle_goal[0]),t->air_tuning_444)==SSX3_NUM_GREATER){
      float squared=ssx3_native_original_mul_f32(t->air_tuning_3f8,t->air_tuning_3f8);
      float speed=ssx3_native_original_mul_f32(squared,r->rate[1]);
      r->rate[1]=ssx3_native_original_compare_f32(speed,t->air_tuning_404)==SSX3_NUM_LESS?t->air_tuning_404:speed;
     }
    }
   }
   if(a->trick_active)r->flag=1;
  }
 }else if(r->state==2){
  r->phase=0;a->first=a->second=0.0f;
  if(ssx3_native_float_equal(r->angle_history[1],r->angle_goal[1])&&ssx3_native_float_equal(r->angle_history[0],r->angle_goal[0])){
   r->state=3;r->angle_history[1]=r->angle_goal[1]=r->angle_history[0]=r->angle_goal[0]=0.0f;r->flag=0;
  }else{
   struct ssx3_menu_animation_owner *owner=p->load_prefix.animation.animation;if(!owner)return ENODATA;
   if(!a->trick_active&&owner->current[2]!=0x120u){int taken=0;int e=rotation_reverse_stance(p,s,&taken);if(e)return e;}
   else if(!ssx3_native_float_equal(r->angle_goal[0],r->angle_history[0])&&
    ((ssx3_native_original_compare_f32(r->angle_history[0],0.0f)==SSX3_NUM_LESS&&ssx3_native_original_compare_f32(a->aux_first,0.0f)==SSX3_NUM_GREATER)||
     (ssx3_native_original_compare_f32(r->angle_history[0],0.0f)==SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(a->aux_first,0.0f)==SSX3_NUM_LESS)))
    a->aux_first=ssx3_native_original_negate_f32(a->aux_first);
  }
 }
 return 0;
}

/* 3E10D/3E2CC: both axes share the same source calculation; the two
 * distinct owner cells remain separate and are passed in original order. */
static float air_axis_speed(float input,float other,float goal,float history,float stored_rate,
 float slow_factor,float stat_factor,float stream,const struct ssx3_player_process *t)
{
 if(ssx3_native_float_equal(goal,history))return 0.0f;
 double sign=ssx3_native_pc24_mul_pair_extended(input,goal);
 if(ssx3_native_pc24_compare_registers(sign,ssx3_native_pc24_load_extended(0.0f))==SSX3_NUM_LESS){
  float candidate=ssx3_native_original_mul_f32(t->air_tuning_408,slow_factor);
  return ssx3_native_original_compare_f32(candidate,stored_rate)==SSX3_NUM_LESS?candidate:stored_rate;
 }
 float rate=stored_rate;
 if(ssx3_native_float_equal(input,0.0f)){
  float delta=air_abs(ssx3_native_original_sub_f32(history,goal));
  if(ssx3_native_float_equal(other,0.0f)){
   float fraction=ssx3_native_original_mul_f32(delta,0x1.45f306p-3f);
   double inverse=ssx3_native_pc24_sub_extended(1.0f,fraction);
   double low=ssx3_native_pc24_mul_extended(inverse,t->air_tuning_410);
   double high=ssx3_native_pc24_mul_pair_extended(t->air_tuning_40c,fraction);
   float blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(low,high));
   if(ssx3_native_original_compare_f32(stored_rate,blend)!=SSX3_NUM_GREATER)rate=blend;
  }
  double divided=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(delta),t->air_tuning_42c);
  float fraction=ssx3_native_pc24_compare_registers(divided,ssx3_native_pc24_load_extended(1.0f))==SSX3_NUM_GREATER?
   1.0f:ssx3_native_pc24_store_extended(divided);
  double value=ssx3_native_pc24_mul_pair_extended(fraction,0x1.99999ap-1f);
  value=ssx3_native_pc24_add_memory_extended(value,0x1.999998p-3f);
  rate=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(value,rate));
 }
 rate=ssx3_native_original_mul_f32(stat_factor,rate);
 if(ssx3_native_original_compare_f32(stream,0.0f)==SSX3_NUM_GREATER)
  rate=ssx3_native_original_mul_f32(t->air_tuning_3fc,rate);
 return rate;
}
static int air_rotation_rates(struct ssx3_player *p,const struct ssx3_player_reset_services *s,struct air_axes *a)
{
 struct ssx3_player_rotation_pose *r=&p->physics.rotation_pose;
 const struct ssx3_player_process *t=&s->module->process->player;
 int present=0,e=ssx3_player_service_kind_access(p,3,&present);if(e)return e;
 double ratio;e=ssx3_player_service_rotation(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
 double scaled=ssx3_native_pc24_sub_extended(t->air_tuning_428,1.0f);
 scaled=ssx3_native_pc24_mul_registers(scaled,ratio);scaled=ssx3_native_pc24_add_memory_extended(scaled,1.0f);
 float slow=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_reverse_memory(scaled,1.0f));
 e=ssx3_player_service_kind_access(p,3,&present);if(e)return e;
 e=ssx3_player_service_rotation(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
 scaled=ssx3_native_pc24_sub_extended(t->air_rotation_animation_multiplier,1.0f);
 scaled=ssx3_native_pc24_mul_registers(scaled,ratio);
 float stat=ssx3_native_pc24_add_store(scaled,1.0f);
 r->next_time=ssx3_native_float_equal(a->first,0.0f)&&ssx3_native_float_equal(a->second,0.0f)?1.0e30f:ssx3_action_atan2(a->second,a->first);
 p->rotation_348=air_axis_speed(a->first,a->second,r->angle_goal[1],r->angle_history[1],r->rate[0],slow,stat,p->air_stream_intensity,t);
 p->rotation_34c=air_axis_speed(a->second,a->first,r->angle_goal[0],r->angle_history[0],r->rate[1],slow,stat,p->air_stream_intensity,t);
 return 0;
}

static float air_clamp(float value,float low,float high)
{
 if(ssx3_native_original_compare_f32(value,low)==SSX3_NUM_LESS)return low;
 if(ssx3_native_original_compare_f32(value,high)==SSX3_NUM_GREATER)return high;
 return value;
}
/* 3E4CD..3E7E1: offset relaxation and the coupled history/goal update. */
static void air_offset_axis(float input,float bound,float denominator,float rate,float speed,
 const float *positive_limit,float *offset,float *history,float goal,float *current,float seconds)
{
 enum ssx3_numeric_order sign=ssx3_native_original_compare_f32(input,0.0f);
 float target=sign==SSX3_NUM_LESS?ssx3_native_original_negate_f32(bound):sign==SSX3_NUM_GREATER?bound:*offset;
 if(positive_limit&&ssx3_native_original_compare_f32(target,0.0f)==SSX3_NUM_GREATER&&
    ssx3_native_original_compare_f32(target,*positive_limit)!=SSX3_NUM_LESS)target=*positive_limit;
 float difference=air_abs(ssx3_native_original_sub_f32(target,*offset));
 double ratio=ssx3_native_pc24_mul_pair_extended(difference,10.0f);
 float scale=air_clamp(ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ratio,denominator)),0.1f,1.0f);
 double step=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(air_abs(input)),1.0f);
 step=ssx3_native_pc24_mul_extended(step,0.5f);step=ssx3_native_pc24_mul_extended(step,scale);
 step=ssx3_native_pc24_mul_extended(step,rate);step=ssx3_native_pc24_mul_extended(step,seconds);
 float previous_offset=*offset,new_offset=ssx3_player_channel_approach(previous_offset,target,ssx3_native_pc24_store_extended(step));
 *offset=new_offset;
 enum ssx3_numeric_order relation=ssx3_native_original_compare_f32(*history,goal);
 if(relation==SSX3_NUM_LESS||relation==SSX3_NUM_GREATER){
  double adjusted=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(new_offset),ssx3_native_pc24_load_extended(*history));
  float value=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(adjusted,previous_offset));
  enum ssx3_numeric_order compare=ssx3_native_original_compare_f32(value,goal);
  if(relation==SSX3_NUM_LESS)*history=compare==SSX3_NUM_LESS?value:goal;
  else *history=compare==SSX3_NUM_GREATER?value:goal;
 }
 float old_history=*history;
 float next=ssx3_player_channel_approach(old_history,goal,ssx3_native_original_mul_f32(speed,seconds));
 *history=next;
 *current=ssx3_native_pc24_add_store(ssx3_native_pc24_sub_extended(next,old_history),*current);
}
static int air_rotation_integrate(struct ssx3_player *p,const struct ssx3_player_reset_services *s,struct air_axes *a,float seconds)
{
 struct ssx3_player_rotation_pose *r=&p->physics.rotation_pose;
 const struct ssx3_player_process *t=&s->module->process->player;
 if(ssx3_native_original_compare_f32(air_abs(a->aux_second),0.2f)==SSX3_NUM_LESS)a->aux_second=0.0f;
 if(ssx3_native_original_compare_f32(air_abs(a->aux_first),0.2f)==SSX3_NUM_LESS)a->aux_first=0.0f;
 float old1=r->angle_history[1],old0=r->angle_history[0];
 air_offset_axis(a->aux_second,t->air_tuning_434,t->air_tuning_434,t->air_tuning_418,p->rotation_348,
  NULL,&r->angle_offset[0],&r->angle_history[1],r->angle_goal[1],&r->angle_current[0],seconds);
 air_offset_axis(a->aux_first,a->forced_step,t->air_tuning_438,t->air_tuning_41c,p->rotation_34c,
  &t->air_tuning_448,&r->angle_offset[1],&r->angle_history[0],r->angle_goal[0],&r->angle_current[1],seconds);
 r->phase_value[0]=ssx3_native_pc24_add_store(ssx3_native_pc24_sub_extended(r->angle_history[1],old1),r->phase_value[0]);
 r->phase_value[1]=ssx3_native_pc24_add_store(ssx3_native_pc24_sub_extended(r->angle_history[0],old0),r->phase_value[1]);
 if(!p->metrics)return ENODATA;
 float primary=p->spawn_stance?ssx3_native_original_negate_f32(r->phase_value[0]):r->phase_value[0];
 float contribution=ssx3_rider_metrics_set_rotation(p->metrics,primary);
 int e=ssx3_player_apply_score_gain(p,contribution,1);if(e)return e;
 contribution=ssx3_rider_metrics_set_secondary_rotation(p->metrics,r->phase_value[1]);
 e=ssx3_player_apply_score_gain(p,contribution,1);if(e)return e;
 struct ssx3_player_channel *first=&p->channels[SSX3_PLAYER_CHANNEL_14],*second=&p->channels[SSX3_PLAYER_CHANNEL_13];
 first->step=0x1.555556p-3f;
 double value=ssx3_native_pc24_divide_reverse_memory(ssx3_native_pc24_load_extended(t->air_tuning_434),1.0f);
 first->target=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(value,r->angle_offset[0]));
 second->step=0x1.555556p-3f;
 value=ssx3_native_pc24_divide_reverse_memory(ssx3_native_pc24_load_extended(t->air_tuning_438),1.0f);
 second->target=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(value,r->angle_offset[1]));
 return 0;
}

#include "physics/contacts/contact_physics.h"
/* The eight authored directions use the same boundaries for start, turn and
 * offset clips. Ordered comparisons are intentional: unordered falls through. */
static unsigned air_sector(float angle)
{
 if(ssx3_native_original_compare_f32(air_abs(angle),0x1.5fdbbep+1f)==SSX3_NUM_GREATER)return 0;
 if(ssx3_native_original_compare_f32(angle,0x1.f6a7a2p+0f)==SSX3_NUM_GREATER)return 1;
 if(ssx3_native_original_compare_f32(angle,0x1.2d97c8p+0f)==SSX3_NUM_GREATER)return 2;
 if(ssx3_native_original_compare_f32(angle,0x1.921fb6p-2f)==SSX3_NUM_GREATER)return 3;
 if(ssx3_native_original_compare_f32(angle,-0x1.f6a7a2p+0f)==SSX3_NUM_LESS)return 4;
 if(ssx3_native_original_compare_f32(angle,-0x1.2d97c8p+0f)==SSX3_NUM_LESS)return 5;
 if(ssx3_native_original_compare_f32(angle,-0x1.921fb6p-2f)==SSX3_NUM_LESS)return 6;
 return 7;
}
static uint32_t air_return_choice(uint32_t old)
{
 switch(old){
 case 0x10d:case 0x116:case 0x11b:case 0x121:return 0x132;
 case 0x10e:case 0x117:case 0x11c:case 0x122:return 0x133;
 case 0x10f:case 0x11d:case 0x123:return 0x134;
 case 0x110:case 0x118:case 0x119:case 0x11e:case 0x124:return 0x135;
 case 0x111:case 0x125:return 0x136;
 case 0x112:case 0x126:return 0x137;
 case 0x113:case 0x127:return 0x138;
 case 0x114:case 0x128:return 0x139;
 default:return 0x11f;
 }
}
static int air_duration(struct ssx3_player *p,const struct ssx3_player_reset_services *s,uint32_t selection,float *duration)
{
 return ssx3_player_initial_animation_duration(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,selection,duration);
}
static void air_owner_rate(struct ssx3_menu_animation_owner *owner,float value)
{
 memcpy(&owner->transform_parameter,&value,sizeof value);
}
/* The caller supplies the real source state captured before rotation start. */
static int air_animation_tail(struct ssx3_player *p,const struct ssx3_player_reset_services *s,const struct air_axes *a)
{
 static const uint16_t start[8]={0x10e,0x112,0x110,0x111,0x114,0x10f,0x113,0x10d};
 static const uint16_t turning[8]={0x126,0x126,0x125,0x125,0x128,0x128,0x127,0x127};
 static const uint16_t offset[8]={0x129,0x12a,0x12b,0x12c,0x130,0x12f,0x12e,0x12d};
 struct ssx3_player_rotation_pose *r=&p->physics.rotation_pose;
 struct ssx3_menu_animation_owner *owner=p->load_prefix.animation.animation;
 const struct ssx3_player_process *t=&s->module->process->player;
 if(!owner||!owner->lists)return ENODATA;
 uint32_t old=owner->current[2],choice=old,category;int e;
 if(a->trick_active||old==0x120u)return 0;
 if(!ssx3_native_float_equal(r->angle_offset[0],0.0f)||!ssx3_native_float_equal(r->angle_offset[1],0.0f)){
  e=air_category(p,s,&category);if(e||category==9u)return e;
  float x=p->channels[SSX3_PLAYER_CHANNEL_14].current;
  if(p->current_stance)x=ssx3_native_original_negate_f32(x);
  choice=offset[air_sector(ssx3_action_atan2(p->channels[SSX3_PLAYER_CHANNEL_13].current,x))];
 }else if(a->previous_state==3&&(r->state==0||r->state==1)){
  float x=p->current_stance?ssx3_native_original_negate_f32(a->first):a->first;
  choice=start[air_sector(ssx3_action_atan2(a->second,x))];
  int present=0;e=ssx3_player_service_kind_access(p,3,&present);if(e)return e;
  double ratio;e=ssx3_player_service_rotation(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
  double factor=ssx3_native_pc24_sub_extended(t->air_rotation_animation_multiplier,1.0f);
  factor=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_registers(factor,ratio),1.0f);
  float maximum=ssx3_native_original_compare_f32(p->rotation_348,p->rotation_34c)==SSX3_NUM_GREATER?p->rotation_348:p->rotation_34c;
  float product=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(factor,maximum));
  air_owner_rate(owner,ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(product),s->render_world->player_rotation_speed_scale)));
 }else if(r->state==0&&ssx3_native_float_equal(r->angle_goal[0],0.0f)&&ssx3_native_float_equal(r->angle_goal[1],0.0f))choice=0x11f;
 else if(r->state==1){
  if(!r->flag)return 0;
  e=air_category(p,s,&category);if(e||category!=2u)return e;
  if(ssx3_native_float_equal(r->angle_goal[0],r->angle_history[0])&&ssx3_native_float_equal(r->angle_goal[1],r->angle_history[1]))return 0;
  if(!owner->lists[2].head)return ENODATA;
  if(!owner->lists[2].head->events_wrapped&&old!=0x11fu)return 0;
  enum ssx3_numeric_order xorder=ssx3_native_original_compare_f32(r->angle_goal[0],r->angle_history[0]);
  enum ssx3_numeric_order yorder=ssx3_native_original_compare_f32(r->angle_goal[1],r->angle_history[1]);
  float x=xorder==SSX3_NUM_LESS?-1.0f:xorder==SSX3_NUM_GREATER?1.0f:0.0f;
  float y=yorder==SSX3_NUM_LESS?-1.0f:yorder==SSX3_NUM_GREATER?1.0f:0.0f;
  if(p->current_stance)y=ssx3_native_original_negate_f32(y);
  choice=turning[air_sector(ssx3_action_atan2(x,y))];
 }else if(a->previous_state!=2&&r->state==2){
  choice=air_return_choice(old);if(choice==old)return 0;
  float duration;e=air_duration(p,s,choice,&duration);if(e)return e;
  float times[2];
  for(unsigned i=0;i<2;i++){
   unsigned axis=1-i;
   float delta=air_abs(ssx3_native_original_sub_f32(r->angle_history[axis],r->angle_goal[axis]));
   float fraction=ssx3_native_original_mul_f32(delta,0x1.45f306p-3f);
   double lower=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,fraction),t->air_tuning_410);
   double upper=ssx3_native_pc24_mul_pair_extended(fraction,t->air_tuning_40c);
   float blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(lower,upper));
   if(ssx3_native_original_compare_f32(r->rate[i],blend)==SSX3_NUM_GREATER)blend=r->rate[i];
   times[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(delta),blend));
  }
  float remaining=ssx3_native_original_compare_f32(times[1],times[0])==SSX3_NUM_GREATER?times[1]:times[0];
  if(ssx3_native_original_compare_f32(p->air_stream_intensity,0.0f)==SSX3_NUM_GREATER){
   double factor=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),t->air_tuning_3fc);
   remaining=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(factor,remaining));
  }
  int present=0;e=ssx3_player_service_kind_access(p,3,&present);if(e)return e;
  double ratio;e=ssx3_player_service_rotation(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
  double factor=ssx3_native_pc24_sub_extended(t->air_rotation_animation_multiplier,1.0f);
  factor=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_registers(factor,ratio),1.0f);
  factor=ssx3_native_pc24_divide_reverse_memory(factor,1.0f);
  remaining=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(factor,remaining));
  float rate=2.0f;
  if(ssx3_native_original_compare_f32(remaining,0.001f)==SSX3_NUM_GREATER){
   float calculated=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(duration),remaining));
   if(ssx3_native_original_compare_f32(calculated,2.0f)==SSX3_NUM_LESS)rate=calculated;
  }
  air_owner_rate(owner,rate);
 }else{
  const struct ssx3_player_contact_physics *contact=p->contact_physics;
  if(!contact)return ENODATA;
  if(contact->state!=1&&contact->state!=3)return 0;
  float remaining=ssx3_native_original_sub_f32(contact->depth,contact->depth_reference),duration;
  e=air_duration(p,s,0x131u,&duration);if(e)return e;
  if(old==0x11fu){
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(remaining,duration);
   if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_EQUAL)return 0;
   float rate=1.0f;
   if(ssx3_native_original_compare_f32(remaining,0.001f)==SSX3_NUM_GREATER){
    rate=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(duration),remaining));
    if(ssx3_native_original_compare_f32(rate,2.0f)!=SSX3_NUM_LESS)rate=2.0f;
   }
   air_owner_rate(owner,rate);choice=0x131u;
  }else if(old==0x131u&&ssx3_native_original_compare_f32(remaining,duration)==SSX3_NUM_GREATER)choice=0x11fu;
  else return 0;
 }
 if(choice==old)return 0;
 e=air_select(p,s,choice,0);if(e)return e;
 owner->transform_parameter=0x3f800000u;
 return 0;
}

/* 3D650 on an already admitted packet. The outer Replay/frame guard remains
 * in place until every reachable Player operation has its complete backing. */
int ssx3_player_rotation_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet||!s->module||!s->module->process||!s->render_world)return EINVAL;
 if(!p->physics.constructed||p->load_state!=7||p->physics.submode!=5)return EBUSY;
 if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_read(s,&time);if(e)return e;
 struct air_axes axes={0};int finished=0;
 e=air_input_prefix(p,s,packet,&axes,&finished);if(e||finished)goto done;
 e=air_rotation_state(p,s,&axes,time.seconds);if(e)goto done;
 e=air_rotation_rates(p,s,&axes);if(e)goto done;
 e=air_rotation_integrate(p,s,&axes,time.seconds);if(e)goto done;
 e=air_animation_tail(p,s,&axes);
done:
 if(e)p->physics.input_failure=e;return e;
}
