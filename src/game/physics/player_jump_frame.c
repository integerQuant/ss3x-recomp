#include "physics/player_jump_frame.h"
#include "player/player_owner.h"
#include "player/player_transition.h"
#include "physics/player_ground_reaction.h"
#include "physics/player_recovery.h"
#include "physics/player_control.h"
#include "physics/player_input.h"
#include "player/player_lifecycle.h"
#include "player/player_animation_ops.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include "physics/sound_player_jump.h"
#include "player/animation_process.h"
#include "frontend/menu_animation_owner.h"
#include "rendering/renderer_owner.h"
#include "services/renderer_numeric.h"
#include "scripts/action_math.h"
#include <errno.h>
#include <string.h>
static float absolute(float x)
{uint32_t b;memcpy(&b,&x,4);b&=0x7fffffffu;memcpy(&x,&b,4);return x;}
static int less(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static int greater(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
static int less_equal(float a,float b)
{enum ssx3_numeric_order o=ssx3_native_original_compare_f32(a,b);return o==SSX3_NUM_LESS||o==SSX3_NUM_EQUAL;}
static float clamp(float x,float low,float high)
{return less(x,low)?low:greater(x,high)?high:x;}
int ssx3_player_jump_quantize_axes(float *first,float *second,float step,float dead)
{
 if(!first||!second)return EINVAL;
 if(less_equal(absolute(*second),dead))*second=0.0f;
 if(less_equal(absolute(*first),dead))*first=0.0f;
 double sum=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(*first,*first),
  ssx3_native_pc24_mul_pair_extended(*second,*second));
 float squared=ssx3_native_pc24_store_extended(sum);
 float magnitude=ssx3_native_pc24_store_extended(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(squared)));
 if(ssx3_native_float_equal(magnitude,0.0f))return 0;
 float angle=ssx3_action_atan2(*first,*second);
 double quotient=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(angle),step);
 float rounded=ssx3_native_pc24_add_store(quotient,less(angle,0.0f)?-0.5f:0.5f);
 uint32_t word=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(rounded));int32_t count;memcpy(&count,&word,4);
 float discrete=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(count),step),cosine,sine;
 if(!ssx3_native_original_sincos_f32(discrete,&cosine,&sine))return EDOM;
 *second=clamp(ssx3_native_original_mul_f32(cosine,magnitude),-1.0f,1.0f);
 *first=clamp(ssx3_native_original_mul_f32(sine,magnitude),-1.0f,1.0f);
 if(less_equal(absolute(*second),0x1.0624dep-10f))*second=0.0f;
 if(less_equal(absolute(*first),0x1.0624dep-10f))*first=0.0f;
 return 0;
}
static float direction(float input)
{return less(input,-0.2f)?-1.0f:greater(input,0.2f)?1.0f:0.0f;}
static void orientation_rate(struct ssx3_player_channel *a,float target,float rate)
{
 a->target=target;
 double product=ssx3_native_pc24_mul_pair_extended(absolute(ssx3_native_original_sub_f32(target,a->current)),rate);
 a->step=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(product,0x1.111112p-6f));
}
int ssx3_player_jump_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s,const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet||!s->module||!s->module->process||!s->render_world||p->load_state!=7||p->physics.submode!=2)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_player_process *t=&s->module->process->player;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!s->animations)return ENODATA;
 int taken=0,e=ssx3_player_contact_recovery(p,s,&taken);if(e||taken)goto done;
 e=ssx3_player_recovery_handoff(p,s,(uint8_t)(packet->first>>12)&1u,0,&taken);if(e||taken)goto done;
 e=ssx3_player_ground_reaction(p,s,t,&taken);if(e||taken)goto done;
 struct ssx3_player_channel *first=&p->channels[SSX3_PLAYER_ANIMATION_314],*second=&p->channels[SSX3_PLAYER_ANIMATION_320];
 if(!(packet->first&0x2000u)){
  e=ssx3_player_jump_quantize_axes(&second->current,&first->current,0x1.921fb6p-1f,0.2f);if(e)goto done;
  if(p->reset.value_390==3||p->reset.value_390==4){
   e=ssx3_player_animation_future_turn(a,0.0f,s->render_world->unit_axes[2],s->render_world->homogeneous_origin);if(e)goto done;
  }
  e=ssx3_player_select_orientation_animation(p,s,t->jump_release_animation);if(e)goto done;
  p->reset.value_390=0; /*2C5E0 is RET. */
  if(p->physics.mode!=1){
   e=ssx3_player_launch(p,p->channels[SSX3_PLAYER_CAMERA_290].current);if(e)goto done;
   e=ssx3_player_physics_change_mode(p,s,1);if(e)goto done;
   struct ssx3_native_sound_context *sound;e=ssx3_player_sound_binding(p,&sound);
   if(!e)e=ssx3_sound_player_jump(sound,p,s);if(e)goto done;
  }
  ssx3_player_control_steer_channel(p,t,0.0f);ssx3_player_control_pose_channels(p,t,0.0f,0.0f);
  e=ssx3_player_physics_change_submode(p,s,5);goto done;
 }
 e=ssx3_player_control_boost_step(p,t,(packet->first>>14)&1u,0,s);if(e)goto done;
 ssx3_player_control_pose_channels(p,t,1.0f,0.0f);
 float normal=clamp(ssx3_player_input_axis6(packet->second,0),-0.5f,0.5f);
 float reset=clamp(ssx3_player_input_axis6(packet->second,6),-0.5f,0.5f);
 uint32_t kind;if(!ssx3_animation_process_category(s->animations,a,2,&kind)){e=ENODATA;goto done;}
 float rate=t->jump_orientation_rate[0];
 if(kind==10||a->current[2]==0x15u){
  if(kind!=10)ssx3_player_control_steer_channel(p,t,0.0f);
  else if(!p->reset.value_390)ssx3_player_control_steer_channel(p,t,normal);
  else ssx3_player_control_channel_29c(p,t,reset);
  first->target=second->target=0.0f;
  first->step=second->step=ssx3_native_original_mul_f32(rate,0x1.111112p-6f);goto done;
 }
 if(!p->reset.value_390&&ssx3_native_float_equal(p->rotation_348,0.0f)){
  e=ssx3_player_reverse_stance(p,s->render_world,&taken);if(e)goto done;
  if(taken){e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
    p->load_prefix.character_mask,0x15u,s->render_world->identity_transform);goto done;}
 }
 if(p->reset.value_390)rate=t->jump_orientation_rate[1];
 orientation_rate(first,direction(ssx3_player_input_axis6(packet->first,15)),rate);
 orientation_rate(second,direction(ssx3_player_input_axis6(packet->first,21)),rate);
 if(!p->reset.value_390)ssx3_player_control_steer_channel(p,t,normal);
 else ssx3_player_control_channel_29c(p,t,reset);
 e=ssx3_player_select_orientation_animation(p,s,t->jump_animation);
done:if(e)p->physics.input_failure=e;return e;
}
