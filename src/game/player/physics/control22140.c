#include "player/physics/control22140.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "player/manager/manager.h"
#include "physics/control/control.h"
#include "player/state/channels.h"
#include "physics/contacts/contact_physics.h"
#include "physics/air/recovery.h"
#include "player/state/process.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "player/animation/process.h"
#include "services/numeric/renderer_numeric.h"
#include "player/physics/step_time.h"
#include <errno.h>
#include <xmmintrin.h>

/*22140,217D0,1F280 with Source PC24 operations and F32 publications. */
int ssx3_player_control22140(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->players||!p->physics.constructed)return EINVAL;
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_read(s,&time);if(e)return e;
 float vector_decay,first_decay,second_decay;
 e=ssx3_player_step_time_decay(&time,0x1.f5c29p-1f,&vector_decay);if(e)return e;
 e=ssx3_player_step_time_decay(&time,0x1.f4e81cp-1f,&first_decay);if(e)return e;
 e=ssx3_player_step_time_decay(&time,0x1.e978d4p-1f,&second_decay);if(e)return e;
 __m128 v=_mm_loadu_ps(p->reset.vector_440);
 _mm_storeu_ps(p->reset.vector_440,_mm_mul_ps(v,_mm_set1_ps(vector_decay)));
 p->reset.value_450=ssx3_native_original_mul_f32(p->reset.value_450,first_decay);
 p->reset.value_454=ssx3_native_original_mul_f32(p->reset.value_454,second_decay);
 int recover=ssx3_native_original_compare_f32(p->reset.value_450,4.5f)==SSX3_NUM_GREATER;
 if(!recover&&(p->physics.mode==1||(p->physics.mode==2&&p->physics.board.state==1))){
  const struct ssx3_player_contact_physics *c=p->contact_physics;if(!c)return ENODATA;
  if(c->state==1||c->state==3){
   double depth=ssx3_native_pc24_sub_registers(ssx3_native_pc24_load_extended(c->depth),ssx3_native_pc24_load_extended(c->depth_reference));
   recover=ssx3_native_pc24_compare_registers(depth,ssx3_native_pc24_load_extended(45.0f))==SSX3_NUM_GREATER;
  }
  if(!recover)recover=ssx3_native_original_compare_f32(p->reset.value_454,5.0f)==SSX3_NUM_GREATER;
 }
 if(recover){int taken=0,e=ssx3_player_recovery_handoff(p,s,0,2,&taken);if(e)return e;}
 float step=ssx3_native_original_mul_f32(p->reset.value_36c,time.seconds);
 p->effect_intensity_354=ssx3_player_channel_approach(p->effect_intensity_354,0.0f,step);
 if(ssx3_native_original_compare_f32(p->air_stream_intensity,0x1.111112p-6f)==SSX3_NUM_GREATER||p->physics.mode!=1)
  p->air_stream_intensity=ssx3_player_channel_approach(p->air_stream_intensity,0.0f,step);
 if(!p->player_class||!p->player_class->track_class)return ENODATA;
 (void)p->player_class->track_class(p); /* 2183E: Human virtual+20. */
 enum ssx3_numeric_order positive=ssx3_native_original_compare_f32(p->effect_intensity_35c,0.0f);
 enum ssx3_numeric_order small=ssx3_native_original_compare_f32(p->effect_intensity_35c,0x1.111112p-6f);
 if((p->physics.mode==1||p->physics.submode==12)&&positive==SSX3_NUM_GREATER&&(small==SSX3_NUM_LESS||small==SSX3_NUM_EQUAL))
  p->effect_intensity_35c=0x1.111112p-6f;
 else if(positive==SSX3_NUM_GREATER){
  p->effect_intensity_35c=ssx3_player_channel_approach(p->effect_intensity_35c,0.0f,step);
  if(ssx3_native_float_equal(p->effect_intensity_35c,0.0f)){
   int e=ssx3_player_queue_reaction(p,s->players,6,0.0f);if(e)return e;
  }
 }
 if(p->effect_mode_360==10){
  p->effect_scalar_364=1.0f;
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->effect_intensity_35c,0.0f);
  if(order==SSX3_NUM_EQUAL){p->effect_mode_360=5;p->effect_intensity_35c=20.0f;}
 }else if(p->effect_value_370==0)p->effect_scalar_364=1.0f;
 else if((p->effect_value_370==1||p->effect_value_370==2)&&p->physics.submode!=6){
  if(!s->module||!s->module->process)return ENODATA;
  struct ssx3_player_process *process=&s->module->process->player;
  float decay=p->effect_value_370==1?process->effect_decay_one:process->effect_decay_two;
  p->effect_scalar_364=ssx3_player_channel_approach(p->effect_scalar_364,0.0f,ssx3_native_original_mul_f32(decay,step));
 }
 struct ssx3_menu_animation_owner *animation=p->load_prefix.animation.animation;
 if(!animation||!s->animations)return ENODATA;
 uint32_t category=0;if(!ssx3_animation_process_category(s->animations,animation,2,&category))return ENODATA;
 float target=category>=20&&category<=26?0.0f:1.0f;
 float feet_step=time.rate==60?0x1.99999cp-5f:ssx3_native_original_mul_f32(0x1.99999cp-5f,time.legacy_frames);
 p->pose_feet_weight_384=ssx3_player_channel_approach(p->pose_feet_weight_384,target,feet_step);
 return 0;
}
