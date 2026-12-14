#include "physics/air/landing.h"
#include "physics/ground/ground_contact.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "physics/control/control.h"
#include "player/state/lifecycle.h"
#include "player/spray/spray.h"
#include "gameplay/metrics/metrics.h"
#include "services/numeric/renderer_numeric.h"
#include "physics/sound/player_jump.h"
#include <errno.h>
#include <string.h>

static int32_t signed_word(uint32_t u){int32_t i;memcpy(&i,&u,4);return i;}
static int fail(struct ssx3_player *p,int e){if(e)p->physics.input_failure=e;return e;}
int ssx3_player_finish_landing(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,int32_t first,int32_t air,int32_t ground,
 const struct ssx3_player_ground_contact *contact,float strength)
{
 if(!p||!s||!process||!contact||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 if(!p->metrics)return fail(p,ENODATA);
 struct ssx3_game_result *r=&p->metrics->statistics;
 int32_t before_12c=signed_word(r->chain_trick_total),before_10c=signed_word(r->source_10c),before_190=r->total_score;
 float amount;int e=ssx3_player_finish_landing_score(p,p->current_stance!=p->spawn_stance,first,air,ground,&amount);
 if(e)return fail(p,e);
 int32_t after_12c=signed_word(r->chain_trick_total),after_10c=signed_word(r->source_10c),after_190=r->total_score;
 e=ssx3_player_finish_replay_statistics(p,1);if(e)return fail(p,e);
 if(before_10c<after_10c&&p->effect_mode_360<10){
  int32_t room=signed_word(10u-(uint32_t)p->effect_mode_360);
  int32_t change=signed_word((uint32_t)after_10c-(uint32_t)before_10c);
  if(change>=room)change=room;
  p->effect_mode_360=signed_word((uint32_t)p->effect_mode_360+(uint32_t)change);
  if(p->effect_mode_360==10)p->effect_intensity_35c=60.0f;
 }
 int accepted;
 e=ssx3_player_spray_impact(&p->physics.effects.spray,p,contact->point,contact->normal,
  strength,contact->surface_index,0,&accepted);if(e)return fail(p,e);
 if(p->view_icon_class){
  int kind=0;
  if(before_12c<after_12c)kind=3;
  else if(before_10c<after_10c)kind=2;
  else {int eligible;int32_t delta=signed_word((uint32_t)after_190-(uint32_t)before_190);
   e=ssx3_player_score_achievement(p,delta,&eligible);if(e)return fail(p,e);
   if(eligible)kind=1;
  }
  if(kind){e=ssx3_player_queue_reaction(p,s->players,kind,0.0f);if(e)return fail(p,e);}
 }
 struct ssx3_native_sound_context *sound;
 e=ssx3_player_sound_binding(p,&sound);if(e)return fail(p,e);
 e=ssx3_player_control_score_gain(p,process,s->characters,s->service_data,s->players,sound,amount,1);
 if(e)return fail(p,e);
 if(ssx3_native_original_compare_f32(amount,0.0f)==SSX3_NUM_GREATER)p->air_stream_intensity=0.0f;
 if(!p->player_class||!p->player_class->observe_maximum)return fail(p,ENODATA);
 p->player_class->observe_maximum(p,ssx3_native_original_mul_f32(strength,0.5f));
 e=ssx3_sound_player_land(sound,p,s,amount);
 return fail(p,e);
}
