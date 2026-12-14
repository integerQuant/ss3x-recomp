#include "audio/device/sound_device.h"
#include "services/process/process_callbacks.h"
#include "audio/device/buffers.h"
#include "audio/device/engine.h"
#include "audio/device/engine_graph.h"
#include "audio/device/output_owner.h"
#include "audio/device/thread.h"
#include "audio/streams/stream_registry.h"
#include "audio/banks/bank_remove.h"
#include "audio/mixer/voice_pool.h"
#include "audio/music/voice.h"
#include <errno.h>
#include <stdlib.h>

/* 190EE0 -> 194E40: actual process callbacks run only while the sound
 * service is initialized, reloading the live signed count after each call. */
static uint32_t process_tick(void *context,uint32_t argument,uint32_t lateness)
{
 struct ssx3_sound_device *device=context;(void)argument;(void)lateness;
 if(device->initialized)for(int i=0;i<device->process_hook_count;i++){
  /* Native failures are terminal; do not repeat later callback effects or
   * overwrite the first audio actor failure during Source dispatch. */
  if(atomic_load(&device->tick.error))break;
  if(!device->process_hooks[i].callback){int expected=0;
   atomic_compare_exchange_strong(&device->tick.error,&expected,EINVAL);break;}
  device->process_hooks[i].callback(device->process_hooks[i].context);
 }
 return 0;
}
static int process_exit(void *context)
{
 struct ssx3_sound_device *device=context;
 struct ssx3_native_strm_retirement out={0};int error=ssx3_sound_device_shutdown_continue(device,&out);
 if(out.completed)device->exit_installed=0;
 return error;
}

int ssx3_sound_device_begin(struct ssx3_sound_device *device,struct ssx3_process_callbacks *callbacks,struct ssx3_process_exit_callbacks *exits,struct ssx3_native_file_channel *files,const ssx3_native_output_settings *settings)
{
 if(!device||!callbacks||!exits||!files||!settings||!ssx3_process_callbacks_is_actor(callbacks))return EINVAL;
 if(device->initialized||device->thread||device->output||device->engine||device->buffers||device->stream_registry||device->effect_graph.graph)return EBUSY;
 if((device->callbacks&&device->callbacks!=callbacks)||(device->exit_callbacks&&device->exit_callbacks!=exits))return EBUSY;
 if(device->shutdown_started&&!device->shutdown_completed)return EBUSY;
 device->shutdown_started=device->shutdown_completed=0;device->shutdown_operation_error=device->shutdown_error=0;
 device->callbacks=callbacks;device->exit_callbacks=exits;
 /* 190F00 marks the process request even when registration finds no slot;
  * reuse retains that decision and the existing callback's actual owner. */
 if(!device->periodic_requested){
  device->periodic_installed=ssx3_process_callbacks_register(callbacks,process_tick,device,0,1);
  device->periodic_requested=1;
 }
 int error=ssx3_process_exit_register(exits,process_exit,device,&device->exit_installed);if(error)return error;
 error=ssx3_audio_buffers_open(&device->buffers);if(error)return error;
 ssx3_native_audio_backing backing=ssx3_audio_buffers_backing(device->buffers);
 /* 190C9D/195470 seed once on the actual initialization path, before
  * publishing initialized state or starting the audio worker. */
 ssx3_audio_random_seed(&device->random,device->random_seed);
 /* 190CAD publishes initialized state before the 192550 device/graph and
  * channel construction; reentered Source callbacks observe that store. */
 device->initialized=1;
 error=ssx3_audio_output_owner_prepare(&device->output,&device->voice_process);if(error)return error;
 struct ssx3_audio_channel_actor *actor=ssx3_audio_output_owner_prepared_actor(device->output);
 if(!actor)return EINVAL;
 int bank_error=0;
 if(!ssx3_script_sound_registry_open(&device->banks,actor,16,&bank_error))return bank_error?bank_error:EINVAL;
 device->banks.removal_callback_installed=device->bank_callback_installed;
 device->notifications.actor=actor;
 device->notifications.count=0; /* 190CFB resets the live listener count. */
 error=ssx3_native_audio_engine_create(&device->engine,&backing);if(error)return error;
 error=ssx3_sound_effect_graph_open(&device->effect_graph,settings);if(error)return error;
 error=ssx3_sound_effect_graph_install(&device->effect_graph,device->engine);if(error)return error;
 error=ssx3_audio_output_owner_attach(device->output,device->engine,device->buffers);if(error)return error;
 actor=ssx3_audio_output_owner_actor(device->output);
 struct ssx3_audio_voice_pool *pool=ssx3_audio_output_owner_voice_pool(device->output);
 if(!actor||!pool)return EINVAL;
 struct ssx3_audio_stream_registry *streams=calloc(1,sizeof(*streams));if(!streams)return ENOMEM;
 error=ssx3_audio_stream_registry_open(streams,device,actor,files,
  ssx3_audio_output_owner_events(device->output),16);
 if(error){free(streams);return error;}
 /* 190B70's -1 setting selects 20 Hz at 1923F0; the stored per-tick
  * increment is 10/20 = 0.5. */
 error=ssx3_audio_tick_owner_initialize(&device->tick,actor,pool,device->output,0.5f);if(error)return error;
 device->tick_initialized=1;
 error=ssx3_audio_thread_start(&device->thread,&device->tick,&device->priority_error);
 if(!error)error=ssx3_native_audio_actor_finish_default(actor);
 if(!error)device->construction_complete=1;return error;
}
struct ssx3_script_sound_registry *ssx3_sound_device_banks(struct ssx3_sound_device *d)
{return d&&d->banks.actor?&d->banks:NULL;}
struct ssx3_audio_bank_notifications *ssx3_sound_device_notifications(struct ssx3_sound_device *d)
{return d&&d->notifications.actor?&d->notifications:NULL;}

static int retire_stream_registry(struct ssx3_sound_device *device)
{
 if(!device->stream_registry)return 0;struct ssx3_audio_stream_registry *streams=device->stream_registry;
 struct ssx3_native_file_result result={0};struct ssx3_native_strm_retirement out={0};
 int error=ssx3_audio_stream_registry_shutdown_continue(streams,&result,&out);
 if(out.operation_error&&!device->shutdown_operation_error)device->shutdown_operation_error=out.operation_error;
 if(out.cleanup_error&&!device->shutdown_error)device->shutdown_error=out.cleanup_error;
 if(!out.completed)return error?error:EBUSY;
 error=ssx3_audio_stream_registry_close(streams);if(error)return error;free(streams);return 0;
}
static int shutdown_step(struct ssx3_sound_device *device)
{
 if(!device)return EINVAL;
 if(!device->construction_complete){
  /* Native allocation/setup failure before 192550 completed retains every
   * real partial owner. No successful audio service was published. */
  if(device->thread){int error=ssx3_audio_thread_stop(&device->thread,&device->thread_error);if(error)return error;}
  {int error=retire_stream_registry(device);if(error)return error;}
  if(device->banks.actor){int error=0;device->bank_callback_installed=device->banks.removal_callback_installed;if(!ssx3_script_sound_registry_close(&device->banks,&error))return error?error:EBUSY;device->notifications.actor=NULL;}
  if(device->output){int error=ssx3_audio_output_owner_close(&device->output);if(error)return error;}
  if(device->engine){int error=ssx3_native_audio_engine_close(&device->engine);if(error)return error;}
  {int error=ssx3_sound_effect_graph_close(&device->effect_graph,device->engine);if(error)return error;}
  if(device->buffers){int error=ssx3_audio_buffers_close(&device->buffers);if(error)return error;}
  device->initialized=0;device->tick_initialized=0;return 0;
 }
 /* 190E20 resets the actual live effect state before shutdown callbacks. */
 if(device->initialized&&!device->shutdown_effects_done){
  int error=ssx3_sound_device_reset_effects(device);if(error)return error;
  device->shutdown_effects_done=1;
 }
 /* Valid 190A50 listener admission is four slots; the following three
  * source callback words remain empty within that admitted object. */
 if(device->shutdown_phase==0){int error=retire_stream_registry(device);if(error)return error;}
 if(device->shutdown_phase==0)device->shutdown_phase=1;
 /* 375A78: actual MIDI owner, before the physical-channel pass. */
 if(device->shutdown_phase==1){if(device->tick_initialized){struct ssx3_native_strm_retirement child={0};int error=ssx3_audio_tick_shutdown_continue(&device->tick,&child);
  if(child.operation_error&&!device->shutdown_operation_error)device->shutdown_operation_error=child.operation_error;
  if(child.cleanup_error&&!device->shutdown_error)device->shutdown_error=child.cleanup_error;
  if(!child.completed)return error?error:EBUSY;}device->shutdown_phase=2;}
 if(device->shutdown_phase==2&&device->output){
  struct ssx3_audio_channel_actor *actor=ssx3_audio_output_owner_prepared_actor(device->output);
  struct ssx3_audio_voice_pool *pool=ssx3_audio_output_owner_voice_pool(device->output);
  if(!actor||!pool)return EINVAL;
  int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
  /* 195450's table is embedded in the native actor; its storage stays
   * alive through the following 195580 channel and callback consumers. */
  while(device->shutdown_slot<actor->slot_count){
   size_t i=device->shutdown_slot;struct ssx3_audio_channel_slot *slot=&actor->slots[i];
   if(slot->kind==SSX3_AUDIO_CHANNEL_MUSIC){error=ENOTSUP;break;}
   if(slot->kind==SSX3_AUDIO_CHANNEL_OTHER){
    if(!slot->group){error=EINVAL;break;}
    if(slot->group->slots[0]==i){error=ssx3_audio_voice_pool_release(pool,slot->group);if(error)break;}
   }else if(slot->kind!=SSX3_AUDIO_CHANNEL_FREE){error=ENOTSUP;break;}
   ++device->shutdown_slot;
  }
  int unlock=ssx3_native_audio_actor_unlock(actor);if(error||unlock)return error?error:unlock;
 }
 if(device->shutdown_phase==2)device->shutdown_phase=3;
 /* 375A74 is installed by the first actual 18DFF0 bank operation. */
 if(device->shutdown_phase==3&&device->banks.removal_callback_installed){
  struct ssx3_audio_voice_pool *pool=ssx3_audio_output_owner_voice_pool(device->output);
  while(device->shutdown_bank_slot<device->banks.capacity){
   struct ssx3_audio_bank_remove_result result=ssx3_audio_bank_remove(&device->banks,pool,&device->notifications,(int32_t)device->shutdown_bank_slot);
   if(result.committed||result.absent||(!result.native_error&&result.game_result<0)){++device->shutdown_bank_slot;
    if(result.native_error&&!device->shutdown_error)device->shutdown_error=result.native_error;}
   else if(result.native_error)return result.native_error;
   else return EBUSY;
  }
 }
 if(device->shutdown_phase==3)device->shutdown_phase=4;
 if(device->thread){int error=ssx3_audio_thread_stop(&device->thread,&device->thread_error);if(error)return error;}
 if(device->output){
  struct ssx3_audio_channel_actor *actor=device->banks.actor;
  int error=ssx3_audio_output_owner_retire_components(device->output);if(error)return error;
  if(actor){error=ssx3_native_audio_actor_lock(actor);if(error)return error;
   error=ssx3_native_audio_actor_retire_slots(actor);
   if(!error){int bank_error=0;device->bank_callback_installed=device->banks.removal_callback_installed;
    if(!ssx3_script_sound_registry_close(&device->banks,&bank_error))error=bank_error?bank_error:EBUSY;
    else device->notifications.actor=NULL;}
   int unlock=ssx3_native_audio_actor_unlock(actor);if(error||unlock)return error?error:unlock;}
 }
 if(device->output){int error=ssx3_audio_output_owner_close(&device->output);if(error)return error;}
 device->initialized=0;device->tick_initialized=0;device->construction_complete=0;device->shutdown_effects_done=0;device->shutdown_phase=0;device->shutdown_slot=0;device->shutdown_bank_slot=0;device->shutdown_effect_phase=0;device->shutdown_effect_slot=0;device->shutdown_effect_error=0;
 if(device->engine){int error=ssx3_native_audio_engine_close(&device->engine);if(error)return error;}
 {int error=ssx3_sound_effect_graph_close(&device->effect_graph,device->engine);if(error)return error;}
 if(device->buffers){int error=ssx3_audio_buffers_close(&device->buffers);if(error)return error;}
 return 0;
}

int ssx3_sound_device_shutdown_continue(struct ssx3_sound_device *device,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!device)return EINVAL;
 if(device->shutdown_running)return EBUSY;
 if(device->shutdown_completed){out->completed=1;return 0;}
 device->shutdown_running=device->shutdown_started=1;int error=shutdown_step(device);device->shutdown_running=0;
 if(!device->shutdown_operation_error&&device->thread_error)device->shutdown_operation_error=device->thread_error;
 out->operation_error=device->shutdown_operation_error;out->cleanup_error=device->shutdown_error;
 if(error)return error;
 device->shutdown_completed=1;out->completed=1;device->shutdown_operation_error=device->shutdown_error=0;return out->cleanup_error;
}
int ssx3_sound_device_shutdown(struct ssx3_sound_device *device)
{
 struct ssx3_native_strm_retirement out={0};int error=ssx3_sound_device_shutdown_continue(device,&out);
 return out.completed&&out.operation_error?out.operation_error:error;
}

int ssx3_sound_device_dispose(struct ssx3_sound_device *device)
{
 if(!device||!device->callbacks)return EINVAL;
 if(device->initialized||device->thread||device->output||device->engine||device->effect_graph.graph||device->buffers||device->exit_installed||device->stream_registry)return EBUSY;
 if(device->periodic_installed)ssx3_process_callbacks_remove(device->callbacks,process_tick,device);
 device->periodic_installed=0;device->periodic_requested=0;device->callbacks=NULL;device->exit_callbacks=NULL;return 0;
}
