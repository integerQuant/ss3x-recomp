#include "player/speech/metric_speech.h"
#include "player/state/owner.h"
#include "audio/process/sound_process.h"
#include "audio/process/event.h"
#include "audio/process/sound_inherited.h"
#include "audio/process/sound_context.h"
#include "audio/world/sound_spatial.h"
#include "audio/music/voice.h"
#include "audio/speech/speech.h"
#include "audio/speech/schedule.h"
#include "services/process/process_callbacks.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/sound_view.h"
#include "gameplay/session/owner.h"
#include "player/manager/manager.h"
#include "player/speech/speech_listener.h"
#include "player/speech/speech_parameters.h"
#include "player/speech/speech_identity.h"
#include "audio/speech/player_entity.h"
#include "services/game/game_services.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
static int metric_speech(struct ssx3_native_sound_context *sound,struct ssx3_player *player,int32_t argument)
{
 if(!player||!sound||!sound->process||!sound->process->callbacks||!sound->settings.actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 /* 116410 FUCOMPP treats unordered as nonzero. */
 if(ssx3_native_float_equal(0.0f,sound->settings.values[10].requested))return 0;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(player->contact_elapsed_4d0,0.0f);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)return 0;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process)return ENODEV;
 if(process->gameplay){
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  int error=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(error)return error;
  (void)views;if(state&&*state!=0&&*state<10)return 0;
 }
 int error=ssx3_native_audio_actor_lock(sound->settings.actor);if(error)return error;
 int accepted=0;error=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,0x2133,NULL,12,0,NULL,0,&accepted);
 if(!error&&accepted){
  struct ssx3_speech_request request={.event_id=UINT32_C(0x01002133),.parameter_count=1};
  request.parameters[0]=argument;int queued=0;
  error=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);
 }
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return error?error:unlock;
}

/* 114180 calls 118E00(Player,2) directly; the callee owns the same
 * Player/speech gates as the existing bonus-speech path. */
int ssx3_player_metric_mode_speech(struct ssx3_native_sound_context *sound,struct ssx3_player *player)
{return metric_speech(sound,player,2);}

int ssx3_player_metric_bonus_speech(struct ssx3_native_sound_context *sound,struct ssx3_player *player)
{
 if(!player)return EINVAL;
 if(!player->view_icon_class||!player->animation_events_enabled)return 0;
 return metric_speech(sound,player,8);
}
int ssx3_player_lean_warning(struct ssx3_native_sound_context *sound,struct ssx3_player *player,const struct ssx3_game_services_data *data)
{
 if(!player||!sound||!sound->process||!sound->process->callbacks||!sound->settings.actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(ssx3_native_float_equal(sound->settings.values[4].requested,0.0f))return 0;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();if(!process)return ENODEV;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 if(process->gameplay){int error=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(error)return error;}
 if(state&&*state!=0&&*state<10)return 0;
 /*Human's virtual+20 is118D0 (!844); do not substitute118C0. The
  * selected-rider fallback is only reached for that branch or disabled846. */
 if(!player->view_icon_class||!player->animation_events_enabled){
  if(!process->gameplay||!process->gameplay->players)return ENODATA;
  struct ssx3_player *selected=NULL;
  int error=ssx3_sound_select_player(process->gameplay->players,state?*state:15,-1,&selected);
  if(error)return error;if(selected!=player)return 0;
 }
 int error=ssx3_native_audio_actor_lock(sound->settings.actor);if(error)return error;
 int ready=0;error=ssx3_sound_speech_voice_ready(&sound->speech,0,&ready);
 if(!error&&ready){
  int32_t listener=-1;
  if(!views)error=ENODATA;
  else error=ssx3_player_speech_listener(views,player->motion.position,process->player.script_listener_range,&listener);
  if(!error&&listener>=0){
   int32_t character=0;
   error=ssx3_player_speech_identity(sound->process->services,data,player,0,&character);
   int accepted=0;
   struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(player);
   if(!error&&!entity)error=ENODATA;
   if(!error)error=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,0x20b8,entity,character,0,NULL,0,&accepted);
   if(!error&&accepted){
    int32_t variant=0;
    error=ssx3_player_speech_identity(sound->process->services,data,player,0,&character);
    if(!error)error=ssx3_player_speech_identity(sound->process->services,data,player,1,&variant);
    if(!error){
     struct ssx3_speech_request request={.event_id=UINT32_C(0x010020b8),.parameter_count=1};
     uint32_t mask=ssx3_player_speech_character_mask(character,variant);memcpy(&request.parameters[0],&mask,sizeof mask);
     int queued=0;error=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);
    }
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return error?error:unlock;
}
int ssx3_player_metric_landing_sound(struct ssx3_native_sound_context *sound,struct ssx3_player *player,int32_t increment,int32_t previous)
{
 if(!sound||!player||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process)return ENODEV;
 if(process->gameplay){
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  int error=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(error)return error;
  (void)views;if(state&&*state!=0&&*state<10)return 0;
 }
 if(!player->view_icon_class||!player->animation_events_enabled)return 0;
 if(!sound->inherited.effects.count||!sound->inherited.monitors)return ENODEV;
 struct ssx3_sound_context *context=&sound->inherited.context;
 int error=ssx3_sound_context_push(context);if(error)return error;
 int32_t frame=context->depth,original_volume=context->base_volume[frame];
 context->volume_control[frame]=&sound->settings.values[9].effective;
 error=ssx3_sound_context_scale_volume(context,*context->volume_control[frame]);
 if(!error){
  struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[0];
  int32_t bank=effect->state==1?effect->bank_slot:-1;
  struct ssx3_audio_event_result result=ssx3_audio_event_start(&sound->process->device.banks,
   sound->process->device.tick.pool,&sound->process->device.notifications,
   &sound->process->device.random,(int16_t)bank,103,&context->current[frame]);
  error=result.native_error?result.native_error:result.partial?EIO:0;
  if(!error&&(result.game_result>=0||!context->close_on_end[frame])){
   struct ssx3_sound_bank_monitor *monitor=NULL;
   error=ssx3_sound_monitor_open_effect(&sound->inherited,result.game_result,-1,103,original_volume,&monitor);
   if(monitor){effect=&sound->inherited.effects.states[0];monitor->bank_slot=effect->state==1?effect->bank_slot:-1;}
  }
 }
 {int pop=ssx3_sound_context_pop(context);if(!error)error=pop;}
 if(error)return error;
 uint32_t sum_bits=(uint32_t)increment+(uint32_t)previous;int32_t sum;memcpy(&sum,&sum_bits,sizeof sum);
 if(previous<4&&sum>=4&&sum<9)return metric_speech(sound,player,1);
 return 0;
}

/*118D00: non-positional special-state speech; only the actually selected
 *Player may enqueue the authored 20A8 mapping and its one integer payload.*/
int ssx3_player_metric_special_speech(struct ssx3_native_sound_context *sound,struct ssx3_player *player,int32_t argument)
{
 if(!sound||!sound->process||!sound->process->callbacks||!sound->settings.actor||!player)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(ssx3_native_float_equal(0.0f,sound->settings.values[10].requested))return 0;
 if(argument!=2){enum ssx3_numeric_order o=ssx3_native_original_compare_f32(player->contact_elapsed_4d0,0.0f);
  if(o!=SSX3_NUM_LESS&&o!=SSX3_NUM_UNORDERED)return 0;}
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();if(!process||!process->gameplay||!process->gameplay->players)return ENODATA;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 int e=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(e)return e;if(!state)return ENODATA;
 struct ssx3_player *selected=NULL;e=ssx3_sound_select_player(process->gameplay->players,*state,-1,&selected);if(e)return e;
 if(selected!=player||(*state!=0&&*state<10))return 0;
 e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,0x20a8,NULL,12,0,NULL,0,&accepted);
 if(!e&&accepted){struct ssx3_speech_request request={.event_id=UINT32_C(0x010020a8),.parameter_count=1};
  request.parameters[0]=argument;int queued=0;e=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);}
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;
}

/* 118C80 / 118E70: both share the real speech gate and scheduler, while
 * only the former checks Sound's selected Player. */
static int trick_speech(struct ssx3_native_sound_context *sound,struct ssx3_player *player,int32_t argument,int selected_only)
{
 if(!sound||!sound->process||!sound->process->callbacks||!sound->settings.actor||!player)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(ssx3_native_float_equal(0.0f,sound->settings.values[10].requested))return 0;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(player->contact_elapsed_4d0,0.0f);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)return 0;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process)return ENODEV;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;int e=0;
 if(process->gameplay){e=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(e)return e;}
 if(selected_only){struct ssx3_player *selected=NULL;
  if(!process->gameplay||!process->gameplay->players)return ENODATA;
  e=ssx3_sound_select_player(process->gameplay->players,state?*state:0,-1,&selected);if(e)return e;
  if(selected!=player)return 0;}
 if(state&&*state!=0&&*state<10)return 0;
 e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 uint32_t event=selected_only?0x20a7u:0x2145u;int accepted=0;
 e=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,event,NULL,12,0,NULL,0,&accepted);
 if(!e&&accepted){struct ssx3_speech_request request={.event_id=UINT32_C(0x01000000)|event,.parameter_count=1};
  request.parameters[0]=argument;int queued=0;e=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);}
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;
}
int ssx3_player_metric_trick_speech(struct ssx3_native_sound_context *sound,struct ssx3_player *player,int32_t value)
{return trick_speech(sound,player,value,1);}
/* 114A00 pushes the real Sound context, uses setting 9 and runs FF870 before
 * optional 118E70 speech. The latter is selected by raw F32 words. */
int ssx3_player_metric_trick_cue(struct ssx3_native_sound_context *sound,struct ssx3_player *player,int32_t kind,float value)
{
 if(!sound||!sound->process||!sound->process->callbacks||!sound->settings.actor)return EINVAL;
 if(!player&&kind!=4&&kind!=5)return ENOTSUP; /* Source prompt/collectible bank-only calls */
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(player&&(!player->view_icon_class||!player->animation_events_enabled))return 0;
 if(!sound->inherited.effects.count||!sound->inherited.monitors)return ENODEV;
 int32_t instrument=kind==0?0x70:kind==1?0x71:kind==2?0x75:kind==3?0x76:0x74;
 struct ssx3_sound_context *context=&sound->inherited.context;
 int e=ssx3_sound_context_push(context);if(e)return e;
 int32_t frame=context->depth,volume=context->base_volume[frame];
 context->volume_control[frame]=&sound->settings.values[9].effective;
 e=ssx3_sound_context_scale_volume(context,*context->volume_control[frame]);
 if(!e){struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[0];
  int32_t bank=effect->state==1?effect->bank_slot:-1;
  struct ssx3_audio_event_result result=ssx3_audio_event_start(&sound->process->device.banks,
   sound->process->device.tick.pool,&sound->process->device.notifications,&sound->process->device.random,
   (int16_t)bank,(size_t)instrument,&context->current[frame]);
  e=result.native_error?result.native_error:result.partial?EIO:0;
  if(!e&&(result.game_result>=0||!context->close_on_end[frame])){struct ssx3_sound_bank_monitor *monitor=NULL;
   e=ssx3_sound_monitor_open_effect(&sound->inherited,result.game_result,-1,instrument,volume,&monitor);
   if(monitor){effect=&sound->inherited.effects.states[0];monitor->bank_slot=effect->state==1?effect->bank_slot:-1;}}
 }
 {int pop=ssx3_sound_context_pop(context);if(!e)e=pop;}if(e||kind!=2)return e;
 uint32_t bits;memcpy(&bits,&value,4);int32_t speech=bits==0x40000000u?1:bits==0x40400000u?2:
  bits==0x40a00000u?4:bits==0x41200000u?8:0;
 return speech?trick_speech(sound,player,speech,0):0;
}

/* 118E70 continuation admission for 114D60: stage marks the actual mapping
 * commit before any later scheduler/unlock error can be mistaken for a wait. */
int ssx3_player_metric_special_speech_attempt(struct ssx3_native_sound_context *sound,struct ssx3_player *player,int32_t argument,unsigned *stage)
{
 if(!sound||!sound->process||!sound->process->callbacks||!sound->settings.actor||!player||!stage)return EINVAL;
 if(*stage)return EBUSY;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(ssx3_native_float_equal(0.0f,sound->settings.values[10].requested)){*stage=2;return 0;}
 if(argument!=2){enum ssx3_numeric_order o=ssx3_native_original_compare_f32(player->contact_elapsed_4d0,0.0f);
  if(o!=SSX3_NUM_LESS&&o!=SSX3_NUM_UNORDERED){*stage=2;return 0;}}
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();if(!process||!process->gameplay||!process->gameplay->players)return ENODATA;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 int e=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(e)return e;if(!state)return ENODATA;
 struct ssx3_player *selected=NULL;e=ssx3_sound_select_player(process->gameplay->players,*state,-1,&selected);if(e)return e;
 if(selected!=player||(*state!=0&&*state<10)){*stage=2;return 0;}
 e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,0x20a8,NULL,12,0,NULL,0,&accepted);
 if(!e){*stage=1;if(accepted){struct ssx3_speech_request request={.event_id=UINT32_C(0x010020a8),.parameter_count=1};
   request.parameters[0]=argument;int queued=0;e=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);}
  if(!e)*stage=2;}
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;
}
