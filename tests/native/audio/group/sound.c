#include "sound.h"
#include "audio/device/buffers.h"
#include "audio/device/engine.h"
#include "audio/device/output_owner.h"
#include "audio/streams/stream_registry.h"
#include "audio/mixer/voice_pool.h"
#include "services/io/file_channel.h"
#include "audio/music/voice.h"
#include "player/animation/sound.h"
#include "physics/control/human.h"
#include "services/process/process_callbacks.h"
#include "audio/sequence/sound_midi_tick.h"
#include "audio/gameplay/sound_player_stop.h"
#include "audio/process/sound_process.h"
#include "audio/speech/player_entity.h"
#include "audio/speech/selection.h"
#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

int ssx3_test_group_ring_nonzero(struct ssx3_sound_device *device,int *nonzero)
{
 ssx3_native_audio_voice_status status={0};
 int error=ssx3_native_audio_voice_status_get(ssx3_audio_output_owner_voice(device->output),&status);
 if(error)return error;
 int16_t pcm[2400*6];if(status.source.size!=sizeof pcm)return EINVAL;
 ssx3_native_audio_backing backing=ssx3_audio_buffers_backing(device->buffers);
 void *loan=NULL,*operation=NULL;size_t actual=0;
 error=backing.retain(backing.owner,status.source,&loan);
 if(!error)error=backing.begin(backing.owner,&operation);
 if(!error)error=backing.read(backing.owner,operation,loan,0,pcm,sizeof pcm,&actual);
 if(operation)backing.end(backing.owner,operation);
 if(loan){int e=backing.release(backing.owner,loan);if(!error)error=e;}
 if(error)return error;if(actual!=sizeof pcm)return EIO;
 for(size_t i=0;i<sizeof pcm/sizeof pcm[0];i++)if(pcm[i]){*nonzero=1;break;}
 return 0;
}
int ssx3_test_group_stop_nonspatial(struct ssx3_native_sound_context *sound,int32_t *handle)
{
 if(*handle<0)return 0;
 struct ssx3_sound_group_monitor_binding binding;
 int error=ssx3_sound_midi_monitor_binding(&sound->events.midi_tick,&binding);if(error)return error;
 struct ssx3_audio_channel_actor *actor=sound->events.midi_tick.ticks->actor;
 error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 int32_t game=0;error=binding.ops->stop_locked(binding.receiver,*handle,&game);
 if(!error)*handle=-1;
 int unlock=ssx3_native_audio_actor_unlock(actor);return error?error:unlock;
}
int ssx3_test_group_wait_effect_retired(struct ssx3_native_sound_context *sound,int32_t handle)
{
 struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;
 for(unsigned i=0;i<5000;i++){
  int error=atomic_load(&sound->process->device.tick.error);if(error)return error;
  error=ssx3_native_audio_actor_lock(pool->actor);if(error)return error;
  int retired=ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle)==NULL;
  error=ssx3_native_audio_actor_unlock(pool->actor);if(error)return error;if(retired)return 0;
  struct timespec delay={0,1000000};if(nanosleep(&delay,NULL))return errno;
 }
 return ETIMEDOUT;
}
/* A standalone real event uses the cluster's actual bank/instrument; it does
 * not take ownership of, or change, the cluster's monitor cell. */
int ssx3_test_group_check_effect_range(struct ssx3_native_sound_context *sound,int32_t bank,int32_t instrument)
{
 struct ssx3_sound_inherited *inherited=&sound->inherited;
 struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;
 struct ssx3_sound_bank_monitor *monitor=NULL,*first_cell=NULL;
 struct ssx3_audio_event_retained partial={0};int32_t unmonitored=-1;
 int error=0,frame=inherited->context.depth;float limit=1.0f;
 if(frame<0||frame>=4)return EINVAL;
 for(unsigned pass=0;pass<2;pass++){
  struct ssx3_audio_event_request request=inherited->context.current[frame];
  request.layer.volume=0;
  struct ssx3_audio_event_result started=ssx3_audio_event_start_owned(inherited->effects.banks,pool,
   inherited->effects.notifications,&sound->process->device.random,(int16_t)bank,(size_t)instrument,&request,&partial);
  unmonitored=started.game_result;
  if(started.native_error||started.partial||unmonitored<0){error=started.native_error?started.native_error:ENODATA;goto cleanup;}
  error=ssx3_sound_monitor_open_effect(inherited,unmonitored,bank,instrument,100,&monitor);
  if(error||!monitor){if(!error)error=ENOSPC;goto cleanup;}
  unmonitored=-1;
  if(!pass)first_cell=monitor;else if(monitor!=first_cell){error=EIO;goto cleanup;}
  monitor->close_on_end=0;monitor->external_volume=0;memcpy(&monitor->vanish,&limit,sizeof limit);
  if(!pass){
   int32_t old=monitor->handle;int in_range=0;
   error=ssx3_sound_monitor_update_range(inherited,monitor,2.0f,&in_range);
   if(error||in_range||monitor->enabled||!monitor->notification_state){if(!error)error=EIO;goto cleanup;}
   error=ssx3_test_group_wait_effect_retired(sound,old);if(error)goto cleanup;
   error=ssx3_sound_monitor_update_range(inherited,monitor,0.0f,&in_range);
   if(error||!in_range||monitor->handle<0||monitor->handle==old){if(!error)error=EIO;goto cleanup;}
   error=ssx3_native_audio_actor_lock(pool->actor);if(error)goto cleanup;
   int live=ssx3_audio_voice_pool_lookup(pool,(uint32_t)monitor->handle)!=NULL;
   error=ssx3_native_audio_actor_unlock(pool->actor);if(error)goto cleanup;
   if(!live){error=EIO;goto cleanup;}
  }
  int32_t last=monitor->handle;struct ssx3_sound_monitor_outcome outcome={0};
  error=ssx3_sound_monitor_reset(inherited,monitor,&outcome);
  if(error||!outcome.backend_completed){if(!error)error=EIO;goto cleanup;}
  monitor=NULL;error=ssx3_test_group_wait_effect_retired(sound,last);if(error)goto cleanup;
 }
 fprintf(stderr,"GROUP_EFFECT_SPATIAL_RANGE_PASS scalar_distance real_bank_instrument stop_tick_retire_restart_monitor_reset_reuse\n");
 return 0;
cleanup:
 if(partial.count){int completed=0;int e=ssx3_audio_event_retained_abort(pool,&partial,&completed);if(!error)error=e?e:completed?0:EBUSY;}
 if(monitor&&monitor->mode==1){struct ssx3_sound_monitor_outcome outcome={0};int e=ssx3_sound_monitor_reset(inherited,monitor,&outcome);if(!error)error=e;}
 if(unmonitored>=0){int e=ssx3_native_audio_actor_lock(pool->actor);if(!e){
   struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)unmonitored);
   if(voice)e=ssx3_audio_voice_pool_release_locked(pool,voice);
   int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(!e)e=unlock;
  }if(!error)error=e;}
 return error?error:EIO;
}
/* Wait for the actual audio tick to retire a faded MIDI player. */
int ssx3_test_group_wait_midi_retired(struct ssx3_native_sound_context *sound,int32_t handle)
{
 struct ssx3_audio_channel_actor *actor=sound->events.midi_tick.ticks->actor;
 for(unsigned i=0;i<5000;i++){
  int error=atomic_load(&sound->process->device.tick.error);if(error)return error;
  error=ssx3_native_audio_actor_lock(actor);if(error)return error;
  struct ssx3_sound_midi_player *p=&sound->events.midi_tick.players[(unsigned)handle&15u];
  int retired=p->handle!=handle||p->state==2;
  error=ssx3_native_audio_actor_unlock(actor);if(error)return error;if(retired)return 0;
  struct timespec delay={0,1000000};if(nanosleep(&delay,NULL))return errno;
 }
 return ETIMEDOUT;
}
/* Check the native voice service using real loaded bank bytes and the
 * preceding menu's real mapping. Do not enqueue an event or force the game's
 * chance/selection decision. This is not full Human/camera acceptance. */
int ssx3_test_group_speech_loan(struct ssx3_native_sound_context *sound,
 struct ssx3_player_human *human,struct ssx3_native_speech_entity *entity)
{
 struct ssx3_native_sound_process *process=sound->process;
 int error=0;const char *speech_stage="Sound context admission";
 #define SPEECH_LOAN_FAILURE(code) do {int report_error=(code); \
  fprintf(stderr,"PLAYER_SPEECH_LOAN_STOP stage=%s error=%d sound_ops=%u depth=%d source_phase=%u schedule_busy=%u selected0=%08x selected1=%08x\n", \
   speech_stage,report_error,process->script_operations,sound->inherited.context.depth,sound->source_update_phase, \
   process->speech_schedule.busy,process->speech_schedule.previous_event[0],process->speech_schedule.previous_event[1]); \
  for(unsigned report_i=0;report_i<10;report_i++){const struct ssx3_sound_speech_mapping *report_m=&sound->speech.timers[report_i]; \
   if(report_m->active)fprintf(stderr,"PLAYER_SPEECH_LOAN_MAPPING slot=%u voice=%d event=%04x category=%d remaining=%d entity=%d\n", \
    report_i,report_m->voice,(unsigned)report_m->event,report_m->category,report_m->remaining,report_m->entity!=NULL);} \
  for(unsigned report_i=0;report_i<16;report_i++){const struct ssx3_speech_pending_event *report_p=&process->speech_schedule.pending[report_i]; \
   if(report_p->active)fprintf(stderr,"PLAYER_SPEECH_LOAN_PENDING slot=%u event=%08x category=%u\n", \
    report_i,report_p->request.event_id,report_p->category);} \
  return report_error;}while(0)
 /* A genuinely full nested Sound context declines the launch after the
  * operation has acquired its Player loan. Abort must consume that actual
  * prefix and restore admission, without a fake voice or injected failure. */
 struct ssx3_sound_context *context=&sound->inherited.context;
 int32_t depth=context->depth;
 while(context->depth<3){error=ssx3_sound_context_push(context);if(error)SPEECH_LOAN_FAILURE(error);}
 speech_stage="full Sound context effect launch";
 struct ssx3_player_animation_sound_operation launch={0};int32_t ignored=-1;
 error=ssx3_player_position_sound_start(sound,&human->player,entity,0,81,127,
  &sound->settings.values[5].effective,NULL,&launch,&ignored);
 if(error!=EINVAL||!launch.active||!process->script_operations)SPEECH_LOAN_FAILURE(EIO);
 speech_stage="full Sound context launch abort";
 int launch_consumed=0;error=ssx3_player_animation_sound_abort(&launch,&launch_consumed);
 if(error!=EINVAL||!launch_consumed||launch.active||process->script_operations)SPEECH_LOAN_FAILURE(EIO);
 while(context->depth>depth){error=ssx3_sound_context_pop(context);if(error)SPEECH_LOAN_FAILURE(error);}
 speech_stage="existing voice record and mapping";
 struct ssx3_speech_play_request request={0};int have_record=0;
 for(size_t i=0;i<process->speech_banks.count&&!have_record;i++){
  const struct ssx3_speech_bank *bank=process->speech_banks.slots[i];if(!bank)continue;
  for(unsigned j=0;j<bank->record_count;j++){
   const struct ssx3_speech_bank_record *record=ssx3_speech_bank_record(bank,j);
   if(!record||!record->length)continue;
   request.bank_slot=bank->slot;request.offset=record->start;request.length=record->length;
   request.bank_variant=bank->variant;request.record=(uint8_t)j;have_record=1;break;
  }
 }
 if(!have_record){fprintf(stderr,"Player speech check: no decoded record in %zu bank slots\n",process->speech_banks.count);return ENODATA;}
 int32_t category=0,parameter=0;int found=0;
 for(unsigned i=0;i<10;i++){
  const struct ssx3_sound_speech_mapping *mapping=&sound->speech.timers[i];
  if(mapping->active&&mapping->voice==0&&mapping->event==0x20bc){
   if(mapping->entity||mapping->completion)return EBUSY;
   category=mapping->category;parameter=mapping->parameter;found=1;break;
  }
 }
 if(!found){fprintf(stderr,"Player speech check: original20BC mapping already retired\n");return ENODATA;}
 int completed=0;error=ssx3_sound_speech_clear_mapping(&sound->speech,0,0x20bc,&completed);
 if(error||!completed)SPEECH_LOAN_FAILURE(error?error:EBUSY);
 int accepted=0;error=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,0x20bc,
  entity,category,parameter,NULL,1,&accepted);
 if(error||!accepted)SPEECH_LOAN_FAILURE(error?error:ENOSPC);
 request.event_id=UINT32_C(0x010020bc); /* Existing menu mapping, not a new scheduled event. */
 speech_stage="existing 20BC voice launch";
 int32_t track=-1;error=ssx3_sound_speech_play_initial(&sound->speech,&request,&track);
 if(error)SPEECH_LOAN_FAILURE(error);if(track<0){fprintf(stderr,"Player speech check: voice declined real bank%d record%u offset%u\n",request.bank_slot,request.record,request.offset);return ENODATA;}
 speech_stage="20BC monitor and entity loan";
 size_t loans=0;error=ssx3_speech_player_entity_outstanding(entity,&loans);
 if(error||loans<2)SPEECH_LOAN_FAILURE(error?error:EIO); /* Mapping and real monitor. */
 struct ssx3_sound_bank_monitor *monitor=NULL;
 /*The same real Player now also owns a Rider effect-position monitor.
  * Select this actual speech stream by its mode AND returned track, not the
  * first position attachment shared by both legitimate Sound consumers. */
 for(unsigned i=0;i<64;i++)if(sound->inherited.monitors[i].mode==3&&sound->inherited.monitors[i].handle==track&&
    sound->inherited.monitors[i].attachment==&entity->position){
  monitor=&sound->inherited.monitors[i];break;
 }
  if(!monitor||monitor->mode!=3||entity->position.vector!=human->player.motion.position)SPEECH_LOAN_FAILURE(EIO);
  /* Queue admission alone does not exercise codec4. Let the actual device
   * thread consume this real record while Source services its real file I/O.
   * Positional launch volume remains source-muted; do not invent a listener
   * update, stop, elapsed sample or stream completion to make audio pass. */
   speech_stage="20BC actual playback";
   int progressed=0;
   for(unsigned i=0;i<4000;i++){
    int native=0;if(!ssx3_native_file_pump_actor(sound->files,&native))SPEECH_LOAN_FAILURE(native?native:EIO);
    /* The actual scheduler advances tick; Source must dispatch its registered
     * stream callback too. File pumping alone cannot parse/start a stream. */
    ssx3_process_callbacks_dispatch(process->callbacks,0);
    error=atomic_load(&process->callbacks->error);if(error)SPEECH_LOAN_FAILURE(error);
   error=atomic_load(&process->device.tick.error);if(error)SPEECH_LOAN_FAILURE(error);
   struct ssx3_audio_track_query_result status={0};
   error=ssx3_sound_stream_track_query(monitor->stream,track,&status);if(error)SPEECH_LOAN_FAILURE(error);
   if(status.state==2&&status.elapsed_ms>0)progressed=1;
   if(status.state==3){if(!progressed)SPEECH_LOAN_FAILURE(EIO);break;}
   if(i==3999)SPEECH_LOAN_FAILURE(ETIMEDOUT);
   struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
  }
 /*Consume the real20B8 queued by balance through the actual speech
  * selector and playback callback. Do not choose its bank/record ourselves. */
 speech_stage="20B8 actual selection";
 int warning_selected=0,warning_category=-1;
 for(unsigned i=0;i<10;i++)if(sound->speech.timers[i].active&&sound->speech.timers[i].event==0x20b8&&
    sound->speech.timers[i].entity==entity)warning_category=sound->speech.timers[i].category;
 /* 11B950 observes voice readiness before prefetch and playback. Drive the
  * real Source Speech component once per observed scheduler tick, with real file
  * and stream callbacks between frames. This lets an earlier 20C2 request
  * use its actual voice and progress before another request is admitted. */
 uint32_t warning_tick=atomic_load(&process->callbacks->elapsed_ticks);
 for(unsigned wait=0;wait<10000;wait++){
  int pending=0;
  for(unsigned i=0;i<16;i++)if(process->speech_schedule.pending[i].active&&
      (process->speech_schedule.pending[i].request.event_id&0xffffu)==0x20b8u)pending=1;
  if((process->speech_schedule.previous_event[0]&0xffffu)==0x20b8u){warning_selected=1;break;}
  if(!pending&&!process->speech_schedule.dispatch.selected_count)break;
  int native=0;speech_stage="20B8 selection file pump";
  if(!ssx3_native_file_pump_actor(sound->files,&native))SPEECH_LOAN_FAILURE(native?native:EIO);
  speech_stage="20B8 selection callback dispatch";
  ssx3_process_callbacks_dispatch(process->callbacks,0);
  error=atomic_load(&process->callbacks->error);if(error)SPEECH_LOAN_FAILURE(error);
  speech_stage="20B8 selection device tick";
  error=atomic_load(&process->device.tick.error);if(error)SPEECH_LOAN_FAILURE(error);
  uint32_t now=atomic_load(&process->callbacks->elapsed_ticks);
  if(now!=warning_tick){
   warning_tick=now;speech_stage="20B8 selection Source Speech frame";
   error=ssx3_sound_speech_update_initial(&sound->speech,&process->speech_schedule,
     &process->speech_banks,&ssx3_process_speech_selection_flag);
   if(error)SPEECH_LOAN_FAILURE(error);
  }
  if(wait==9999)SPEECH_LOAN_FAILURE(ETIMEDOUT);
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }

 if(warning_selected){
  struct ssx3_sound_bank_monitor *warning=NULL;
  for(unsigned i=0;i<64;i++)if(sound->inherited.monitors[i].mode==3&&sound->inherited.monitors[i].handle!=track&&
     sound->inherited.monitors[i].attachment==&entity->position&&
     sound->inherited.monitors[i].subject.kind==SSX3_SOUND_SUBJECT_CATEGORY&&
     sound->inherited.monitors[i].subject.value.category==warning_category)warning=&sound->inherited.monitors[i];
  if(!warning)return ENODATA;
  speech_stage="20B8 actual playback";
  int heard=0,ended=0;
  for(unsigned i=0;i<10000;i++){
   int native=0;speech_stage="20B8 playback file pump";
   if(!ssx3_native_file_pump_actor(sound->files,&native))SPEECH_LOAN_FAILURE(native?native:EIO);
   speech_stage="20B8 playback callback dispatch";ssx3_process_callbacks_dispatch(process->callbacks,0);
   error=atomic_load(&process->callbacks->error);if(error)SPEECH_LOAN_FAILURE(error);
   speech_stage="20B8 playback device tick";error=atomic_load(&process->device.tick.error);if(error)SPEECH_LOAN_FAILURE(error);
   struct ssx3_audio_track_query_result status={0};
   speech_stage="20B8 playback track query";
   error=ssx3_sound_stream_track_query(warning->stream,warning->handle,&status);if(error)SPEECH_LOAN_FAILURE(error);
   if(status.state==2&&status.elapsed_ms>0)heard=1;
   if(status.state==3){ended=1;break;}
   struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
  }
  if(!heard||!ended)SPEECH_LOAN_FAILURE(ETIMEDOUT);
  puts("PLAYER_LEAN_WARNING_PLAYBACK_PASS actual_queued_20B8_source_selection_bank_record positional_voice_real_device_progress_natural_completion no_supplied_speech_choice_or_completion");
 }else puts("PLAYER_LEAN_WARNING_PLAYBACK_DECLINED actual_source_selection_no20B8_start not_playback_qualified");
 speech_stage="existing mapping and subject retirement";
 /* Expiry retires the mapping; the real monitor retains its own position. */
 for(unsigned i=0;i<180;i++)ssx3_sound_speech_tick_timers(&sound->speech);
 error=ssx3_speech_player_entity_outstanding(entity,&loans);
 if(error||loans<1)SPEECH_LOAN_FAILURE(error?error:EIO);
 struct ssx3_sound_player_stop stop={0};completed=0;
 error=ssx3_sound_player_stop(sound,&human->player,&stop,&completed);
 if(error||!completed)SPEECH_LOAN_FAILURE(error?error:EBUSY);
 error=ssx3_speech_player_entity_begin_retire(entity);if(error)SPEECH_LOAN_FAILURE(error);
 if(ssx3_speech_player_entity_retain(entity)!=EBUSY||ssx3_speech_player_entity_close(entity)!=EBUSY)SPEECH_LOAN_FAILURE(EIO);
 #undef SPEECH_LOAN_FAILURE
 return 0;
}
