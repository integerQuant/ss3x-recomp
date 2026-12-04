#include "native_sound_gameplay_events.h"
#include "native_sound_player_special.h"
#include "native_sound_player_stop.h"
#include "native_sound_player_queue.h"
#include "native_grid_object.h"
#include "native_grid_property.h"
#include "native_sound_process.h"
#include "native_sound_inherited.h"
#include "native_sound_context.h"
#include "native_audio_event.h"
#include "native_player_owner.h"
#include "native_process_callbacks.h"
#include "native_game_process_context.h"
#include "native_gameplay_sound_view.h"
#include "native_gameplay_owner.h"
#include "native_replay_owner.h"
#include "native_sound_countdown_music.h"
#include "native_frontend_sequence.h"
#include "native_sound_player_jump.h"
#include "native_player_metric_speech.h"
#include "native_player_manager.h"
#include "native_player_reset.h"
#include "native_sound_spatial.h"
#include "native_first_state_owner.h"
#include "native_frontend_map.h"
#include "native_game_services.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

static int delayed_context_admit(const struct ssx3_native_sound_context *sound)
{return sound->delayed_special.launch_active||sound->delayed_reservation_active||sound->delayed_abort_active?EBUSY:0;}
static int admit(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,int *enabled)
{
 if(!sound||!player||!enabled||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();if(!process)return ENODEV;
 if(process->gameplay){const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  int error=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(error)return error;
  (void)views;if(state&&*state!=0&&*state<10){*enabled=0;return 0;}}
 *enabled=player->view_icon_class&&player->animation_events_enabled;return 0;
}
int ssx3_sound_player_metric_gain(struct ssx3_native_sound_context *sound,const struct ssx3_player *player)
{
 if(!player)return EINVAL;
 if(!player->view_icon_class||!player->animation_events_enabled)return 0;
 if(!sound||!sound->process||!sound->process->callbacks)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(player->local_human_index<0||player->local_human_index>=2)return ERANGE;
 sound->player_metric_pitch[player->local_human_index]=0x1000u;return 0;
}
static int start_parameters(struct ssx3_native_sound_context *sound,struct ssx3_sound_player_special *owner,int32_t effect_index,int32_t instrument,float *gain,int32_t *handle,int *monitor_owned,int full_volume,int32_t raw_volume,int pitch_override)
{
 *monitor_owned=0;
 if(!sound->inherited.clock.actor)return ENODEV;
 int locked=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(locked)return locked;
 if(sound->contact_monitor.launch_active||owner->launch_active||owner->reset_active||(owner!=&sound->player_special&&sound->player_special.launch_active)||(owner!=&sound->delayed_special&&sound->delayed_special.launch_active)){ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);return EBUSY;}
 if(effect_index<0||(size_t)effect_index>=sound->inherited.effects.count||!sound->inherited.monitors){ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);return ENODEV;}
 struct ssx3_sound_context *context=owner==&sound->delayed_special?&sound->delayed_context:&sound->inherited.context;
 owner->launch_active=1;owner->launch_handle=-1;
 int error=ssx3_sound_context_push(context);if(error)goto failed;
 int32_t frame=context->depth,volume=context->base_volume[frame];
 if(full_volume){context->base_volume[frame]=raw_volume;context->current[frame].layer.volume=(uint8_t)(raw_volume<0?0:raw_volume>127?127:raw_volume);volume=raw_volume;}
 if(pitch_override>=0)context->current[frame].layer.pitch_scale=(uint16_t)pitch_override;
 owner->launch_frame=frame;owner->launch_frame_active=1;
 context->volume_control[frame]=gain;
 if(gain)error=ssx3_sound_context_scale_volume(context,*gain);
 if(!error){
  struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[effect_index];
  int32_t bank=effect->state==1?effect->bank_slot:-1;
   struct ssx3_audio_event_result result=ssx3_audio_event_start_owned(&sound->process->device.banks,
    sound->process->device.tick.pool,&sound->process->device.notifications,&sound->process->device.random,
    (int16_t)bank,(size_t)instrument,&context->current[frame],&owner->launch_retained);
   owner->launch_started=1;owner->launch_handle=result.game_result;
  *handle=result.game_result;error=result.native_error?result.native_error:result.partial?EIO:0;
  if(!error&&*handle>=0&&owner->test_post_voice_error){error=owner->test_post_voice_error;owner->test_post_voice_error=0;}
  if(!error&&(*handle>=0||!context->close_on_end[frame])){
    error=ssx3_sound_monitor_open_effect_context(&sound->inherited,context,*handle,-1,instrument,volume,&owner->launch_monitor);
    if(owner->launch_monitor){*monitor_owned=1;effect=&sound->inherited.effects.states[effect_index];owner->launch_monitor->bank_slot=effect->state==1?effect->bank_slot:-1;}
  }
 }
 if(error)goto failed;
 error=ssx3_sound_context_pop(context);if(error)goto failed;
 owner->launch_frame_active=owner->launch_active=owner->launch_started=0;owner->launch_monitor=NULL;return ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);
failed:owner->launch_error=error;{int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);return error?error:unlock;}
}
static int start(struct ssx3_native_sound_context *sound,struct ssx3_sound_player_special *owner,int32_t instrument,unsigned setting,int32_t *handle,int *monitor_owned,int full_volume,int pitch_override)
{return start_parameters(sound,owner,0,instrument,&sound->settings.values[setting].effective,handle,monitor_owned,full_volume,127,pitch_override);}
static int delay_control_owned(struct ssx3_native_sound_context *sound,const void *control)
{
 if(!control||control==&sound->gameplay_sound_user_gain||control==&sound->gameplay_monitor_counter_5408)return 1;
 for(unsigned i=0;i<11;i++)if(control==&sound->settings.values[i].effective)return 1;
 for(unsigned i=0;i<10;i++)if(control==&sound->settings.effect_gains[i])return 1;
 return 0;
}
static int32_t delay_percent(int32_t value,int32_t percent)
{
 uint32_t raw=(uint32_t)value*(uint32_t)percent;int32_t product;memcpy(&product,&raw,sizeof product);return product/100;
}
int ssx3_sound_effect_schedule_delays(struct ssx3_native_sound_context *sound,struct ssx3_sound_context *context,int32_t frame,int32_t effect,int32_t instrument,int32_t original_volume)
{
 if(!sound||!context||frame<0||frame>=4||context->depth!=frame||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 struct ssx3_sound_delay *delay=&context->delay[frame];if(delay->values[1]<=0)return 0;
 if(effect<0||(size_t)effect>=sound->inherited.effects.count||!delay_control_owned(sound,context->volume_control[frame]))return ENOTSUP;
 int32_t volume=delay_percent(original_volume,delay->values[3]);uint32_t elapsed=0;
 do{
  elapsed+=(uint32_t)delay->values[0];--delay->values[1];volume=delay_percent(volume,delay->values[2]);
  if(volume>=127)volume=127;else if(volume<=0)break;
  int32_t milliseconds;memcpy(&milliseconds,&elapsed,sizeof milliseconds);
  int32_t payload[4]={effect,instrument,volume,0},slot=-1,committed=0;
  int error=ssx3_sound_clock_schedule_attempt(&sound->inherited.clock,milliseconds,ssx3_sound_player_delayed_cue,sound,context->volume_control[frame],payload,&slot,&committed);
  if(error)return error;
 }while(delay->values[1]>0);
 return 0;
}
int ssx3_sound_player_countdown_cue(struct ssx3_native_sound_context *sound)
{
 if(!sound||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 int32_t handle=-1;int monitor_owned=0;
 return start(sound,&sound->player_special,104,9,&handle,&monitor_owned,1,-1);
}
static int abort_launch_locked_continue(struct ssx3_native_sound_context *sound,struct ssx3_sound_player_special *owner,
 struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};if(!owner->launch_active){out->completed=1;return 0;}
 if(!owner->launch_cancel.operation_error)owner->launch_cancel.operation_error=owner->launch_error;
 int error=0;unsigned child_pending=0;
 if(owner->launch_monitor&&owner->launch_monitor->mode==1&&owner->launch_monitor->handle==owner->launch_handle){
  struct ssx3_sound_monitor_outcome child={0};error=ssx3_sound_monitor_reset(&sound->inherited,owner->launch_monitor,&child);
  if(child.consumed_error&&!owner->launch_cancel.cleanup_error)owner->launch_cancel.cleanup_error=child.consumed_error;
  if(!child.backend_completed){child_pending=child.pending_io;goto pending;}
  if(error&&!owner->launch_cancel.cleanup_error)owner->launch_cancel.cleanup_error=error;
 }
 owner->launch_monitor=NULL;
 if(owner->launch_started&&owner->launch_handle>=0){
  struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;if(!pool||!pool->actor){error=EINVAL;goto pending;}
  error=ssx3_native_audio_actor_lock(pool->actor);if(error)goto pending;
  struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(pool,(uint32_t)owner->launch_handle);
  if(v)error=ssx3_audio_voice_pool_release_locked(pool,v);if(!error)owner->launch_handle=-1;
  int unlock=ssx3_native_audio_actor_unlock(pool->actor);
  if(unlock&&!owner->launch_cancel.cleanup_error)owner->launch_cancel.cleanup_error=unlock;
  if(error||unlock){if(!error)error=unlock;goto pending;}
 }
 if(owner->launch_frame_active){
  struct ssx3_sound_context *context=owner==&sound->delayed_special?&sound->delayed_context:&sound->inherited.context;
  if(context->depth!=owner->launch_frame){error=EBUSY;goto pending;}
  error=ssx3_sound_context_pop(context);if(error)goto pending;owner->launch_frame_active=0;
 }
 if(owner->launch_retained.count||owner->launch_retained.cleanup_error){struct ssx3_sound_cancel_outcome child={0};
  error=ssx3_audio_event_retained_abort_continue(sound->process->device.tick.pool,&owner->launch_retained,&child);
  if(child.cleanup_error&&!owner->launch_cancel.cleanup_error)owner->launch_cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){child_pending=child.pending;goto pending;}
 }
 *out=owner->launch_cancel;out->completed=1;owner->launch_cancel=(struct ssx3_sound_cancel_outcome){0};
 owner->launch_active=owner->launch_started=0;owner->launch_error=0;return out->cleanup_error;
pending:
 *out=owner->launch_cancel;if(!out->operation_error&&!out->cleanup_error)out->pending=child_pending;return error?error:EBUSY;
}
static int abort_launch_continue(struct ssx3_native_sound_context *sound,struct ssx3_sound_player_special *owner,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!sound||!owner||!sound->inherited.clock.actor)return EINVAL;
 if(owner->launch_active){*out=owner->launch_cancel;if(!out->operation_error)out->operation_error=owner->launch_error;}
 int error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)return error;
 error=abort_launch_locked_continue(sound,owner,out);
 int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);
 if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;
 if(out->operation_error||out->cleanup_error)out->pending=0;
 if(!out->completed&&out->cleanup_error&&!owner->launch_cancel.cleanup_error)owner->launch_cancel.cleanup_error=out->cleanup_error;
 return out->completed?out->cleanup_error:error?error:unlock?unlock:EBUSY;
}
static int abort_launch(struct ssx3_native_sound_context *sound,struct ssx3_sound_player_special *owner,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};
 int e=abort_launch_continue(sound,owner,&out);*done=(int)out.completed;return out.operation_error?out.operation_error:e;
}
int ssx3_sound_delayed_cue_abort_continue(struct ssx3_native_sound_context *sound,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!sound||!sound->inherited.clock.actor)return EINVAL;
 if(sound->delayed_abort_active)*out=sound->delayed_cancel;
 else if(sound->delayed_special.launch_active)out->operation_error=sound->delayed_special.launch_error;
 int error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)return error;
 sound->delayed_abort_active=1;
 struct ssx3_sound_cancel_outcome child={0};error=abort_launch_locked_continue(sound,&sound->delayed_special,&child);
 if(child.operation_error&&!sound->delayed_cancel.operation_error)sound->delayed_cancel.operation_error=child.operation_error;
 if(child.cleanup_error&&!sound->delayed_cancel.cleanup_error)sound->delayed_cancel.cleanup_error=child.cleanup_error;
 unsigned retired=child.completed;
 if(retired&&sound->delayed_reservation_active){
  if(sound->inherited.context.depth!=sound->delayed_reservation_frame){retired=0;error=EBUSY;}
  else {int e=ssx3_sound_context_pop(&sound->inherited.context);if(e){retired=0;error=e;}else sound->delayed_reservation_active=0;}
 }
 int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);
 if(unlock&&!sound->delayed_cancel.cleanup_error)sound->delayed_cancel.cleanup_error=unlock;
 *out=sound->delayed_cancel;
 if(retired){out->completed=1;sound->delayed_cancel=(struct ssx3_sound_cancel_outcome){0};sound->delayed_abort_active=0;return out->cleanup_error;}
 return error?error:unlock?unlock:EBUSY;
}
int ssx3_sound_delayed_cue_abort(struct ssx3_native_sound_context *sound,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_delayed_cue_abort_continue(sound,&out);*done=(int)out.completed;return out.operation_error?out.operation_error:e;
}
static int stop_pending_continue(struct ssx3_native_sound_context *sound,struct ssx3_sound_player_special *owner,
 struct ssx3_sound_monitor_outcome *out)
{
 int error=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,owner->handle,0.0f,out);
 if(out->backend_completed)owner->pending_stop=0;return error;
}
static int stop_pending(struct ssx3_native_sound_context *sound,struct ssx3_sound_player_special *owner)
{struct ssx3_sound_monitor_outcome out={0};return stop_pending_continue(sound,owner,&out);}
/* 113600: the callback cancellation precedes either genuine bank-0 event.
 * The first handle is a real Sound owner, shared by all admitted Players. */
int ssx3_sound_player_special_begin(struct ssx3_native_sound_context *sound,
 struct ssx3_sound_player_special *owner,const struct ssx3_player *player,int secondary)
{
 if(!owner)return EINVAL;int enabled=0,error=admit(sound,player,&enabled);if(error||!enabled)return error;
 if(owner->pending_stop||owner->launch_active||owner->reset_active)return EBUSY;
 int completed=0;error=ssx3_sound_clock_cancel_callback_attempt(&sound->inherited.clock,
  ssx3_sound_player_clock_callback,sound,&completed);if(error)return error;if(!completed)return EBUSY;
 if(owner->count==0){
   int32_t handle=-1;int monitor_owned=0;error=start(sound,owner,122,9,&handle,&monitor_owned,0,-1);owner->handle=handle;
  if(error){if(monitor_owned)owner->pending_stop=1;return error;}
  /* Until the real reference increment, own any admitted monitor on error. */
  if(monitor_owned)owner->pending_stop=1;
 }
 if(secondary){int32_t unused=-1;int monitor_owned=0;error=start(sound,owner,74,9,&unused,&monitor_owned,0,-1);if(error)return error;}
 uint32_t bits=(uint32_t)owner->count+1u;memcpy(&owner->count,&bits,sizeof bits);owner->pending_stop=0;
 return 0;
}
/* 113700: decrement first; the shared monitor stops only on transition to 0.
 * A negative result clamps to zero without manufacturing a stop. */
int ssx3_sound_player_special_end(struct ssx3_native_sound_context *sound,
 struct ssx3_sound_player_special *owner,const struct ssx3_player *player)
{
 if(!owner)return EINVAL;if(owner->reset_active)return EBUSY;
 /* Once the source decrement committed, resume that stop even if the live
  * Player gate subsequently changes; a new gate must not fake completion. */
 if(owner->pending_end){
  if(!sound||!sound->process||!sound->process->callbacks)return EINVAL;
  if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
  int error=stop_pending(sound,owner);if(!owner->pending_stop)owner->pending_end=0;return error;
 }
 int enabled=0,error=admit(sound,player,&enabled);if(error||!enabled)return error;
 if(owner->launch_active)return EBUSY;
 if(owner->pending_stop)return EBUSY;
 uint32_t bits=(uint32_t)owner->count-1u;memcpy(&owner->count,&bits,sizeof bits);
 if(owner->count>0)return 0;
 if(owner->count==0){owner->pending_stop=owner->pending_end=1;error=stop_pending(sound,owner);
  if(!owner->pending_stop)owner->pending_end=0;}
 owner->count=0;return error;
}
int ssx3_sound_player_special_empty(struct ssx3_native_sound_context *sound,
 struct ssx3_sound_player_special *owner,const struct ssx3_player *player)
{
 if(!owner)return EINVAL;int enabled=0,error=admit(sound,player,&enabled);if(error||!enabled)return error;
 if(owner->pending_stop||owner->launch_active||owner->reset_active)return EBUSY;
 int completed=0;error=ssx3_sound_clock_cancel_callback_attempt(&sound->inherited.clock,
  ssx3_sound_player_clock_callback,sound,&completed);if(error)return error;if(!completed)return EBUSY;
 int32_t handle=-1;int monitor_owned=0;return start(sound,owner,108,9,&handle,&monitor_owned,0,-1);
}
int ssx3_sound_player_special_reset_continue(struct ssx3_native_sound_context *sound,struct ssx3_sound_player_special *owner,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!sound||!owner||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(owner->reset_active)*out=owner->reset_cancel;
 else out->operation_error=owner->launch_error;
 if(!owner->reset_active){
  int diagnostic=0,e=0;
  if(owner->pending_stop)e=ssx3_sound_inherited_handoff_stop_error(&sound->inherited,1,owner->handle,&diagnostic);
  if(e)return e;
  owner->reset_active=1;owner->reset_cancel.operation_error=owner->launch_error?owner->launch_error:diagnostic;
 }
 if(owner->launch_active){struct ssx3_sound_cancel_outcome child={0};int error=abort_launch_continue(sound,owner,&child);
  if(child.operation_error&&!owner->reset_cancel.operation_error)owner->reset_cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!owner->reset_cancel.cleanup_error)owner->reset_cancel.cleanup_error=child.cleanup_error;
  owner->retirement_error=owner->reset_cancel.cleanup_error;
  if(!child.completed){*out=owner->reset_cancel;if(!out->operation_error&&!out->cleanup_error)out->pending=child.pending;return error?error:EBUSY;}
  if(owner==&sound->player_special)sound->countdown_cue_failed=0;
 }
 if(owner->count>0)owner->pending_stop=1;
 if(owner->pending_stop){struct ssx3_sound_monitor_outcome child={0};int error=stop_pending_continue(sound,owner,&child);
  if(child.consumed_error&&!owner->reset_cancel.cleanup_error)owner->reset_cancel.cleanup_error=child.consumed_error;
  if(child.backend_completed&&error&&!owner->reset_cancel.cleanup_error)owner->reset_cancel.cleanup_error=error;
  owner->retirement_error=owner->reset_cancel.cleanup_error;
  if(!child.backend_completed){*out=owner->reset_cancel;if(!out->operation_error&&!out->cleanup_error)out->pending=child.pending_io;return error?error:EBUSY;}
 }
 owner->count=0;owner->pending_end=0;*out=owner->reset_cancel;out->completed=1;
 owner->reset_cancel=(struct ssx3_sound_cancel_outcome){0};owner->reset_active=0;owner->retirement_error=0;return out->cleanup_error;
}
int ssx3_sound_player_special_reset_attempt(struct ssx3_native_sound_context *sound,struct ssx3_sound_player_special *owner,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_player_special_reset_continue(sound,owner,&out);*completed=(int)out.completed;
 return out.operation_error?out.operation_error:e;
}
int ssx3_sound_player_special_reset(struct ssx3_native_sound_context *sound,struct ssx3_sound_player_special *owner)
{int completed=0;return ssx3_sound_player_special_reset_attempt(sound,owner,&completed);}

#include "native_renderer_numeric.h"
/* 2346D -> 2CBC0(0,0): do not change the live Player scalar until its
 * actual conditional 113700 Sound operation has returned. */
int ssx3_player_script_clear_sound_state(struct ssx3_native_sound_context *sound,
 struct ssx3_sound_player_special *owner,struct ssx3_player *player)
{
 if(!player)return EINVAL;
 if(ssx3_native_original_compare_f32(player->camera_scalar_368,0.0f)==SSX3_NUM_GREATER){
  int error=ssx3_sound_player_special_end(sound,owner,player);if(error)return error;
 }
 player->camera_scalar_368=0.0f;return 0;
}

/*113BA0 uses a non-positional bank0/123 cue with actual setting5. The
 *Sound-owned native launch carrier already retains partial FF870 work. */
static int cue(struct ssx3_native_sound_context *sound,int32_t instrument,unsigned setting)
{
 if(!sound||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 struct ssx3_sound_player_special *owner=&sound->player_special;
 if(owner->launch_active)return EBUSY;
 int32_t handle=-1;int monitor_owned=0;return start(sound,owner,instrument,setting,&handle,&monitor_owned,0,-1);
}
int ssx3_sound_player_rank_cue(struct ssx3_native_sound_context *sound)
{
 if(!sound||!sound->process||!sound->process->callbacks||!sound->inherited.clock.actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 int32_t handle=-1;int owned=0;
 int e=start(sound,&sound->player_special,0x6d,9,&handle,&owned,0,-1);if(e)return e;
 e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
 uint32_t bits=sound->inherited.clock.ticks+200u;int32_t deadline;memcpy(&deadline,&bits,4);
 int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock)return unlock;
 return ssx3_sound_player_queue_add(sound,1,handle,deadline,0,0);
}
int ssx3_sound_player_rank_cue_abort_continue(struct ssx3_native_sound_context *sound,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!sound||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 return abort_launch_continue(sound,&sound->player_special,out);
}
int ssx3_sound_player_rank_cue_abort(struct ssx3_native_sound_context *sound,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_player_rank_cue_abort_continue(sound,&out);
 *completed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}

int ssx3_sound_player_recovery_cue(struct ssx3_native_sound_context *sound)
{return cue(sound,123,5);}
int ssx3_sound_player_wall_cue(struct ssx3_native_sound_context *sound,const struct ssx3_player *p)
{
 if(!p)return EINVAL;if(!p->view_icon_class||!p->animation_events_enabled)return 0;
 return cue(sound,97,9);
}

/*113C40: authored air-trick cue; unlike Replay-gated cues this checks
 * only the live Player's two actual view/event bytes before bank-0 119. */
int ssx3_sound_player_air_trick_cue(struct ssx3_native_sound_context *sound,const struct ssx3_player *p)
{
 if(!p)return EINVAL;if(!p->view_icon_class||!p->animation_events_enabled)return 0;
 return cue(sound,119,9);
}
int ssx3_sound_player_landing_input_cue(struct ssx3_native_sound_context *sound,const struct ssx3_player *p)
{
 int enabled=0,e=admit(sound,p,&enabled);if(e||!enabled)return e;
 return cue(sound,108,9);
}
int ssx3_sound_player_bailout_rate(struct ssx3_native_sound_context *sound,const struct ssx3_player *p,float rate)
{
 int enabled=0,e=admit(sound,p,&enabled);if(e||!enabled)return e;
 if(p->local_human_index<0||p->local_human_index>=2)return ERANGE;
 int32_t index=p->local_human_index;float previous;memcpy(&previous,&sound->player_state_5c40[index],4);
 float chosen=ssx3_native_original_compare_f32(previous,rate)==SSX3_NUM_LESS?previous:rate;
 double scaled=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(chosen),-0.2f);
 uint32_t ticks=ssx3_native_pc24_integer_low_word(scaled);
 uint16_t pitch=(uint16_t)(UINT32_C(0x1000)-ticks*UINT32_C(80));
 struct ssx3_sound_player_special *owner=&sound->player_special;int32_t handle=-1;int monitor_owned=0;
 e=start(sound,owner,95,9,&handle,&monitor_owned,1,pitch);if(e)return e;
 memcpy(&sound->player_state_5c40[index],&rate,4);return 0;
}
int ssx3_sound_player_bailout_rate_full(struct ssx3_native_sound_context *sound,const struct ssx3_player *p)
{
 int enabled=0,e=admit(sound,p,&enabled);if(e||!enabled)return e;
 if(p->local_human_index<0||p->local_human_index>=2)return ERANGE;
 int32_t index=p->local_human_index;float previous;memcpy(&previous,&sound->player_state_5c40[index],4);
 if(ssx3_native_float_equal(previous,1.0f))return 0;
 struct ssx3_sound_player_special *owner=&sound->player_special;int32_t handle=-1;int monitor_owned=0;
 e=start(sound,owner,96,9,&handle,&monitor_owned,1,-1);if(e)return e;
 uint32_t one=UINT32_C(0x3f800000);memcpy(&sound->player_state_5c40[index],&one,4);return 0;
}

#include "native_player_metric_speech.h"
struct delayed_cue_call {
 struct ssx3_native_sound_context *sound;
 struct ssx3_sound_clock_entry *entry;
 struct ssx3_sound_clock_callback_result result;
 int pitched,completed;
};
static void delayed_cue_source(void *value)
{
 struct delayed_cue_call *call=value;struct ssx3_native_sound_context *sound=call->sound;
 struct ssx3_sound_clock_entry *entry=call->entry;
 if(sound->contact_monitor.launch_active||sound->delayed_reservation_active){call->result.native_error=EBUSY;return;}
 int error=ssx3_sound_context_push(&sound->inherited.context);
 if(error){call->result.native_error=error;return;}
 int32_t frame=sound->inherited.context.depth;
 sound->delayed_reservation_active=1;sound->delayed_reservation_frame=frame;
 int32_t handle=-1;int monitor_owned=0;
 call->result.game_result=1;
 call->result.native_error=start_parameters(sound,&sound->delayed_special,entry->payload[0],entry->payload[1],entry->payload_owner,&handle,&monitor_owned,1,entry->payload[2],call->pitched?(uint16_t)entry->payload[3]:-1);
 if(sound->inherited.context.depth!=frame){if(!call->result.native_error)call->result.native_error=EBUSY;}
 else {error=ssx3_sound_context_pop(&sound->inherited.context);if(!error)sound->delayed_reservation_active=0;if(!call->result.native_error)call->result.native_error=error;}
 call->completed=1;
}
static struct ssx3_sound_clock_callback_result delayed_cue(void *target,struct ssx3_sound_clock_entry *entry,int pitched)
{
 struct ssx3_native_sound_context *sound=target;
 if(!sound||!entry||!sound->process||!sound->process->callbacks||!sound->process->callbacks->actor||!sound->settings.actor)return (struct ssx3_sound_clock_callback_result){.native_error=EINVAL};
 if(!delay_control_owned(sound,entry->payload_owner)||entry->payload[0]<0||(size_t)entry->payload[0]>=sound->inherited.effects.count||(pitched&&(entry->payload_owner!=&sound->settings.values[9].effective||entry->payload[0]!=0||entry->payload[2]!=127||entry->payload[1]!=101)))return (struct ssx3_sound_clock_callback_result){.native_error=ENOTSUP};
 struct delayed_cue_call call={.sound=sound,.entry=entry,.pitched=pitched};int native=0;
 if(!ssx3_native_audio_actor_call_source(sound->settings.actor,sound->process->callbacks->actor,delayed_cue_source,&call,&native)){
  if(!call.completed&&native==EAGAIN)return (struct ssx3_sound_clock_callback_result){.native_pending=1};
  if(call.completed){if(!call.result.native_error)call.result.native_error=native?native:EIO;return call.result;}
  return (struct ssx3_sound_clock_callback_result){.native_error=native?native:EIO};
 }
 return call.result;
}
struct ssx3_sound_clock_callback_result ssx3_sound_player_delayed_cue(void *target,struct ssx3_sound_clock_entry *entry)
{return delayed_cue(target,entry,0);}
struct ssx3_sound_clock_callback_result ssx3_sound_player_pitched_cue(void *target,struct ssx3_sound_clock_entry *entry)
{return delayed_cue(target,entry,1);}
int ssx3_sound_player_meter_schedule(struct ssx3_native_sound_context *sound,unsigned player,int *consumed)
{
 if(!sound||!consumed||player>=2)return EINVAL;*consumed=0;
 if(!sound->process||!sound->process->callbacks)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring||sound->process->closing)return EBUSY;
 int e=delayed_context_admit(sound);if(e)return e;
 uint16_t pitch=sound->player_metric_pitch[player];
 const int32_t payload[4]={0,101,127,pitch};int32_t slot=-1;
 int attempted=0;
 e=ssx3_sound_clock_schedule_attempt(&sound->inherited.clock,150,ssx3_sound_player_pitched_cue,sound,&sound->settings.values[9].effective,payload,&slot,&attempted);
 if(attempted){sound->player_metric_pitch[player]=(uint16_t)(pitch+0x100u);*consumed=1;}
 return e;
}
/* 1148F9 / 102B00: the slot can genuinely be exhausted (-1). The
 * same FF810 callback and setting-9 pointer are shared with other producers. */
int ssx3_sound_race_clock_cue(struct ssx3_native_sound_context *sound,int *consumed)
{
 if(!sound||!consumed)return EINVAL;*consumed=0;
 if(!sound->process||!sound->process->callbacks||!sound->inherited.clock.actor)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring||sound->process->closing)return EBUSY;
 int e=delayed_context_admit(sound);if(e)return e;
 const int32_t payload[4]={0,0x4e,127,0};int32_t slot=-1;
 e=ssx3_sound_clock_schedule(&sound->inherited.clock,450,ssx3_sound_player_delayed_cue,sound,
  &sound->settings.values[9].effective,payload,&slot);
 if(!e||slot>=0)*consumed=1;
 return e;
}
int ssx3_sound_player_peer_deferred(struct ssx3_native_sound_context *sound,const struct ssx3_player *p)
{
 if(!p)return EINVAL;
 if(!p->view_icon_class||!p->animation_events_enabled)return 0;
 if(!sound||!sound->process||!sound->process->callbacks)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 const int32_t payload[4]={0,0x72,0x7f,0};int32_t index=-1;
 int e=delayed_context_admit(sound);if(e)return e;
 return ssx3_sound_clock_schedule(&sound->inherited.clock,250,ssx3_sound_player_delayed_cue,sound,
  &sound->settings.values[9].effective,payload,&index);
}
/*113CA0's remainder wrap drives the actual 77 cue; 18E020's result means
 *the existing handle is absent, so only a live one is stopped first.*/
int ssx3_sound_player_metric_chain(struct ssx3_native_sound_context *sound,const struct ssx3_player *p,int32_t value)
{
 int enabled=0,e=admit(sound,p,&enabled);if(e||!enabled)return e;
 int32_t remainder=value%100;
 if(remainder<sound->metric_chain_remainder){
  struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;if(!pool||!pool->actor)return ENODATA;
  e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
  int live=sound->metric_chain_handle>=0&&ssx3_audio_voice_pool_lookup(pool,(uint32_t)sound->metric_chain_handle)!=NULL;
  int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(unlock)return unlock;
  if(live){struct ssx3_sound_monitor_outcome outcome={0};
   e=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,sound->metric_chain_handle,0.0f,&outcome);if(e)return e;}
  int32_t handle=-1;int monitor_owned=0;e=start(sound,&sound->player_special,77,9,&handle,&monitor_owned,0,-1);if(e)return e;
  sound->metric_chain_handle=handle;
 }
 sound->metric_chain_remainder=remainder;return 0;
}
/*114010 and1140A0 share Sound+5BA4. The stop allows a genuine NULL Player
 *and deliberately has no extra Replay gate.*/
int ssx3_sound_player_metric_special_end(struct ssx3_native_sound_context *sound,const struct ssx3_player *p)
{
 if(!sound||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(p&&(!p->view_icon_class||!p->animation_events_enabled))return 0;
 if(sound->metric_special_handle==-1)return 0;
 struct ssx3_sound_monitor_outcome outcome={0};int e=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,sound->metric_special_handle,0.0f,&outcome);
 if(!e||outcome.backend_completed)sound->metric_special_handle=-1;return e;
}
int ssx3_sound_player_metric_special_begin(struct ssx3_native_sound_context *sound,const struct ssx3_player *p)
{
 int enabled=0,e=admit(sound,p,&enabled);if(e||!enabled)return e;
 if(sound->metric_special_handle!=-1){e=ssx3_sound_player_metric_special_end(sound,p);if(e)return e;}
 int32_t handle=-1;int monitor_owned=0;e=start(sound,&sound->player_special,102,9,&handle,&monitor_owned,0,-1);
 if(!e)sound->metric_special_handle=handle;return e;
}
/*113810: original delayed cue, selected-rider speech and cancellation of
 *10FAC0 precede the new Player-payload clock entry. 110350 cancels it before
 *Player retirement; the actual callback itself is the original return-one.*/
int ssx3_sound_player_metric_unlocked(struct ssx3_native_sound_context *sound,struct ssx3_player *p)
{
 int enabled=0,e=admit(sound,p,&enabled);if(e||!enabled)return e;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)return 0;
 e=delayed_context_admit(sound);if(e)return e;
 const int32_t cue[4]={0,107,127,0};int32_t slot=-1;
 e=ssx3_sound_clock_schedule(&sound->inherited.clock,400,ssx3_sound_player_delayed_cue,sound,&sound->settings.values[9].effective,cue,&slot);if(e)return e;
 int32_t argument=p->effect_mode_360==10?16:p->effect_mode_360<5?4:8;
 e=ssx3_player_metric_special_speech(sound,p,argument);if(e)return e;
 int completed=0;e=ssx3_sound_clock_cancel_callback_attempt(&sound->inherited.clock,ssx3_sound_player_clock_callback,sound,&completed);
 if(e||!completed)return e?e:EBUSY;
 if(!sound->player_special.count){const int32_t payload[4]={0,0,0,0};
  e=ssx3_sound_clock_schedule(&sound->inherited.clock,3000,ssx3_sound_player_clock_callback,sound,p,payload,&slot);}
 return e;
}

/* 113940: 10B250's gate in admit excludes Replay states 1..9, so its
 * EE440 call returns false on every admitted state without timeline reads. */
int ssx3_sound_player_metric_state_cue(struct ssx3_native_sound_context *sound,const struct ssx3_player *p)
{
 int enabled=0,e=admit(sound,p,&enabled);if(e||!enabled)return e;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process||!process->gameplay||!process->gameplay->replay)return ENODATA;
 struct ssx3_native_gameplay_state *game=process->gameplay;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 int play=order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED;
 if(process->camera.frame_flags&1u)play=0;
 else {
  /* Real EE440 on the states that survive 10B250. */
  int32_t state=game->replay->state;
  if(state!=0&&state<10)return ENOTSUP;
 }
 /* FD430 +204 is unconditional even when the cue condition declined. */
 if(!game->state_service.initialized)return ENODATA;
 if(game->state_service.entry_incomplete||game->state_service.hud_closing)return EBUSY;
 if(game->state_service.current!=4||!play)return 0;
 int32_t handle=-1;int owned=0;
 return start(sound,&sound->player_special,105,9,&handle,&owned,1,-1);
}

/* 1145B0(3): this synchronous Source call shares FF870's real monitor and
 * audio-event ownership.  A partial event retains the existing Sound-owned
 * launch carrier; accepted monitors are retired by the inherited monitor
 * owner, just as other one-shot cues are. */
int ssx3_sound_state3_begin_cue(struct ssx3_native_sound_context *sound,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;
 if(!sound||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(sound->countdown_cue_failed||sound->player_special.launch_active)return EBUSY;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process)return ENODEV;
 if(process->gameplay){
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  int error=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);
  if(error)return error;(void)views;
  if(state&&*state!=0&&*state<10){*consumed=1;return 0;}
 }
 int32_t handle=-1;int monitor_owned=0;
 int error=start(sound,&sound->player_special,78,5,&handle,&monitor_owned,0,-1);
 if(error){sound->countdown_cue_failed=sound->player_special.launch_active!=0;return error;}
 *consumed=1;
 struct ssx3_sound_sequence *sequence=sound->music.current_sequence;
 int32_t value=sound->music.playlist_enabled&&sequence?sequence->last_value:-1;
 if(sound->countdown_music_enabled&&(value==201||value==1||value==2||value==3)){
  int native_error=0;
  if(!ssx3_frontend_sequence_fade(sequence,2.0f,&native_error))return native_error?native_error:EIO;
 }
 return 0;
}
/* Native fatal cleanup of a partially accepted FF870 operation.  It does
 * not stop a successfully accepted one-shot or reset the shared +55BC. */
int ssx3_sound_state3_begin_cue_cancel_continue(struct ssx3_native_sound_context *sound,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!sound||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(!sound->countdown_cue_failed){out->completed=1;return 0;}
 int e=abort_launch_continue(sound,&sound->player_special,out);if(out->completed)sound->countdown_cue_failed=0;return e;
}
int ssx3_sound_state3_begin_cue_cancel(struct ssx3_native_sound_context *sound,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_state3_begin_cue_cancel_continue(sound,&out);
 *completed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}

int ssx3_sound_startgate_cue(struct ssx3_native_sound_context *sound,int instrument,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;
 if(instrument!=98&&instrument!=94)return EINVAL;
 if(!sound||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(sound->countdown_cue_failed||sound->player_special.launch_active)return EBUSY;
 int32_t handle=-1;int monitor_owned=0;
 int e=start(sound,&sound->player_special,instrument,instrument==98?5:9,&handle,&monitor_owned,instrument==94,-1);
 if(e){sound->countdown_cue_failed=sound->player_special.launch_active!=0;return e;}
 *consumed=1;return 0;
}

int ssx3_sound_countdown_cue_owned_continue(struct ssx3_native_sound_context *sound,int32_t seconds,const void *caller,int *consumed,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!consumed||!retained||!out||!caller)return EINVAL;*consumed=0;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};
 if(seconds==3)return ssx3_sound_state3_begin_cue(sound,consumed);
 if(!sound||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(sound->countdown_cue_failed||sound->player_special.launch_active)return EBUSY;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();if(!process)return ENODEV;
 if(process->gameplay){const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  int e=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(e)return e;(void)views;
  if(state&&*state!=0&&*state<10){*consumed=1;return 0;}}
 int32_t handle=-1;int monitor_owned=0;
 int e=start(sound,&sound->player_special,78,5,&handle,&monitor_owned,0,-1);
 if(e){sound->countdown_cue_failed=sound->player_special.launch_active!=0;return e;}
 *consumed=1;
 if(seconds==1&&sound->countdown_music_enabled){
  struct ssx3_sound_sequence *sequence=sound->music.current_sequence;
  int32_t value=sound->music.playlist_enabled&&sequence?sequence->last_value:-1;
  if(!sound->music.playlist_enabled||value==201||value==1||value==2||value==3){
   int error=ssx3_sound_countdown_music_one_owned_continue(sound,caller,retained,out);
   if(error)return error;if(!out->completed)return EBUSY;
  }
 }
 return 0;
}

int ssx3_sound_countdown_cue(struct ssx3_native_sound_context *sound,int32_t seconds,int *consumed)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};return ssx3_sound_countdown_cue_owned_continue(sound,seconds,sound,consumed,&retained,&out);}

/* CBE60 -> 114A00(NULL,4): own the actual bank0/116 launch and retain
 * only an uncommitted wait for the shared Player-Sound launch owner. */
int ssx3_sound_challenge_prompt(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *owner)
{
 if(!s||!owner||!s->process||!s->process->callbacks||!s->settings.actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->process->published!=s||s->source_stopped||s->process->retiring)return EBUSY;
 if(s->challenge_prompt.stage&&s->challenge_prompt.owner!=owner)return EBUSY;
 if(s->challenge_prompt.aborting)return ECANCELED;
 if(s->challenge_prompt.error)return s->challenge_prompt.error;
 if(!s->challenge_prompt.stage){s->challenge_prompt.owner=owner;s->challenge_prompt.stage=1;}
 if(s->player_special.launch_active)return EBUSY;int32_t handle=-1;int owned=0;
 int e=start(s,&s->player_special,116,9,&handle,&owned,0,-1);
 if(s->player_special.launch_active)s->challenge_prompt.launch_claimed=1;
 if(e){if(s->challenge_prompt.launch_claimed||e!=EBUSY)s->challenge_prompt.error=e;return e;}
 memset(&s->challenge_prompt,0,sizeof s->challenge_prompt);return 0;
}
int ssx3_sound_challenge_prompt_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *owner,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s||!owner)return EINVAL;
 if(!s->challenge_prompt.stage||s->challenge_prompt.owner!=owner){out->completed=1;return 0;}
 if(!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(!s->challenge_prompt.aborting){s->challenge_prompt.aborting=1;s->challenge_prompt.cancel.operation_error=s->challenge_prompt.error;}
 *out=s->challenge_prompt.cancel;
 if(s->challenge_prompt.launch_claimed){struct ssx3_sound_cancel_outcome child={0};int e=abort_launch_continue(s,&s->player_special,&child);
  if(child.operation_error&&!s->challenge_prompt.cancel.operation_error)s->challenge_prompt.cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!s->challenge_prompt.cancel.cleanup_error)s->challenge_prompt.cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=s->challenge_prompt.cancel;return e?e:EBUSY;}
 }
 *out=s->challenge_prompt.cancel;out->completed=1;memset(&s->challenge_prompt,0,sizeof s->challenge_prompt);return out->cleanup_error;
}
int ssx3_sound_challenge_prompt_abort(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *owner,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_challenge_prompt_abort_continue(s,owner,&out);
 *done=(int)out.completed;return out.operation_error?out.operation_error:e;
}
/* 114BA0/114D60 retain completed effects in Sound; the caller owns the
 * original operation until it succeeds or is explicitly retired. */
static int challenge_context(struct ssx3_native_sound_context *s,struct ssx3_native_gameplay_state **out)
{
 if(!s||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->process->published!=s||s->source_stopped||s->process->retiring)return EBUSY;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
 if(!p||!p->gameplay||!p->gameplay->players||!p->gameplay->replay)return ENODATA;*out=p->gameplay;return 0;
}
static int challenge_select(struct ssx3_native_sound_context *s,int32_t selection,int *committed)
{
 *committed=0;if(!s->music.current_sequence){*committed=1;return 0;}int native=0,done=0;int32_t result=0;
 int ok=ssx3_frontend_sequence_select_attempt(s->music.current_sequence,selection,0,&result,&done,&native);*committed=done;
 if(!ok)return native?native:EIO;return done?0:EBUSY;
}
int ssx3_sound_challenge_begin(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *owner,int32_t id)
{
 if(s&&s->challenge_sound.abort_stage)return EBUSY;
 struct ssx3_native_gameplay_state *g;int e=challenge_context(s,&g);if(e)return e;
 if(!owner)return EINVAL;if(s->challenge_sound.stage&&(s->challenge_sound.kind!=1||s->challenge_sound.owner!=owner))return EBUSY;
 if(s->challenge_sound.error)return s->challenge_sound.error;
 if(!s->challenge_sound.stage){if(g->players->sound_start_borrowers==UINT_MAX)return EOVERFLOW;
  ++g->players->sound_start_borrowers;s->challenge_sound.manager=g->players;
  s->challenge_sound.kind=1;s->challenge_sound.owner=owner;s->challenge_sound.id=id;s->challenge_sound.stage=12;}
 else if(s->challenge_sound.id!=id)return EBUSY;
 if(s->challenge_sound.stage==12){int ready=0;e=ssx3_sound_gameplay_events_challenge_ready(s,&ready);if(e)goto fail;if(!ready)return EBUSY;
  s->challenge_music_flag=0;s->challenge_sound.stage=1;}
 if(s->challenge_sound.stage==1){struct ssx3_player *selected=NULL;
  e=ssx3_sound_select_player(g->players,g->replay->state,-1,&selected);if(e)goto fail;if(!selected){e=ENODATA;goto fail;}
  s->challenge_sound.player=selected;s->challenge_sound.stage=2;}
 struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)goto fail;
 if(s->challenge_sound.stage==2){e=ssx3_sound_player_loop_end(s,s->challenge_sound.player,&reset,0);if(e)goto fail;s->challenge_sound.stage=3;}
 if(s->challenge_sound.stage==3){e=ssx3_sound_player_loop_end(s,s->challenge_sound.player,&reset,1);if(e)goto fail;s->challenge_sound.stage=4;}
 if(s->challenge_sound.stage==4){e=ssx3_sound_player_metric_special_end(s,NULL);if(e)goto fail;s->challenge_sound.stage=5;}
 if(s->challenge_sound.stage==5){struct ssx3_sound_sequence *q=s->music.current_sequence;int mode=s->settings.output_mode;
  if(q&&q->flag_4c&&(mode==0||mode==1||mode==3)){int committed=0;e=challenge_select(s,8,&committed);if(e){if(committed)s->challenge_sound.error=e;goto fail;}}
  if(q)q->flag_4c=0; /* 104B20 even when no selection was emitted. */
  s->challenge_sound.stage=6;}
 if(s->challenge_sound.stage==6){int mode=s->settings.output_mode;struct ssx3_sound_sequence *q=s->music.current_sequence;
  if(mode!=2){int value=q&&s->music.playlist_enabled?q->last_value:-1;
   if(value!=1&&value!=2&&value!=3){
    int present=0;e=ssx3_game_services_kind_access(s->process->services,10,&present);if(e)goto fail;if(!present){e=ENODATA;goto fail;}
    const struct ssx3_frontend_map_catalog *catalog=&g->process->game_mode.map_catalog;int row=-1;
    for(int i=0;i<88;i++)if(catalog->descriptor_ids[i]==id){row=i;break;}
    int type=row<0?0:catalog->descriptor_sound_kind[row];s->challenge_sequence_kind=type;
    if(q){int native=0;if(!ssx3_frontend_sequence_transition(q,&native)){e=native?native:EIO;if(q->transition_state==2)s->challenge_sound.error=e;goto fail;}
     if(q->transition_state==2){s->challenge_sound.stage=11;goto challenge_music;}}
    if(q)q->flag_4c=0; /* 104B20 closes this sequence setup scope. */
   }
   else {s->challenge_sound.stage=7;goto challenge_music;}
  }
  s->challenge_sound.stage=10;
 }
challenge_music:
 if(s->challenge_sound.stage==11){int type=s->challenge_sequence_kind,committed=0;
  int selection=type==1?33:type==2?34:type==3?38:-1;
  e=challenge_select(s,selection,&committed);if(e){if(committed)s->challenge_sound.error=e;goto fail;}
  s->challenge_sequence_active=1;if(s->music.current_sequence)s->music.current_sequence->flag_4c=0;s->challenge_sound.stage=10;}
 if(s->challenge_sound.stage==7){int done=0;e=ssx3_sound_gameplay_events_challenge_cancel(s,&done);if(e){if(s->challenge_sound.cancel_phase)s->challenge_sound.error=e;goto fail;}if(!done)return EBUSY;
  s->gameplay_marker_5e4c=18;s->challenge_sound.stage=8;}
 if(s->challenge_sound.stage==8){int done=0;e=ssx3_sound_gameplay_choose_song(s,&s->challenge_sound.choice,&done);if(e)goto fail;if(!done)return EBUSY;s->challenge_sound.stage=9;}
 if(s->challenge_sound.stage==9){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_countdown_music_owned_continue(s,2,0,0,&s->challenge_sound,&retained,&child);
  s->challenge_sound.music_owned=retained;s->challenge_sound.music_pending=child.pending;
  if(child.operation_error&&!s->challenge_sound.error)s->challenge_sound.error=child.operation_error;
  if(child.cleanup_error&&!s->challenge_sound.cancel.cleanup_error)s->challenge_sound.cancel.cleanup_error=child.cleanup_error;
  if(e||!child.completed||s->challenge_sound.error||s->challenge_sound.cancel.cleanup_error){if(e&&!child.pending&&!s->challenge_sound.error&&!s->challenge_sound.cancel.cleanup_error)s->challenge_sound.error=e;return e?e:s->challenge_sound.error?s->challenge_sound.error:s->challenge_sound.cancel.cleanup_error?s->challenge_sound.cancel.cleanup_error:EBUSY;}s->challenge_sound.stage=10;}
 if(s->challenge_sound.stage==10){--s->challenge_sound.manager->sound_start_borrowers;memset(&s->challenge_sound,0,sizeof s->challenge_sound);return 0;}
 return EINVAL;
fail:if(e!=EBUSY)s->challenge_sound.error=e;return e;
}
int ssx3_sound_challenge_complete(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *owner)
{
 if(s&&s->challenge_sound.abort_stage)return EBUSY;
 struct ssx3_native_gameplay_state *g;int e=challenge_context(s,&g);if(e)return e;
 if(!owner)return EINVAL;if(s->challenge_sound.stage&&(s->challenge_sound.kind!=2||s->challenge_sound.owner!=owner))return EBUSY;
 if(s->challenge_sound.error)return s->challenge_sound.error;
 if(!s->challenge_sound.stage){if(g->players->sound_start_borrowers==UINT_MAX)return EOVERFLOW;
  ++g->players->sound_start_borrowers;s->challenge_sound.manager=g->players;s->challenge_sound.kind=2;s->challenge_sound.owner=owner;s->challenge_sound.stage=1;}
 if(s->challenge_sound.stage==1){if(s->challenge_sequence_active){int committed=0;e=challenge_select(s,39,&committed);if(e){if(committed)s->challenge_sound.error=e;goto fail;}
   s->challenge_sequence_kind=0;s->challenge_sequence_active=0;}s->challenge_sound.stage=2;}
 if(s->challenge_sound.stage==2){int32_t handle=-1;int owned=0;
  if(s->player_special.launch_active){e=EBUSY;goto fail;}
  e=start(s,&s->player_special,109,9,&handle,&owned,0,-1);
  if(s->player_special.launch_active)s->challenge_sound.launch_claimed=1;
  if(e){if(s->challenge_sound.launch_claimed)s->challenge_sound.error=e;goto fail;}s->challenge_sound.stage=3;}
 if(s->challenge_sound.stage==3){struct ssx3_player *selected=NULL;
  e=ssx3_sound_select_player(g->players,g->replay->state,-1,&selected);if(e)goto fail;if(!selected){e=ENODATA;goto fail;}
  e=ssx3_player_metric_special_speech_attempt(s,selected,1,&s->challenge_sound.speech_stage);
  if(e){if(s->challenge_sound.speech_stage)s->challenge_sound.error=e;goto fail;}
  --s->challenge_sound.manager->sound_start_borrowers;memset(&s->challenge_sound,0,sizeof s->challenge_sound);return 0;}
 return EINVAL;
fail:if(e!=EBUSY)s->challenge_sound.error=e;return e;
}

int ssx3_sound_challenge_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *owner,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s||!owner)return EINVAL;
 if(!s->challenge_sound.stage||s->challenge_sound.owner!=owner){out->completed=1;return 0;}
 if(!s->process||!s->process->callbacks||!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(!s->challenge_sound.abort_stage){s->challenge_sound.abort_stage=1;s->challenge_sound.cancel.operation_error=s->challenge_sound.error;}
 int e=0,pending_child=0;
 if(s->challenge_sound.abort_stage==1){
  if(s->challenge_sound.music_owned){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_sound_countdown_music_one_owned_abort_continue(s,&s->challenge_sound,&child);
   if(child.operation_error&&!s->challenge_sound.cancel.operation_error)s->challenge_sound.cancel.operation_error=child.operation_error;
   if(child.cleanup_error&&!s->challenge_sound.cancel.cleanup_error)s->challenge_sound.cancel.cleanup_error=child.cleanup_error;
   if(!child.completed){pending_child=child.pending;goto pending;}s->challenge_sound.music_owned=s->challenge_sound.music_pending=0;
  }
  s->challenge_sound.abort_stage=2;
 }
 if(s->challenge_sound.launch_claimed){struct ssx3_sound_cancel_outcome child={0};e=abort_launch_continue(s,&s->player_special,&child);
  if(child.operation_error&&!s->challenge_sound.cancel.operation_error)s->challenge_sound.cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!s->challenge_sound.cancel.cleanup_error)s->challenge_sound.cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){pending_child=child.pending;goto pending;}s->challenge_sound.launch_claimed=0;
 }
 if(!s->challenge_sound.manager||!s->challenge_sound.manager->sound_start_borrowers){e=EINVAL;goto pending;}
 --s->challenge_sound.manager->sound_start_borrowers;*out=s->challenge_sound.cancel;out->completed=1;memset(&s->challenge_sound,0,sizeof s->challenge_sound);return out->cleanup_error;
pending:
 *out=s->challenge_sound.cancel;out->pending=pending_child&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_sound_challenge_abort(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *owner,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_challenge_abort_continue(s,owner,&out);
 *completed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}

int ssx3_sound_challenge_object_cue(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *owner,struct ssx3_grid_object *object,int32_t id)
{
 if(!s||!owner||!object)return EINVAL;if(id==0)return 0;
 if(id==102){
  if(!s->process||!s->process->services)return ENODATA;
  int present=0,error=ssx3_game_services_kind_access(s->process->services,0,&present);if(error)return error;
  struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();if(!process)return ENODATA;
  int32_t course=process->game_mode.selection.course;if(course<0||course>=23)return ERANGE;
  if(process->game_mode.map_catalog.course_id[course]==0)return 0;
 }
 if(id<0)return ENOTSUP;
 int32_t effect_index=id<100?2:id<150?8:id<200?9:4;
 int32_t instrument=id<100?id:id<150?id-100:id<200?id-150:id-200;
 struct ssx3_native_gameplay_state *g;int e=challenge_context(s,&g);if(e)return e;
 if(s->challenge_object_cue.active&&s->challenge_object_cue.owner!=owner)return EBUSY;
 if(s->challenge_object_cue.aborting)return EBUSY;
 if(s->challenge_object_cue.error)return s->challenge_object_cue.error;
 if(s->challenge_object_cue.active)return EBUSY;
 if(s->game_audio.map_effect_handle>=0)return 0;int queued=0;
 e=ssx3_sound_player_queue_contains_object(s,object,0,&queued);if(e||queued)return e;
 if(s->player_special.launch_active)return EBUSY;
 if(!ssx3_grid_object_property_retain(object))return EBUSY;
 s->challenge_object_cue.active=1;s->challenge_object_cue.owner=owner;s->challenge_object_cue.object=object;
 e=ssx3_sound_source_context_enter(s);if(e){ssx3_grid_object_property_release(object);memset(&s->challenge_object_cue,0,sizeof s->challenge_object_cue);return e;}
 struct ssx3_sound_context_attachment *position=&s->challenge_object_cue.position;
 memcpy(position->values,object->draw.lighting_subject.transform+12,sizeof position->values);position->vector=position->values;position->owner=NULL;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;int32_t viewport=0;
 e=ssx3_native_gameplay_sound_view(g,&views,&state);if(!e)e=ssx3_sound_position_viewport(g,views,position->values,&viewport);if(e)goto fail;
 struct ssx3_sound_player_special *op=&s->player_special;struct ssx3_sound_context *c=&s->inherited.context;
 if((size_t)effect_index>=s->inherited.effects.count){e=ENODEV;goto fail;}op->launch_active=1;op->launch_handle=-1;s->challenge_object_cue.launch_claimed=1;
 e=ssx3_sound_context_push(c);if(e)goto fail;int frame=c->depth;op->launch_frame=frame;op->launch_frame_active=1;
 c->base_volume[frame]=127;c->current[frame].layer.volume=127;c->volume_control[frame]=&s->settings.values[5].effective;
 c->position_static[frame]=1;c->attachment[frame]=position;c->viewport[frame]=viewport;c->map_to_max_volume[frame]=80;
 float range=300.0f;memcpy(&c->radius[frame],&range,4);memcpy(&c->vanish[frame],&range,4);
 e=ssx3_sound_context_scale_volume(c,*c->volume_control[frame]);if(e)goto fail;
 struct ssx3_script_sound_effect *effect=&s->inherited.effects.states[effect_index];int32_t bank=effect->state==1?effect->bank_slot:-1;
 struct ssx3_audio_event_result r=ssx3_audio_event_start_owned(&s->process->device.banks,s->process->device.tick.pool,
  &s->process->device.notifications,&s->process->device.random,(int16_t)bank,(size_t)instrument,&c->current[frame],&op->launch_retained);
 op->launch_started=1;op->launch_handle=r.game_result;s->challenge_object_cue.handle=r.game_result;
 e=r.native_error?r.native_error:r.partial?EIO:0;if(e)goto fail;
 if(r.game_result>=0||!c->close_on_end[frame]){e=ssx3_sound_monitor_open_effect(&s->inherited,r.game_result,-1,instrument,127,&op->launch_monitor);
  if(op->launch_monitor)op->launch_monitor->bank_slot=bank;if(e)goto fail;}
 e=ssx3_sound_context_pop(c);if(e)goto fail;op->launch_frame_active=op->launch_active=op->launch_started=0;op->launch_monitor=NULL;
 s->challenge_object_cue.launch_claimed=0;s->challenge_object_cue.launched=1;e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)goto fail;
 uint32_t ticks=s->inherited.clock.ticks+50u;int32_t deadline;memcpy(&deadline,&ticks,4);
 e=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(e)goto fail;
 e=ssx3_sound_player_queue_add_object(s,object,r.game_result,deadline,0,0);if(e)goto fail;
 ssx3_grid_object_property_release(object);memset(&s->challenge_object_cue,0,sizeof s->challenge_object_cue);return ssx3_native_audio_actor_unlock(s->inherited.clock.actor);
fail:s->challenge_object_cue.error=e;{int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);return e?e:unlock;}
}
int ssx3_sound_challenge_object_cue_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *owner,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s||!owner)return EINVAL;
 if(!s->challenge_object_cue.active||s->challenge_object_cue.owner!=owner){out->completed=1;return 0;}
 if(!s->process||!s->process->callbacks||!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(!s->challenge_object_cue.aborting){s->challenge_object_cue.aborting=1;s->challenge_object_cue.cancel.operation_error=s->challenge_object_cue.error;}
 if(s->challenge_object_cue.launch_claimed){struct ssx3_sound_cancel_outcome child={0};int e=abort_launch_continue(s,&s->player_special,&child);
  if(child.operation_error&&!s->challenge_object_cue.cancel.operation_error)s->challenge_object_cue.cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!s->challenge_object_cue.cancel.cleanup_error)s->challenge_object_cue.cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=s->challenge_object_cue.cancel;if(!out->operation_error&&!out->cleanup_error)out->pending=child.pending;return e?e:EBUSY;}s->challenge_object_cue.launch_claimed=0;
 }
 if(s->challenge_object_cue.object)ssx3_grid_object_property_release(s->challenge_object_cue.object);
 *out=s->challenge_object_cue.cancel;out->completed=1;memset(&s->challenge_object_cue,0,sizeof s->challenge_object_cue);return out->cleanup_error;
}
int ssx3_sound_challenge_object_cue_abort(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *owner,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_challenge_object_cue_abort_continue(s,owner,&out);
 *done=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
