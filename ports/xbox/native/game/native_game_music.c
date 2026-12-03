#include "native_game_music.h"
#include "native_gameplay_owner.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "native_music_context.h"
#include "native_frontend_sequence.h"
#include "native_sound_process.h"
#include "native_sound_gameplay_frame.h"
#include "native_game_process_context.h"
#include "native_renderer_source.h"
#include "native_process_callbacks.h"
#include "native_audio_event.h"
#include "native_sound_sequence.h"
#include "native_music_song.h"
#include "native_renderer_numeric.h"
#include "native_game_random.h"
#include "native_music_voice.h"
#include "native_audio_voice_pool.h"
#include <math.h>

struct ui_event_call {struct ssx3_native_game_audio *audio;uint32_t instrument;int error;};
/* 10FDD0 pushes a fresh context, selects effect slot zero and lane five,
 * and FF870 launches the real event before allocating its monitor. */
static void ui_event_on_source(void *arg)
{
 struct ui_event_call *call=arg;struct ssx3_native_sound_context *owner=call->audio->owner;
 struct ssx3_native_sound_process *process=owner->process;
 if(!process||process->published!=owner||process->retiring||owner->source_stopped||
    !process->callbacks||!ssx3_process_callbacks_is_actor(process->callbacks)){call->error=EBUSY;return;}
 if(owner->ui_event_error){call->error=owner->ui_event_error;return;}
 if(!owner->inherited.effects.count||!owner->inherited.monitors){call->error=EINVAL;return;}
 struct ssx3_sound_context *context=&owner->inherited.context;
 int error=ssx3_sound_context_push(context);if(error){call->error=error;return;}
 int32_t frame=context->depth;
 context->volume_control[frame]=&owner->settings.values[5].effective;
 int32_t original_volume=context->base_volume[frame];
 error=ssx3_sound_context_scale_volume(context,*context->volume_control[frame]);
 if(!error){
  struct ssx3_script_sound_effect *effect=&owner->inherited.effects.states[0];
  int32_t bank=effect->state==1?effect->bank_slot:-1;
  struct ssx3_audio_event_result result=ssx3_audio_event_start(&process->device.banks,process->device.tick.pool,
   &process->device.notifications,&process->device.random,(int16_t)bank,call->instrument,&context->current[frame]);
  error=result.native_error?result.native_error:(result.partial?EIO:0);
  if(error)fprintf(stderr,"native UI audio event stopped: bank=%d instrument=%u error=%d game_result=%d partial=%u\n",
   bank,(unsigned)call->instrument,error,(int)result.game_result,(unsigned)result.partial);
  if(!error&&result.game_result>=0){
   struct ssx3_sound_bank_monitor *monitor=NULL;
   error=ssx3_sound_monitor_open_effect(&owner->inherited,result.game_result,-1,(int32_t)call->instrument,original_volume,&monitor);
   if(!error&&monitor){effect=&owner->inherited.effects.states[0];monitor->bank_slot=effect->state==1?effect->bank_slot:-1;}
  }
 }
 int pop=ssx3_sound_context_pop(context);if(!error)error=pop;
 /* A failed native operation can follow an already admitted voice. Refuse
  * replay of the event rather than issuing a second committed launch. */
 if(error)owner->ui_event_error=error;
 call->error=error;
}
int ssx3_native_game_audio_submit_ui_event(struct ssx3_native_game_audio *audio,uint32_t event,int *error)
{
 static const int8_t instruments[16]={3,4,2,1,13,-1,-1,16,17,3,4,2,1,13,18,7};
 if(!audio||!error){if(error)*error=EINVAL;return 0;}
 *error=0;if(event>=16||instruments[event]<0)return 1;
 if(!audio->owner||!audio->source_renderer){*error=EINVAL;return 0;}
 struct ui_event_call call={audio,(uint32_t)instruments[event],0};
 if(!ssx3_renderer_source_call(audio->source_renderer,ui_event_on_source,&call,error))return 0;
 *error=call.error;return !*error;
}
int ssx3_native_game_audio_select_named(struct ssx3_native_game_audio *audio,const char *name,
 int32_t resource_index,uint8_t synchronous,int *error)
{
 if(!audio||!audio->owner||!audio->music||!name||!error){if(error)*error=EINVAL;return 0;}
 struct ssx3_native_sound_context *owner=audio->owner;
 if(!owner->process||!owner->process->callbacks||!ssx3_process_callbacks_is_actor(owner->process->callbacks)){*error=EPERM;return 0;}
 if(owner->sound_pause.stage||owner->sound_pause.cleanup_stage){*error=EBUSY;return 0;}
 if(owner->process->published!=owner||owner->source_stopped||owner->process->retiring){*error=EBUSY;return 0;}
 if(audio->music_select_active||audio->music_select_constructing||audio->music_loop_stop_phase){*error=EBUSY;return 0;}
 struct ssx3_sound_context *context=&owner->inherited.context;
 if(context->depth<0||context->depth>=4){*error=EINVAL;return 0;}
 if(!ssx3_native_game_audio_stop_music(audio,error))return 0;
 audio->music_select_active=1;
 int32_t frame=context->depth,volume=context->base_volume[frame];
 uint8_t low=(uint8_t)volume;int8_t level;memcpy(&level,&low,sizeof level);
 if(context->volume_control[frame]){
  *error=ssx3_sound_context_scale_volume(context,*context->volume_control[frame]);if(*error)return 0;
 }
 size_t index=0;*error=ssx3_frontend_sequence_find_song(audio->music,name,&index);
 if(*error){audio->music->current_song=-1;return 0;}
 audio->music->current_song=(int32_t)index;
 if(audio->music->entries[index].song->loop_count>0){
  if(resource_index<0||(size_t)resource_index>=owner->inherited.effects.count){*error=EINVAL;return 0;}
  if(owner->inherited.effects.states[resource_index].mode==0&&
     (!owner->inherited.loader.destination||!owner->inherited.loader.destination_size)){*error=ENODATA;return 0;}
 }
 if(!ssx3_frontend_sequence_construct(&audio->music_select_constructing,audio->music,
  audio->music->entries[index].song,owner->process->sequence_players,owner->process->device.tick.actor,
  owner->process->scheduler,&owner->inherited,&context->current[frame],resource_index,level,synchronous,error))return 0;
 *error=ssx3_native_audio_actor_lock(owner->process->device.tick.actor);if(*error)return 0;
 audio->music->current_sequence=audio->music_select_constructing;audio->music_select_constructing=NULL;
 *error=ssx3_native_audio_actor_unlock(owner->process->device.tick.actor);if(*error)return 0;
 if(!ssx3_frontend_sequence_load_loop_effect(audio->music->current_sequence,owner->process->random,error))return 0;
 audio->music->active_playlist=UINT32_MAX;audio->music->playlist_enabled=1;audio->music_select_active=0;return 1;
}
static void music_loop_release(void *value)
{
 struct ssx3_sound_sequence *sequence=value;
 if(sequence&&sequence->music_loop_loans)--sequence->music_loop_loans;
}
static int music_loop_schedule(struct ssx3_native_game_audio *audio,int32_t interval,
 ssx3_sound_clock_callback callback,struct ssx3_sound_sequence *sequence,const int32_t payload[4])
{
 struct ssx3_audio_channel_actor *actor=audio->owner->inherited.clock.actor;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 if(sequence->music_loop_loans==UINT_MAX){ssx3_native_audio_actor_unlock(actor);return EOVERFLOW;}
 ++sequence->music_loop_loans;int32_t slot=-1;
 error=ssx3_sound_clock_schedule_owned(&audio->owner->inherited.clock,interval,callback,audio,
  sequence,music_loop_release,payload,&slot);
 if(slot<0)--sequence->music_loop_loans;
 int unlock=ssx3_native_audio_actor_unlock(actor);return error?error:unlock;
}
static struct ssx3_sound_clock_callback_result music_loop_beat(void *,struct ssx3_sound_clock_entry *);
static int music_loop_start_beats(struct ssx3_native_game_audio *audio,struct ssx3_sound_sequence *sequence)
{
 const struct ssx3_native_music_song *song=sequence->song;
 float period=ssx3_native_pc24_div_store(60.0,song->bpm);
 period=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(period,1000.0f));
 int32_t elapsed=0;int error=ssx3_native_sound_sequence_primary_elapsed(sequence->players,&elapsed);if(error)return error;
 float elapsed_first=ssx3_native_original_i32_f32(elapsed);
 float remainder=ssx3_native_pc24_store_extended(fmod((double)elapsed_first,(double)period));
 float initial=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers((double)period,(double)remainder));
 error=ssx3_native_sound_sequence_primary_elapsed(sequence->players,&elapsed);if(error)return error;
 float elapsed_second=ssx3_native_original_i32_f32(elapsed);
 double beat=ssx3_native_pc24_divide_registers((double)elapsed_second,(double)period);
 int32_t number;uint32_t next=ssx3_native_pc24_integer_low_word(beat)+1u;memcpy(&number,&next,sizeof number);
 uint32_t random=ssx3_game_random_next(audio->owner->process->random);
 uint32_t divisor=(uint32_t)song->phrases_per_bank-1u;if(!divisor)return EDOM;
 uint32_t base=(random%divisor)*(uint32_t)song->phrase_align;int32_t instrument;memcpy(&instrument,&base,sizeof instrument);
 int32_t payload[4]={instrument,number,ssx3_float_to_game_int(period),0};
 return music_loop_schedule(audio,(int32_t)ssx3_native_pc24_integer_low_word(initial),music_loop_beat,sequence,payload);
}
struct music_loop_call {struct ssx3_native_game_audio *audio;struct ssx3_sound_clock_entry *entry;
 struct ssx3_sound_clock_callback_result result;unsigned completed;};
static void music_loop_wait_source(void *value)
{
 struct music_loop_call *call=value;struct ssx3_native_game_audio *audio=call->audio;
 struct ssx3_sound_sequence *sequence=call->entry->payload_owner;
 call->result.game_result=1;
 if(!sequence||audio->music->current_sequence!=sequence||sequence->resource_index<0||
    (size_t)sequence->resource_index>=audio->owner->inherited.effects.count){call->result.native_error=EINVAL;goto done;}
 int state=audio->owner->inherited.effects.states[sequence->resource_index].state;
 if(state==2)call->result.game_result=0;
 else if(state==1)call->result.native_error=music_loop_start_beats(audio,sequence);
 done:call->completed=1;
}
static struct ssx3_sound_clock_callback_result music_loop_transfer(struct ssx3_native_game_audio *audio,
 struct ssx3_sound_clock_entry *entry,void (*source)(void *))
{
 if(!audio||!audio->owner||!audio->owner->process||!audio->owner->process->callbacks||
    !audio->owner->process->callbacks->actor||!audio->owner->settings.actor)
  return (struct ssx3_sound_clock_callback_result){.native_error=EINVAL};
 struct music_loop_call call={.audio=audio,.entry=entry};int error=0;
 if(!ssx3_native_audio_actor_call_source(audio->owner->settings.actor,audio->owner->process->callbacks->actor,
   source,&call,&error)){
  if(!call.result.native_error)call.result.native_error=error?error:EIO;
 }
 return call.result;
}
static struct ssx3_sound_clock_callback_result music_loop_wait(void *value,struct ssx3_sound_clock_entry *entry)
{return music_loop_transfer(value,entry,music_loop_wait_source);}
static void music_loop_beat_source(void *value)
{
 struct music_loop_call *call=value;struct ssx3_native_game_audio *audio=call->audio;
 struct ssx3_native_sound_context *owner=audio->owner;struct ssx3_sound_sequence *sequence=call->entry->payload_owner;
 struct ssx3_sound_player_special *launch=&audio->music_loop_launch;
 if(!sequence||audio->music->current_sequence!=sequence||!sequence->song){call->result.native_error=EINVAL;goto done;}
 int admission=ssx3_sound_source_context_enter(owner);
 if(admission){call->result.native_error=admission;goto done;}
 admission=ssx3_native_audio_actor_unlock(owner->inherited.clock.actor);
 if(admission){call->result.native_error=admission;goto done;}
 const struct ssx3_native_music_song *song=sequence->song;
 int32_t beat=call->entry->payload[1],phrase=song->beats_per_phrase;
 if(beat>=phrase){beat=0;call->entry->payload[1]=0;if(phrase<=0)goto done;}
 if(beat<0){if(phrase<=0){call->result.native_error=EDOM;goto done;}beat%=phrase;if(beat<0)beat+=phrase;}
 uint32_t raw=(uint32_t)call->entry->payload[0]+(uint32_t)beat;int32_t instrument;memcpy(&instrument,&raw,sizeof instrument);
 if(launch->launch_active){call->result.native_error=EBUSY;goto done;}
 if(sequence->resource_index<0||(size_t)sequence->resource_index>=owner->inherited.effects.count||!owner->inherited.monitors){call->result.native_error=EINVAL;goto done;}
 struct ssx3_sound_context *context=&owner->inherited.context;
 int error=ssx3_sound_context_push(context);if(error){call->result.native_error=error;goto done;}
 int32_t frame=context->depth;launch->launch_active=launch->launch_frame_active=1;
 launch->launch_frame=frame;launch->launch_handle=-1;
 context->volume_control[frame]=&owner->gameplay_sound_user_gain;
 float level=ssx3_native_pc24_div_store(ssx3_native_original_i32_f32(song->async_level),100.0f);
 error=ssx3_sound_context_scale_volume(context,level);int32_t original=context->base_volume[frame];
 if(!error)error=ssx3_sound_context_scale_volume(context,*context->volume_control[frame]);
 context->delay[frame].values[0]=song->delay_time;context->delay[frame].values[1]=song->delay_count;
 context->delay[frame].values[2]=song->delay_feedback;
 if(!error){
  struct ssx3_script_sound_effect *effect=&owner->inherited.effects.states[sequence->resource_index];
  int32_t bank=effect->state==1?effect->bank_slot:-1;
  struct ssx3_audio_event_result result=ssx3_audio_event_start_owned(&owner->process->device.banks,
   owner->process->device.tick.pool,&owner->process->device.notifications,&owner->process->device.random,
   (int16_t)bank,(size_t)instrument,&context->current[frame],&launch->launch_retained);
  launch->launch_started=1;launch->launch_handle=result.game_result;
  error=result.native_error?result.native_error:(result.partial?EIO:0);
  if(!error&&result.game_result>=0&&launch->test_post_voice_error){error=launch->test_post_voice_error;launch->test_post_voice_error=0;}
  if(!error&&(result.game_result>=0||!context->close_on_end[frame])){
   error=ssx3_sound_monitor_open_effect_context(&owner->inherited,context,result.game_result,-1,instrument,original,&launch->launch_monitor);
   if(launch->launch_monitor)launch->launch_monitor->bank_slot=effect->state==1?effect->bank_slot:-1;
   if(!error)error=ssx3_sound_effect_schedule_delays(owner,context,frame,sequence->resource_index,instrument,original);
  }
 }
 if(!error){error=ssx3_sound_context_pop(context);if(!error){launch->launch_active=launch->launch_frame_active=launch->launch_started=0;launch->launch_monitor=NULL;}}
 if(error){launch->launch_error=error;call->result.native_error=error;goto done;}
 raw=(uint32_t)call->entry->payload[1]+1u;memcpy(&call->entry->payload[1],&raw,sizeof raw);
 call->entry->selector=call->entry->payload[2];
 done:call->completed=1;
}
static struct ssx3_sound_clock_callback_result music_loop_beat(void *value,struct ssx3_sound_clock_entry *entry)
{return music_loop_transfer(value,entry,music_loop_beat_source);}
int ssx3_native_game_audio_start_music_loop(struct ssx3_native_game_audio *audio,int *error)
{
 if(!audio||!audio->owner||!audio->music||!error){if(error)*error=EINVAL;return 0;}
 struct ssx3_native_sound_context *owner=audio->owner;
 if(!owner->process||!owner->process->callbacks||!ssx3_process_callbacks_is_actor(owner->process->callbacks)){*error=EPERM;return 0;}
 if(owner->sound_pause.stage||owner->sound_pause.cleanup_stage){*error=EBUSY;return 0;}
 if(owner->process->published!=owner||owner->source_stopped||owner->process->retiring){*error=EBUSY;return 0;}
 if(audio->stop_phase||audio->music_select_active||audio->music_select_constructing||audio->music_loop_stop_phase){*error=EBUSY;return 0;}
 *error=0;struct ssx3_sound_sequence *sequence=audio->music->current_sequence;
 if(!sequence||sequence->flag_4c)return 1;
 if(sequence->close_phase){*error=EBUSY;return 0;}
 if(!sequence->song){*error=ENOTSUP;return 0;}
 sequence->flag_4c=1;audio->effect_wait_timer=music_loop_wait;audio->effect_monitor_timer=music_loop_beat;
 const int32_t payload[4]={0,0,0,0};*error=music_loop_schedule(audio,0,music_loop_wait,sequence,payload);return !*error;
}
int ssx3_native_game_audio_stop_music_loop(struct ssx3_native_game_audio *audio,int *error)
{
 if(!audio||!audio->owner||!audio->music||!error){if(error)*error=EINVAL;return 0;}
 struct ssx3_native_sound_context *owner=audio->owner;
 if(!owner->process||!owner->process->callbacks||!ssx3_process_callbacks_is_actor(owner->process->callbacks)){*error=EPERM;return 0;}
 if(owner->sound_pause.stage||owner->sound_pause.cleanup_stage){*error=EBUSY;return 0;}
 if(owner->process->published!=owner||owner->source_stopped||owner->process->retiring){*error=EBUSY;return 0;}
 if(audio->stop_phase||audio->music_select_active||audio->music_select_constructing){*error=EBUSY;return 0;}
 *error=0;
 if(!audio->music_loop_stop_phase){
  if(!audio->music->current_sequence)return 1;
  audio->music_loop_stop_phase=1;
 }
 if(audio->music_loop_stop_phase==1){
  int completed=0;
  *error=ssx3_sound_clock_cancel_callback_attempt(&owner->inherited.clock,music_loop_wait,audio,&completed);
  if(completed)audio->music_loop_stop_phase=2;
  if(*error||!completed){if(!*error)*error=EBUSY;return 0;}
 }
 if(audio->music_loop_stop_phase==2){
  int completed=0;
  *error=ssx3_sound_clock_cancel_callback_attempt(&owner->inherited.clock,music_loop_beat,audio,&completed);
  if(completed)audio->music_loop_stop_phase=3;
  if(*error||!completed){if(!*error)*error=EBUSY;return 0;}
 }
 if(audio->music_loop_stop_phase==3){
  struct ssx3_sound_sequence *sequence=audio->music->current_sequence;
  if(sequence)sequence->flag_4c=0;
  audio->music_loop_stop_phase=4;
 }
 if(audio->music_loop_stop_phase==4){
  if(audio->music_loop_launch.launch_active){int completed=0;
   *error=ssx3_sound_player_special_reset_attempt(owner,&audio->music_loop_launch,&completed);
   if(!completed){if(!*error)*error=EBUSY;return 0;}
  }
  audio->music_loop_stop_phase=0;
 }
 return !*error;
}
int ssx3_native_game_audio_stop_music(struct ssx3_native_game_audio *audio,int *error)
{
 if(!audio||!audio->owner||!audio->music||!error){if(error)*error=EINVAL;return 0;}
 struct ssx3_native_sound_context *owner=audio->owner;
 if(owner->countdown_one.stage&&!owner->countdown_one.executing){*error=EBUSY;return 0;}
 if(!owner->process||!owner->process->callbacks||!ssx3_process_callbacks_is_actor(owner->process->callbacks)){*error=EPERM;return 0;}
 if(owner->sound_pause.stage||owner->sound_pause.cleanup_stage){*error=EBUSY;return 0;}
 if(audio->music_loop_stop_phase&&!ssx3_native_game_audio_stop_music_loop(audio,error))return 0;
 *error=0;
 if(audio->stop_phase==0){
  struct ssx3_sound_clock *clock=&owner->inherited.clock;
  /* These native identities belong to the respective real producers.
   * No registration exists until its producer binds the identity. */
  if(audio->effect_wait_timer){*error=ssx3_sound_clock_cancel_callback(clock,audio->effect_wait_timer,audio);if(*error)return 0;}
  if(audio->playlist_timer){*error=ssx3_sound_clock_cancel_callback(clock,audio->playlist_timer,audio);if(*error)return 0;}
  if(audio->effect_monitor_timer){*error=ssx3_sound_clock_cancel_callback(clock,audio->effect_monitor_timer,audio);if(*error)return 0;}
  audio->stop_phase=1;
 }
 struct ssx3_sound_sequence *sequence=audio->music->current_sequence;
 if(audio->stop_phase==1){
  if(audio->music_select_constructing&&!ssx3_frontend_sequence_close(&audio->music_select_constructing,error))return 0;
  audio->music_select_active=0;
  if(audio->music_loop_launch.launch_active){int completed=0;
   int reset=ssx3_sound_player_special_reset_attempt(owner,&audio->music_loop_launch,&completed);
   if(!completed){*error=reset?reset:EBUSY;return 0;}
   if(reset){*error=reset;return 0;}
  }
  if(sequence){*error=ssx3_sound_loader_remove_effect(&owner->inherited.loader,&owner->inherited.effects,sequence->resource_index);if(*error)return 0;}
  audio->stop_phase=2;
 }
 if(audio->stop_phase==2){
  sequence=audio->music->current_sequence;
  if(sequence){
   int32_t index=sequence->resource_index;
   if(index<0||(size_t)index>=owner->inherited.effects.count){*error=EINVAL;return 0;}
   struct ssx3_script_sound_effect *effect=&owner->inherited.effects.states[index];
   if(effect->state==1)audio->stop_reset_started=1;
   if(audio->stop_reset_started&&!ssx3_script_sound_effects_reset(&owner->inherited.effects,(size_t)index,error))return 0;
   audio->stop_reset_started=0;
  }
  audio->stop_phase=3;
 }
 if(audio->stop_phase==3){
  sequence=audio->music->current_sequence;
  if(audio->stop_resume_error){*error=audio->stop_resume_error;return 0;}
  if(sequence&&audio->stop_resume_phase==0){
   int completed=0;
   int ok=ssx3_native_sound_sequence_primary_pause(sequence->players,0,&completed,error);
   if(completed)audio->stop_resume_phase=1;
   if(!ok){if(*error!=EBUSY&&*error!=EAGAIN)audio->stop_resume_error=*error?*error:EIO;return 0;}
  }
  if(sequence&&audio->stop_resume_phase==1){
   int completed=0;int ok=ssx3_native_sound_sequence_pause_mask_attempt(sequence->players,audio,UINT32_C(0x11000002),0,&completed,error);
   if(completed)audio->stop_resume_phase=2;
   if(!ok){if(*error!=EBUSY&&*error!=EAGAIN)audio->stop_resume_error=*error?*error:EIO;return 0;}
   if(!completed){*error=EBUSY;return 0;}
  }
  audio->stop_resume_phase=0;
  audio->stop_phase=4;
 }
 if(audio->stop_phase==4){audio->music->playlist_enabled=0;audio->stop_phase=5;}
 if(audio->stop_phase==5){
  struct ssx3_sound_sequence *retiring=audio->music->current_sequence;
  if(retiring){int had_pause=retiring->pause_operation_stage!=0;
   if(!ssx3_frontend_sequence_close(&retiring,error)){
    if(had_pause&&retiring&&!retiring->pause_operation_stage&&*error!=EBUSY&&*error!=EAGAIN)audio->stop_resume_error=*error?*error:EIO;
    return 0;}}
  audio->stop_phase=0;
 }
 return 1;
}

int ssx3_native_game_audio_stop_music_abort(struct ssx3_native_game_audio *audio,int *consumed)
{
 if(!audio||!consumed)return EINVAL;*consumed=0;
 if(!audio->stop_abort_error)audio->stop_abort_error=audio->stop_resume_error;
 audio->stop_resume_error=0;
 struct ssx3_sound_sequence *sequence=audio->music?audio->music->current_sequence:NULL;
 if(audio->stop_phase==3&&audio->stop_resume_phase==1&&sequence){
  int complete=0,native=0;int ok=ssx3_native_sound_sequence_pause_mask_cancel(sequence->players,audio,&complete,&native);
  if(!complete)return native?native:EBUSY;if(!ok&&!audio->stop_abort_error)audio->stop_abort_error=native?native:EIO;
 }
 if(audio->stop_phase==3){audio->stop_resume_error=0;audio->stop_resume_phase=2;}
 int was_frontend_pause=sequence&&sequence->pause_operation_stage;int error=0;
 if(!ssx3_native_game_audio_stop_music(audio,&error)){
  if(was_frontend_pause&&sequence&&!sequence->pause_operation_stage&&error!=EBUSY&&error!=EAGAIN){
   if(!audio->stop_abort_error)audio->stop_abort_error=error?error:EIO;return EBUSY;}
  return error?error:EBUSY;
 }
 *consumed=1;int first=audio->stop_abort_error;audio->stop_abort_error=0;return first;
}

/* 10E2C0 -> 10E470 -> 103010 -> 10E420 -> 102FE0. Playlist IDs 0..9
 * do not enter 10E420/10E470's separate 10,11,18 recovery branches. */
int ssx3_native_game_audio_set_mode(struct ssx3_native_game_audio *audio,int32_t mode,int *error)
{
 if(!audio||!audio->music||!error){if(error)*error=EINVAL;return 0;}
 if(audio->owner&&audio->owner->countdown_one.stage){*error=EBUSY;return 0;}
 *error=0;uint32_t value=(uint32_t)mode;
 if(audio->mode_pending){
  if(audio->mode_error){*error=audio->mode_error;return 0;}
  if(audio->game_music_mode!=value){*error=EBUSY;return 0;}
 }
 else {
  if(audio->game_music_mode==value)return 1;
  audio->game_music_mode=value;
  if(value>9u)return 1;
  static const uint8_t playlists[10]={0,1,2,3,4,5,6,7,8,2};
  audio->pending_playlist=value?playlists[value]:(audio->music->active_playlist==UINT32_MAX?0u:9u);
  audio->mode_pending=1;
 }
 uint32_t playlist=audio->pending_playlist;
 if(!audio->music->playlist_enabled||audio->music->active_playlist==playlist){audio->mode_pending=0;return 1;}
 int ok=1,completed=1;
 if(audio->music->current_sequence){
  int32_t ignored=0;completed=0;
  ok=ssx3_frontend_sequence_select_attempt(audio->music->current_sequence,(int32_t)playlist,0,&ignored,&completed,error);
 }
 /* 103010 stores the requested list after the virtual call, including when
  * the source sequencer reports its own negative game result. */
 if(completed){audio->music->active_playlist=playlist;audio->mode_pending=0;}
 else if(!ok){
  /*18A630 can have enqueued earlier banks before a real native allocation
   * fails. Preserve that prefix and refuse replay until owner retirement. */
  audio->mode_error=*error?*error:EIO;*error=audio->mode_error;
 }
 return ok;
}

static int audio_frontend(struct ssx3_native_game_audio *,int *);
static int audio_preview_admit(struct ssx3_native_game_audio *,int *);
/* 103460 -> virtual +8 (102FE0); a missing/disabled current sequence is
 * the original completed no-effect branch. */
int ssx3_native_game_audio_selection(struct ssx3_native_game_audio *audio,int32_t selection,int *completed,int *error)
{
 if(!error||!completed)return 0;*error=0;*completed=0;if(!audio_preview_admit(audio,error))return 0;
 if(!audio->music->playlist_enabled||!audio->music->current_sequence){*completed=1;return 1;}
 int32_t game_result=0;return ssx3_frontend_sequence_select_attempt(audio->music->current_sequence,selection,0,&game_result,completed,error);
}
int ssx3_native_game_audio_preview(struct ssx3_native_game_audio *audio,size_t index,int *completed,int *error)
{
 if(!error||!completed)return 0;*error=0;*completed=0;if(!audio_preview_admit(audio,error))return 0;
 if(index>=audio->music->count||!audio->music->entries[index].song){*error=EINVAL;return 0;}
 int32_t selection=audio->music->entries[index].song->preview;if(selection<0){*completed=1;return 1;}
 return ssx3_native_game_audio_selection(audio,selection,completed,error);
}

/* 104940 resets the actual current playlist and accumulates admitted music
 * entries and category counts in source order. The saved configured mask and
 * request-list mask remain distinct high-level sound-owner fields. */
static void audio_apply_mask(struct ssx3_native_sound_context *owner,uint64_t mask)
{
 owner->playlist_current=0;owner->playlist_song_count=0;
 memset(owner->playlist_category_count,0,sizeof owner->playlist_category_count);
 for(size_t i=0;i<owner->music.frontend_count;i++)if(mask&(UINT64_C(1)<<i)){
  owner->playlist_current|=UINT64_C(1)<<i;++owner->playlist_song_count;
  for(unsigned j=0;j<5;j++)if(owner->music.entries[i].categories[j])++owner->playlist_category_count[j];
 }
}
static int audio_frontend(struct ssx3_native_game_audio *audio,int *error)
{
 if(!audio||!audio->owner||!audio->music||audio->music!=&audio->owner->music||audio->music->frontend_count>audio->music->count||audio->music->frontend_count>64){*error=EINVAL;return 0;}
 struct ssx3_native_sound_process *sound=audio->owner->process;
 if(!sound||sound->published!=audio->owner||sound->retiring||audio->owner->source_stopped||!sound->callbacks||!ssx3_process_callbacks_is_actor(sound->callbacks)){*error=EBUSY;return 0;}
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process){*error=ENODEV;return 0;}if(process->gameplay){*error=ENOTSUP;return 0;}return 1;
}
static int audio_preview_admit(struct ssx3_native_game_audio *audio,int *error)
{
 if(!audio||!audio->owner||!audio->music||audio->music!=&audio->owner->music||
    audio->music->frontend_count>audio->music->count||audio->music->frontend_count>64){*error=EINVAL;return 0;}
 struct ssx3_native_sound_process *sound=audio->owner->process;
 if(!sound||sound->published!=audio->owner||sound->retiring||audio->owner->source_stopped||!sound->callbacks||
    !ssx3_process_callbacks_is_actor(sound->callbacks)){*error=EBUSY;return 0;}
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process){*error=ENODEV;return 0;}
 if(process->gameplay&&(process->gameplay->pause_frame.sound!=audio->owner||!process->gameplay->pause_frame.sound_paused)){*error=EBUSY;return 0;}
 return 1;
}
/* 10F100 clears +5C48 before testing FD410. The only 10E610 caller is
 * its gameplay-present branch, which remains explicitly unadmitted. */
int ssx3_native_game_audio_map_enter(struct ssx3_native_game_audio *audio,int *error)
{
 if(!error)return 0;*error=0;if(!audio_frontend(audio,error))return 0;
 audio->map_pause_owned=0;return 1;
}
/* 10E590 has real fade/monitor effects for an existing gameplay handle.
 * Never turn such a retained handle into a fabricated completed stop. */
int ssx3_native_game_audio_map_leave(struct ssx3_native_game_audio *audio,int *error)
{
 if(!error)return 0;*error=0;if(!audio_frontend(audio,error))return 0;
 if(audio->map_pause_owned||audio->map_effect_handle>=0){*error=ENOTSUP;return 0;}
 return 1;
}
int ssx3_native_game_audio_map_enter_gameplay(struct ssx3_native_game_audio *audio,const void *owner,int *error)
{
 if(!error)return 0;*error=0;if(!owner||!audio||!audio->owner||!audio->owner->process||!audio->owner->process->callbacks||!audio->music){*error=EINVAL;return 0;}
 struct ssx3_native_sound_context *s=audio->owner;if(!ssx3_process_callbacks_is_actor(s->process->callbacks)){*error=EPERM;return 0;}
 if(s->process->published!=s||s->source_stopped||s->process->closing||s->process->retiring){*error=EBUSY;return 0;}
 if(audio->map_in_use&&audio->map_owner!=owner){*error=EBUSY;return 0;}
 if(audio->map_enter_error){*error=audio->map_enter_error;return 0;}
 if(audio->map_leave_phase){*error=EBUSY;return 0;}
 if(!audio->map_in_use){if(audio->map_sound.attempted||audio->map_effect_handle>=0){*error=EBUSY;return 0;}
  audio->map_in_use=1;audio->map_owner=owner;audio->map_pause_owned=0;
  audio->map_enter_phase=s->music_pause_active?7:s->gameplay_events.guard_53f0?2:1;}
 if(audio->map_enter_phase==1){int done=0,e=ssx3_sound_low_pause(s,1,&done);if(e||!done){*error=e?e:EBUSY;if(e&&e!=EBUSY&&e!=EAGAIN)audio->map_enter_error=e;return 0;}audio->map_pause_owned=1;audio->map_enter_phase=2;}
 if(audio->map_enter_phase==2){if(!ssx3_native_game_audio_submit_ui_event(audio,9,error)){if(s->ui_event_error||(*error!=EBUSY&&*error!=EAGAIN))audio->map_enter_error=*error?*error:EIO;return 0;}audio->map_output_effect=(s->settings.output_mode!=2);audio->map_enter_phase=audio->map_output_effect?3:7;}
 if(audio->map_enter_phase==3){if(audio->music->playlist_enabled&&audio->music->current_sequence&&!ssx3_frontend_sequence_fade(audio->music->current_sequence,1.0f,error)){audio->map_enter_error=*error?*error:EIO;return 0;}audio->map_enter_phase=4;}
 if(audio->map_enter_phase==4){if(!ssx3_native_loading_sound_start(&audio->map_sound,audio,error)){if(audio->map_sound.attempted||(*error!=EBUSY&&*error!=EAGAIN))audio->map_enter_error=*error?*error:EIO;return 0;}audio->map_enter_phase=5;}
 if(audio->map_enter_phase==5){if(audio->music->playlist_enabled&&audio->music->active_playlist!=0){int done=1,ok=1;if(audio->music->current_sequence){int32_t result=0;done=0;ok=ssx3_frontend_sequence_select_attempt(audio->music->current_sequence,0,0,&result,&done,error);}
   if(done)audio->music->active_playlist=0;if(!ok){audio->map_enter_error=*error?*error:EIO;return 0;}if(!done){*error=EBUSY;return 0;}}audio->map_enter_phase=6;}
 if(audio->map_enter_phase==6){if(audio->music->playlist_enabled&&audio->music->current_sequence&&!ssx3_native_sound_sequence_range_parameter(s->process->sequence_players,UINT32_C(0x11000001),127,error)){audio->map_enter_error=*error?*error:EIO;return 0;}audio->map_enter_phase=7;}
 return 1;
}
int ssx3_native_game_audio_map_retire_gameplay(struct ssx3_native_game_audio *audio,const void *owner,int *consumed,int *error)
{
 if(!error||!consumed)return 0;*error=0;*consumed=0;if(!owner||!audio||!audio->owner||!audio->owner->process||!audio->owner->process->callbacks){*error=EINVAL;return 0;}
 struct ssx3_native_sound_context *s=audio->owner;if(!ssx3_process_callbacks_is_actor(s->process->callbacks)){*error=EPERM;return 0;}
 if(s->process->published!=s||s->source_stopped||s->process->closing||s->process->retiring){*error=EBUSY;return 0;}
 if(!audio->map_in_use){*consumed=1;return 1;}if(audio->map_owner!=owner){*error=EBUSY;return 0;}
 if(!audio->map_leave_phase)audio->map_leave_phase=1;
 if(audio->map_leave_phase==1){if(audio->map_enter_phase==1&&(s->low_pause_stage||s->low_pause_error||s->sound_pause_low_active)){int done=0,e=ssx3_sound_low_pause_abort(s,&done);if(!done){*error=e?e:EBUSY;return 0;}if(e&&!audio->map_leave_error)audio->map_leave_error=e;}
  else if(audio->map_pause_owned){int done=0,e=audio->map_pause_abort?ssx3_sound_low_pause_abort(s,&done):ssx3_sound_low_pause(s,0,&done);
   if(!done){if(e&&e!=EBUSY&&e!=EAGAIN){if(!audio->map_leave_error)audio->map_leave_error=e;audio->map_pause_abort=1;}*error=e?e:EBUSY;return 0;}
   if(e&&!audio->map_leave_error)audio->map_leave_error=e;}audio->map_pause_owned=0;audio->map_leave_phase=2;}
 if(audio->map_leave_phase==2){if(audio->map_sound.attempted){int e=0;if(!ssx3_native_loading_sound_stop(&audio->map_sound,&e)){if(audio->map_sound.attempted){*error=e?e:EBUSY;return 0;}if(!audio->map_leave_error)audio->map_leave_error=e?e:EIO;}}audio->map_leave_phase=3;}
 int first=audio->map_leave_error?audio->map_leave_error:audio->map_enter_error;memset(&audio->map_sound,0,sizeof audio->map_sound);
 audio->map_in_use=0;audio->map_owner=NULL;audio->map_output_effect=audio->map_pause_abort=0;audio->map_enter_phase=0;audio->map_leave_phase=0;audio->map_enter_error=audio->map_leave_error=0;*consumed=1;*error=first;return !first;
}
int ssx3_native_game_audio_map_leave_gameplay(struct ssx3_native_game_audio *audio,const void *owner,int *error)
{int consumed=0;return ssx3_native_game_audio_map_retire_gameplay(audio,owner,&consumed,error);}
int ssx3_native_game_audio_ui_mode(struct ssx3_native_game_audio *audio,int32_t mode,uint8_t secondary,int *completed,int *error)
{
 if(!error||!completed)return 0;*error=0;*completed=0;if(!audio_frontend(audio,error))return 0;
 struct ssx3_native_sound_context *owner=audio->owner;
 if(audio->ui_mode_phase){if(audio->ui_mode_target!=mode||audio->ui_mode_secondary!=secondary){*error=EBUSY;return 0;}}
 else {if(owner->settings.output_mode==mode){*completed=1;return 1;}
  owner->settings.output_mode=mode;audio->ui_mode_target=mode;audio->ui_mode_secondary=secondary;audio->ui_mode_phase=1;}
 if(audio->ui_mode_phase==1){if(mode==0)audio_apply_mask(owner,owner->playlist_saved);
  else if(mode==1||mode==3)audio_apply_mask(owner,owner->request_playlist);audio->ui_mode_phase=2;}
 if(audio->ui_mode_phase==2&&mode>=0&&mode<=3){int e=ssx3_sound_settings_secondary(&owner->settings,mode==2?0:secondary);
  if(e){*error=e;return 0;}}
 audio->ui_mode_phase=0;*completed=1;return 1;
}
int ssx3_native_game_audio_request_list(struct ssx3_native_game_audio *audio,uint64_t mask,int *error)
{
 if(!error)return 0;*error=0;if(!audio_frontend(audio,error))return 0;
 struct ssx3_native_sound_context *owner=audio->owner;if(audio->ui_mode_phase){*error=EBUSY;return 0;}
 if(owner->request_playlist!=mask){owner->request_playlist=mask;
  if(owner->settings.output_mode==1||owner->settings.output_mode==3)audio_apply_mask(owner,mask);}
 return 1;
}
