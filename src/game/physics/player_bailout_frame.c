#include "physics/player_ground_frame.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "player/player_step_time.h"
#include "player/player_process.h"
#include "physics/player_control.h"
#include "physics/player_recovery.h"
#include "player/player_transition.h"
#include "player/player_lifecycle.h"
#include "player/player_initial_animation.h"
#include "player/player_animation_ops.h"
#include "physics/player_bailout.h"
#include "player/player_animation_sound.h"
#include "gameplay/rider_metrics_hud_number.h"
#include "frontend/menu_animation_owner.h"
#include "frontend/menu_mesh_scene.h"
#include "player/animation_process.h"
#include "player/animation_pose_math.h"
#include <string.h>
#include "physics/sound_player_jump.h"
#include "audio/sound_player_special.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/game_view.h"
#include "gameplay/game_view_layout.h"
#include "services/game_process_context.h"
#include "rendering/renderer_owner.h"
#include "services/renderer_numeric.h"
#include "replay/replay_input_history.h"
#include <errno.h>
#include <xmmintrin.h>

/* 20E1A0: head channel's current time divided by its actual end time. */
static int progress(struct ssx3_menu_animation_owner *a,double *out)
{
 if(!a||!a->lists||!a->lists[2].head||!out)return ENODATA;
 const struct ssx3_menu_animation_node *node=a->lists[2].head;
 *out=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(node->channel[0].time),node->channel[0].end_time);
 return 0;
}
static int select_animation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,uint32_t choice)
{
 return ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,choice,s->render_world->identity_transform);
}
static int bailout_animation_rate(struct ssx3_player *,const struct ssx3_player_reset_services *,float *);
static int bailout_change_animation(struct ssx3_player *,const struct ssx3_player_reset_services *,int);
static int bailout_ground_phase(struct ssx3_player *,const struct ssx3_player_reset_services *);
static int bailout_initial_phase(struct ssx3_player *,const struct ssx3_player_reset_services *);
static int bailout_air_phase(struct ssx3_player *,const struct ssx3_player_reset_services *);
static int bailout_rebase_getup(struct ssx3_player *,const struct ssx3_player_reset_services *);
static int bailout_loop_selection(struct ssx3_player *,const struct ssx3_player_reset_services *);
/* 2F900: 33E10 publishes the real HUD only for a successful bailout. */
static int bailout_award(struct ssx3_player *p,int success)
{
 float amount=0.0f;
 if(success){int32_t slot;int e=ssx3_rider_metrics_hud_number(p->metrics,0x21,0,1.5f,0,&slot);if(e)return e;amount=0.1f;}
 return ssx3_player_apply_score_gain(p,amount,1);
}
/* 3FEE0: actual Rider completion leads through scoring and mode transitions. */
static int recovery_phase(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(p->physics.bailout.flag_54){
  p->physics.bailout.flag_54=0;
  __m128 v=_mm_loadu_ps(p->physics.bailout.impact_velocity_60),square=_mm_mul_ps(v,v);
  square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
  float speed=_mm_cvtss_f32(_mm_sqrt_ps(square));
  if(!p->player_class||!p->player_class->observe_maximum)return ENODATA;
  p->player_class->observe_maximum(p,speed);
  struct ssx3_native_sound_context *sound;int e=ssx3_player_sound_binding(p,&sound);if(e)return e;
  e=ssx3_sound_player_land(sound,p,s,0.0f);if(e)return e;
 }
 if(!a||!a->lists||!a->lists[2].head)return ENODATA;
 if(!p->physics.board.state){
  double time;int e=progress(a,&time);if(e)return e;
  double remaining=ssx3_native_pc24_subtract_reverse_memory(time,1.0f);
  float value=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(remaining,remaining));
  if(!p->player_class||!p->player_class->set_measurement)return ENODATA;
  p->player_class->set_measurement(p,value);
 }
 if(!a->lists[2].head->events_wrapped)return 0;
 int e;
 if(!p->physics.board.state){
  e=select_animation(p,s,5);if(!e)e=ssx3_player_physics_change_submode(p,s,0);
  if(!e)e=ssx3_player_physics_change_mode(p,s,0);return e;
 }
 float ignored;e=ssx3_player_finish_jump_score(p,p->current_stance!=p->spawn_stance,0,&ignored);if(e)return e;
 e=select_animation(p,s,0x11fu);if(!e)e=ssx3_player_physics_change_submode(p,s,5);
 if(!e)e=ssx3_player_physics_change_mode(p,s,1);return e;
}
/* 400B0 -> 2F900 -> 33E10 -> 32E10/2F040. */
static int give_up_phase(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 enum ssx3_numeric_order rate=ssx3_native_original_compare_f32(p->physics.bailout.value_70,1.0f);
 enum ssx3_numeric_order elapsed=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 int success=(rate==SSX3_NUM_EQUAL||rate==SSX3_NUM_GREATER||elapsed==SSX3_NUM_EQUAL||elapsed==SSX3_NUM_GREATER);
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!a->lists[2].head)return ENODATA;
 if(!a->lists[2].head->events_wrapped&&!success)return 0;
 int e=bailout_award(p,success);if(e)return e;
 int taken;return ssx3_player_recovery_handoff(p,s,0,2,&taken);
}
/* 412C0 consumes an already admitted packet. The caller's pre-Replay guard
 * remains closed while phases 0..2 and their Physics owners are incomplete. */
int ssx3_player_bailout_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet||!s->module||!s->module->process||!s->render_world)return EINVAL;
 if(!p->physics.constructed||p->load_state!=7||p->physics.submode!=8)return EBUSY;
 if(p->physics.input_failure)return p->physics.input_failure;
 const struct ssx3_player_process *t=&s->module->process->player;
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_read(s,&time);if(e)return e;
 e=ssx3_player_control_boost_step(p,t,0,0,s);if(e)goto done;
 int taken;e=ssx3_player_recovery_handoff(p,s,(uint8_t)((packet->first>>12)&1u),0,&taken);if(e||taken)goto done;
 if(p->physics.bailout.phase!=3){
  float step=ssx3_native_original_mul_f32(t->bailout_rate_decay,time.seconds);
  p->physics.bailout.value_70=ssx3_player_channel_approach(p->physics.bailout.value_70,0.0f,step);
  if(packet->first&0x2000u){
   int32_t state=p->effect_value_ac8;unsigned row=state==0?0u:state==2?2u:1u;
   double next=ssx3_native_pc24_mul_pair_extended(t->bailout_rate_boost[row],time.seconds);
   p->physics.bailout.value_70=ssx3_native_pc24_add_store(next,p->physics.bailout.value_70);
   struct ssx3_native_sound_context *sound;e=ssx3_player_sound_binding(p,&sound);if(e)goto done;
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->physics.bailout.value_70,1.0f);
   if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)
    e=ssx3_sound_player_bailout_rate(sound,p,p->physics.bailout.value_70);
   else e=ssx3_sound_player_bailout_rate_full(sound,p);
   if(e)goto done;
  }
 }
 switch(p->physics.bailout.phase){
 case 0:e=bailout_initial_phase(p,s);break;
 case 2:e=bailout_air_phase(p,s);break;
 case 1:e=bailout_ground_phase(p,s);break;
 case 3:e=recovery_phase(p,s);break;
 case 4:e=give_up_phase(p,s);break;
 default:break;
 }
 done:if(e)p->physics.input_failure=e;return e;
}

/* 40300: derive playback from the actual Board +30 release rotation and
 * the selected node's clip duration; node +90 is the shared raw rate. */
static int bailout_animation_rate(struct ssx3_player *p,const struct ssx3_player_reset_services *s,float *result)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!a->lists[2].head||!s->animations||!result)return ENODATA;
 struct ssx3_menu_animation_node *node=a->lists[2].head;
 __m128 v=_mm_loadu_ps(p->physics.board.release_angular_velocity),squared=_mm_mul_ps(v,v);
 squared=_mm_add_ps(squared,_mm_shuffle_ps(squared,squared,0xb1));
 squared=_mm_add_ps(squared,_mm_shuffle_ps(squared,squared,0x4e));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(squared));
 double product=ssx3_native_pc24_mul_pair_extended(speed,node->channel[0].end_time);
 float raw=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(product,0x1.921fb6p+2f));
 enum ssx3_numeric_order low=ssx3_native_original_compare_f32(raw,0.5f);
 enum ssx3_numeric_order high=ssx3_native_original_compare_f32(raw,2.0f);
 float rate=low==SSX3_NUM_LESS?0.5f:high==SSX3_NUM_GREATER?2.0f:raw;
 float base_rate=rate;
 uint32_t category;if(!ssx3_animation_process_category(s->animations,a,2,&category))return ENODATA;
 if(category==0x1du||category==0x19u)rate=1.0f;
 else {
  enum ssx3_numeric_order charge=ssx3_native_original_compare_f32(p->physics.bailout.value_70,1.0f);
  enum ssx3_numeric_order elapsed=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
  if(!((charge==SSX3_NUM_LESS||charge==SSX3_NUM_UNORDERED)&&
       (elapsed==SSX3_NUM_LESS||elapsed==SSX3_NUM_UNORDERED))&&
     ssx3_native_original_compare_f32(rate,2.0f)==SSX3_NUM_LESS)rate=2.0f;
 }
 memcpy(&node->transform_parameter,&rate,sizeof rate);*result=base_rate;return 0;
}
/* 40640/40740: switch authored air/ground bailout clips, then update the
 * selected node's rate from the same real Board owner. */
static int bailout_change_animation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int ground)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a)return ENODATA;
 uint32_t old=a->current[2],choice=old;
 if(p->pose_override)choice=ground?0x17fu:0x174u;
 else if(ground){
  if(old>=0x16au&&old<=0x173u)choice=old+0xbu;
  else if(old>=0x180u&&old<=0x183u)choice=old-5u;
 }else{
  if(old>=0x175u&&old<=0x17eu)choice=old-0xbu;
  else if(old>=0x180u&&old<=0x183u)choice=old-0x10u;
 }
 if(choice==old)return 0;
 int e=select_animation(p,s,choice);if(e)return e;
 float ignored;return bailout_animation_rate(p,s,&ignored);
}

/* 40F60, flag-clear branch: actual node completion/category gates the
 * grounded recovery or return to airborne animation, including the actual
 * Board impact and authored get-up transition. */
static int bailout_ground_phase(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 float ignored;int e=bailout_animation_rate(p,s,&ignored);if(e)return e;
 if(p->physics.bailout.flag_54){
  if(!p->physics.board.state){
   __m128 impact=_mm_loadu_ps(p->physics.bailout.impact_velocity_60),normal=_mm_loadu_ps(p->surface_normal);
   __m128 squared=_mm_mul_ps(impact,impact);squared=_mm_add_ps(squared,_mm_shuffle_ps(squared,squared,0xb1));
   squared=_mm_add_ps(squared,_mm_shuffle_ps(squared,squared,0x4e));float magnitude=_mm_cvtss_f32(_mm_sqrt_ps(squared));
   __m128 dot=_mm_mul_ps(impact,normal);dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0xb1));dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0x4e));
   double boundary=ssx3_native_pc24_mul_pair_extended(magnitude,-0x1.ccccccp-1f);
   int getup=ssx3_native_original_compare_f32(p->surface_normal[2],0x1.ccccccp-1f)==SSX3_NUM_GREATER&&
    ssx3_native_pc24_compare_registers(boundary,ssx3_native_pc24_load_extended(_mm_cvtss_f32(dot)))==SSX3_NUM_GREATER;
   if(getup){
    e=bailout_rebase_getup(p,s);if(e)return e;
    normal=_mm_loadu_ps(p->surface_normal);dot=_mm_mul_ps(normal,_mm_loadu_ps(p->velocity));
    dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0xb1));dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0x4e));
    _mm_storeu_ps(p->velocity,_mm_mul_ps(normal,_mm_set1_ps(_mm_cvtss_f32(dot))));
    p->physics.bailout.phase=4;
   }else{
    struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;uint32_t category;
    if(!ssx3_animation_process_category(s->animations,a,2,&category))return ENODATA;
    struct ssx3_native_sound_context *sound;
    if(category==0x1du||category==0x19u){
     uint32_t old=a->current[2],choice=old;
     if(old>=0x17bu&&old<=0x17fu)choice=old+5u;
     if(choice!=old){e=select_animation(p,s,choice);if(e)return e;}
     e=ssx3_player_sound_binding(p,&sound);if(e)return e;e=ssx3_sound_player_loop_begin(sound,p,s,0);if(e)return e;
    }else{
     double value;e=progress(a,&value);if(e)return e;float old_progress=ssx3_native_pc24_store_extended(value);
     e=bailout_change_animation(p,s,0);if(e)return e;
     if(!a->lists[2].head)return ENODATA;
     float time=ssx3_native_original_mul_f32(old_progress,a->lists[2].head->channel[0].end_time);
     e=ssx3_player_script_animation_time(a->lists[2].head,0,time);if(e)return e;
     e=ssx3_player_sound_binding(p,&sound);if(e)return e;e=ssx3_sound_player_loop_begin(sound,p,s,1);if(e)return e;
    }
    p->physics.bailout.phase=2;
   }
   struct ssx3_native_sound_context *sound;e=ssx3_player_sound_binding(p,&sound);if(e)return e;
   e=ssx3_sound_player_crash(sound,p,s);if(e)return e;
  }
  p->physics.bailout.flag_54=0;
  __m128 v=_mm_loadu_ps(p->physics.bailout.impact_velocity_60),d=_mm_mul_ps(v,v);
  d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0xb1));d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0x4e));
  if(!p->player_class||!p->player_class->observe_maximum)return ENODATA;
  p->player_class->observe_maximum(p,_mm_cvtss_f32(_mm_sqrt_ps(d)));return 0;
 }
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 uint32_t category;if(!ssx3_animation_process_category(s->animations,a,2,&category))return ENODATA;
 if(!a->lists[2].head->events_wrapped&&category!=0x1du&&category!=0x19u)return 0;
 enum ssx3_numeric_order charge=ssx3_native_original_compare_f32(p->physics.bailout.value_70,1.0f);
 enum ssx3_numeric_order elapsed=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if((charge==SSX3_NUM_LESS||charge==SSX3_NUM_UNORDERED)&&
    (elapsed==SSX3_NUM_LESS||elapsed==SSX3_NUM_UNORDERED)){
  if(!p->physics.board.state){e=bailout_change_animation(p,s,0);if(!e)p->physics.bailout.phase=2;return e;}
  return a->lists[2].head->events_wrapped?bailout_change_animation(p,s,1):0;
 }
 if(!p->pose_override){
  e=bailout_award(p,1);if(e)return e;
  uint32_t old=a->current[2];
  if(old>=0x175u&&old<=0x17eu){e=select_animation(p,s,old+0x1au);if(e)return e;}
  p->physics.bailout.phase=3;return 0;
 }
 int taken;e=ssx3_player_recovery_handoff(p,s,0,3,&taken);if(e)return e;
 return bailout_award(p,1);
}

/* 40150: sample the correct authored get-up clip through the existing
 * Rider/scene owner, rebase the live Player and install that same clip. */
static int bailout_rebase_getup(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 uint32_t selection=p->pose_override?0x199u:0x19au;
 return ssx3_player_bailout_rebase_animation(p,s,selection,s->module->process->player.bailout_recovery_selector);
}

/* 404A0 maps the completed authored wipeout to the corresponding real
 * ground or air loop. 40300 then updates that installed node's raw rate. */
static int bailout_loop_selection(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;if(!a)return ENODATA;
 uint32_t old=a->current[2],base;
 switch(old){
 case 0x148:case 0x152:case 0x165:base=0x16a;break;
 case 0x149:case 0x153:case 0x164:base=0x16b;break;
 case 0x14a:case 0x154:case 0x15e:base=0x16c;break;
 case 0x14b:case 0x155:case 0x15c:case 0x161:case 0x162:case 0x166:base=0x170;break;
 case 0x14c:case 0x156:case 0x15f:base=0x16e;break;
 case 0x14d:case 0x15a:base=0x16f;break;
 case 0x14e:case 0x15b:case 0x163:case 0x167:base=0x172;break;
 case 0x14f:case 0x157:case 0x160:base=0x173;break;
 case 0x150:case 0x159:base=0x16d;break;
 case 0x151:case 0x158:case 0x15d:base=0x171;break;
 case 0x168:case 0x169:base=0x174;break;
 default:return 0;
 }
 uint32_t choice=base+(p->physics.bailout.phase==1?0xbu:0u);if(choice==old)return 0;
 int e=select_animation(p,s,choice);if(e)return e;
 float ignored;return bailout_animation_rate(p,s,&ignored);
}

/* 40830 retains the last actual pose before 95% until the real Rider wraps.
 * On wrapping, it releases the actual Board and installs the corresponding
 * authored loop before starting the genuine Player sound. */
static int bailout_initial_phase(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_menu_mesh_scene *scene=a?a->scene:NULL;
 if(!scene||!scene->ready||!scene->bone_transforms)return ENODATA;
 int32_t hips=p->load_prefix.binding.hips,board=p->load_prefix.binding.board_child;
 if(hips<0||board<0||(size_t)hips>=scene->pose_count||(size_t)board>=scene->pose_count)return ENODATA;
 double extended;int e=progress(a,&extended);if(e)return e;
 float time=ssx3_native_pc24_store_extended(extended);
 if(a->lists[2].head->events_wrapped){
  struct ssx3_menu_animation_node *node=a->lists[2].head;
  float node_rate,owner_rate;memcpy(&node_rate,&node->transform_parameter,4);memcpy(&owner_rate,&a->transform_parameter,4);
  float delta=ssx3_native_original_sub_f32(time,p->physics.bailout.snapshot_progress_50);
  double denominator=ssx3_native_pc24_mul_pair_extended(node->channel[0].end_time,delta);
  float factor=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_reverse_memory(denominator,node_rate));
  float doubled=ssx3_native_original_add_f32(factor,factor);
  const float *current=scene->bone_transforms[hips],*saved=p->physics.bailout.hips;
  float difference[4],conjugate[4],rotation[4],angular[4];
  _mm_storeu_ps(difference,_mm_sub_ps(_mm_loadu_ps(current+4),_mm_loadu_ps(saved+4)));
  for(unsigned i=0;i<3;i++)conjugate[i]=ssx3_native_original_negate_f32(current[4+i]);conjugate[3]=current[7];
  ssx3_animation_quaternion_product(rotation,difference,conjugate);rotation[3]=0.0f;
  _mm_storeu_ps(angular,_mm_mul_ps(_mm_loadu_ps(rotation),_mm_set1_ps(doubled)));
  int e=ssx3_player_board_release(p,s,p->velocity,angular);if(e)return e;
  uint32_t category;if(!ssx3_animation_process_category(s->animations,a,2,&category))return ENODATA;
  if(category==0x17u){
   const float *current_board=scene->bone_transforms[board],*saved_board=p->physics.bailout.board;
   float impulse[4];__m128 v=_mm_sub_ps(_mm_loadu_ps(current_board),_mm_loadu_ps(saved_board));
   v=_mm_mul_ps(v,_mm_set1_ps(owner_rate));v=_mm_mul_ps(v,_mm_set1_ps(factor));_mm_storeu_ps(impulse,v);
   _mm_storeu_ps(difference,_mm_sub_ps(_mm_loadu_ps(current_board+4),_mm_loadu_ps(saved_board+4)));
   for(unsigned i=0;i<3;i++)conjugate[i]=ssx3_native_original_negate_f32(current_board[4+i]);conjugate[3]=current_board[7];
   ssx3_animation_quaternion_product(rotation,difference,conjugate);rotation[3]=0.0f;
   _mm_storeu_ps(angular,_mm_mul_ps(_mm_loadu_ps(rotation),_mm_set1_ps(doubled)));
   ssx3_player_board_override(p,impulse,angular,current_board);
  }
  p->physics.bailout.phase=p->physics.board.state==1?1:2;
  e=bailout_loop_selection(p,s);if(e||p->physics.bailout.phase==1)return e;
  if(!ssx3_animation_process_category(s->animations,a,2,&category))return ENODATA;
  struct ssx3_native_sound_context *sound;e=ssx3_player_sound_binding(p,&sound);if(e)return e;
  return ssx3_sound_player_loop_begin(sound,p,s,(category==0x1du||category==0x19u)?0u:1u);
 }
 if(ssx3_native_original_compare_f32(time,0x1.e66666p-1f)==SSX3_NUM_LESS){
  p->physics.bailout.snapshot_progress_50=time;
  memcpy(p->physics.bailout.hips,scene->bone_transforms[hips],8*sizeof(float));
  memcpy(p->physics.bailout.board,scene->bone_transforms[board],8*sizeof(float));
 }
 return 0;
}

/* 40BC0: real airborne loop, camera shake, bailout score and transition.
 * Its node completion comes from the installed Rider list, never a fixture. */
static int bailout_air_phase(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 __m128 velocity=_mm_loadu_ps(p->velocity),square=_mm_mul_ps(velocity,velocity);
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(square));int e;
 /* Source Player+840, distinct from selection_index at +83C. */
 if(p->local_human_index>=0&&p->animation_events_enabled){
  struct ssx3_native_game_view_layout *views=s->module->views;
  if(!views||(uint32_t)p->local_human_index>=views->camera_count||p->local_human_index>=2||!views->owned_views[p->local_human_index])return ENODATA;
  float scaled=ssx3_native_original_mul_f32(speed,0x1.26e978p-5f),fraction;
  enum ssx3_numeric_order low=ssx3_native_original_compare_f32(scaled,0.0f),high=ssx3_native_original_compare_f32(scaled,100.0f);
  if(low==SSX3_NUM_LESS)fraction=0.0f;else if(high==SSX3_NUM_GREATER)fraction=1.0f;
  else fraction=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(
   ssx3_native_pc24_sub_extended(scaled,0.0f),ssx3_native_pc24_sub_extended(100.0f,0.0f)));
  e=ssx3_game_view_request_shake(views->owned_views[p->local_human_index],4,fraction,0.0f);if(e)return e;
 }
 float rate;e=bailout_animation_rate(p,s,&rate);if(e)return e;
 if(!p->player_class||!p->player_class->set_measurement)return ENODATA;
 p->player_class->set_measurement(p,ssx3_native_original_mul_f32(rate,0.5f));
 if(p->physics.bailout.flag_54){
  p->physics.bailout.flag_54=0;
  __m128 v=_mm_loadu_ps(p->physics.bailout.impact_velocity_60),d=_mm_mul_ps(v,v);
  d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0xb1));d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0x4e));
  if(!p->player_class->observe_maximum)return ENODATA;
  p->player_class->observe_maximum(p,_mm_cvtss_f32(_mm_sqrt_ps(d)));return 0;
 }
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_native_sound_context *sound;
 if(p->pose_override&&ssx3_native_original_compare_f32(speed,0x1.bc71c8p+4f)==SSX3_NUM_LESS){
  e=bailout_rebase_getup(p,s);if(e)return e;p->physics.bailout.phase=4;goto stop_loops;
 }
 uint32_t category;if(!ssx3_animation_process_category(s->animations,a,2,&category))return ENODATA;
 if(!a->lists[2].head->events_wrapped&&category!=0x1du&&category!=0x19u)return 0;
 float threshold=category==0x1cu?0x1.a0aaacp+10f:0x1.5b38e4p+9f;
 enum ssx3_numeric_order charge=ssx3_native_original_compare_f32(p->physics.bailout.value_70,1.0f);
 enum ssx3_numeric_order elapsed=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 int success=(charge==SSX3_NUM_EQUAL||charge==SSX3_NUM_GREATER||elapsed==SSX3_NUM_EQUAL||elapsed==SSX3_NUM_GREATER);
 if((!p->pose_override&&ssx3_native_original_compare_f32(speed,threshold)==SSX3_NUM_LESS)||success){
  if(p->surface_material_index==0x12||p->pose_override){
   if(success){int taken;e=ssx3_player_recovery_handoff(p,s,0,3,&taken);if(e)return e;e=bailout_award(p,1);if(e)return e;}
   else if(ssx3_native_original_compare_f32(speed,0x1.15c71cp+8f)==SSX3_NUM_LESS){
    e=bailout_rebase_getup(p,s);if(e)return e;p->physics.bailout.phase=4;
   }
  }else{
   e=bailout_award(p,success);if(e)return e;
   if(!ssx3_animation_process_category(s->animations,a,2,&category))return ENODATA;
   if(category==0x1cu){e=ssx3_player_sound_binding(p,&sound);if(e)return e;e=ssx3_sound_player_wipeout_speech(sound,p,s,1,0);if(e)return e;}
   uint32_t old=a->current[2],choice=old;
   if(old>=0x16au&&old<=0x173u)choice=old+0x1bu;
   else if(old>=0x180u&&old<=0x183u)choice=old+0xbu;
   if(choice!=old){e=select_animation(p,s,choice);if(e)return e;}
   p->physics.bailout.phase=3;
  }
 }else if(p->physics.board.state!=1){
  return a->lists[2].head->events_wrapped?bailout_change_animation(p,s,0):0;
 }else {e=bailout_change_animation(p,s,1);if(e)return e;p->physics.bailout.phase=1;}
 stop_loops:
 e=ssx3_player_sound_binding(p,&sound);if(e)return e;
 e=ssx3_sound_player_loop_end(sound,p,s,0);if(e)return e;
 return ssx3_sound_player_loop_end(sound,p,s,1);
}
