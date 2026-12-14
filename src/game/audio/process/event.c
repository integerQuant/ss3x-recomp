#include "audio/process/event.h"
#include "audio/banks/bank_notify.h"
#include "scripts/sound/script_sound_bank.h"
#include "audio/mixer/voice_pool_actor.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
void ssx3_audio_event_initialize(struct ssx3_audio_event_request *event)
{
 if(!event)return;memset(event,0,sizeof *event);
 event->layer.volume=127;event->layer.controller=64;event->velocity=60;event->key=127;
 event->layer.velocity=127;event->layer.send=127;event->layer.pitch_scale=4096;event->layer.time_scale=4096;event->layer.modulation=4096;event->layer.filter_cutoff=65535;
}
static struct ssx3_audio_event_result start(struct ssx3_script_sound_registry *registry,struct ssx3_audio_voice_pool *pool,struct ssx3_audio_bank_notifications *notifications,struct ssx3_audio_random *random,int16_t slot,size_t instrument,const struct ssx3_audio_event_request *request,struct ssx3_audio_event_retained *retained)
{
 struct ssx3_audio_event_result result={.game_result=-9};
 uint32_t *handles=NULL;size_t count=0;
 if(retained&&(retained->handles||retained->count||retained->cleanup_error||retained->abort_running)){result.native_error=EBUSY;return result;}
 if(!registry||!pool||!notifications||!random||!request||!registry->actor||pool->actor!=registry->actor||notifications->actor!=registry->actor ){result.native_error=EINVAL;return result;}
 if(slot<0||(size_t)slot>=registry->capacity){result.game_result=-8;return result;}
 struct ssx3_audio_channel_actor *actor=registry->actor;
 int error=ssx3_native_audio_actor_lock(actor);if(error){result.native_error=error;return result;}
 result.actor_entered=1;
 if(registry->active_events==SIZE_MAX){result.native_error=EOVERFLOW;goto unlock;}
 ++registry->active_events;
 if(registry->native_error){result.native_error=registry->native_error;goto leave;}
 struct ssx3_script_sound_bank *bank=registry->slots[slot].bank;
 if(!bank||registry->slots[slot].state){result.game_result=-8;goto leave;}
 if(!ssx3_script_sound_bank_operation_retain(bank)){result.native_error=EOVERFLOW;goto leave;}
 int decode_error=0;struct ssx3_script_sound_instrument *entry=ssx3_script_sound_bank_instrument(bank,instrument,&decode_error);
 if(!entry){if(decode_error)result.native_error=decode_error;else result.game_result=-8;goto release;}
 if(entry->ranges.count>SIZE_MAX/sizeof(uint32_t)){result.native_error=EOVERFLOW;goto release;}
 handles=entry->ranges.count?malloc(entry->ranges.count*sizeof *handles):NULL;
 if(entry->ranges.count&&!handles){result.native_error=ENOMEM;goto release;}
 uint8_t tag=retained?pool_next_event_tag_locked(pool):ssx3_audio_voice_pool_next_event_tag(pool);
 if(!tag){result.native_error=ENOSPC;goto release;}
 int32_t group_pitch=0;if(entry->ranges.count&&entry->ranges.layers[0].group_pitch_random)
  group_pitch=ssx3_audio_random_signed_range(random,entry->ranges.layers[0].group_pitch_random);
 int game_failure=0;int32_t last_handle=-9;
 for(size_t i=0;i<entry->ranges.count;i++){
  const struct ssx3_audio_instrument_range *layer=&entry->ranges.layers[i];
  int8_t key=request->key,velocity=request->velocity;
  if(key<layer->key_min||key>layer->key_max||velocity<layer->velocity_min||velocity>layer->velocity_max)continue;
  struct ssx3_audio_layer_event event=request->layer;event.note=velocity;event.layer_volume=key;
  event.extra_pitch=group_pitch;
  struct ssx3_audio_voice_group *voice=NULL;
  uint16_t selected=0;
  for(unsigned c=0;c<2;c++){
   uint16_t capability=pool->actor->capabilities[c],base=capability&0x71c,extra=capability&0xe0;
   if((layer->capability_request&0x71c)&&!(layer->capability_request&base))continue;
   if(layer->capability_request&0xe0){extra&=layer->capability_request;if(!extra)continue;}
   uint16_t value=base|extra;if(layer->sample.channels!=1&&(value&0x80))continue;
   if(value){selected=value;break;}
  }
  if(!selected){game_failure=1;result.game_result=-9;break;}
  /* Preserve the selected physical family and its allocation/steal order.
   * The native output owns the hardware-family components as real voices. */
  size_t first,end;
  if(selected&0x400){first=0;end=pool->actor->hardware_count;}
  else if(selected&0x10){fprintf(stderr,"NATIVE31_AUDIO_DIAG family=10 selected=%04x request=%04x caps=%04x/%04x channels=%d slot=%d instrument=%zu layer=%zu\n",selected,layer->capability_request,pool->actor->capabilities[0],pool->actor->capabilities[1],layer->sample.channels,slot,instrument,i);result.native_error=ENOTSUP;break;}
  else if(selected&4){first=pool->actor->hardware_count+pool->actor->alternate_count;end=pool->count;}
  else {fprintf(stderr,"NATIVE31_AUDIO_DIAG family=other selected=%04x request=%04x caps=%04x/%04x channels=%d slot=%d instrument=%zu layer=%zu\n",selected,layer->capability_request,pool->actor->capabilities[0],pool->actor->capabilities[1],layer->sample.channels,slot,instrument,i);result.native_error=ENOTSUP;break;}
  error=retained?pool_acquire_locked(pool,bank,slot,instrument,i,first,end,layer->priority,&event,random,&voice):
   ssx3_audio_voice_pool_acquire(pool,bank,slot,instrument,i,first,end,layer->priority,&event,random,&voice);
  if(error){
   if(voice){handles[count++]=voice->handle;
    if(retained)retained->cleanup_error=voice->acquire_cleanup_error;
    else if(voice->acquire_cleanup_error)result.partial=1;}
   if(error==ENOSPC){game_failure=1;result.game_result=-9;}else result.native_error=error;break;
  }
  uint32_t handle=voice->handle;handles[count++]=handle;last_handle=(int32_t)handle;
  ssx3_audio_bank_notify_layer_locked(notifications,layer,1);
 }
 if(!result.native_error&&!game_failure){
  size_t live=0;for(size_t i=0;i<count;i++)if(ssx3_audio_voice_pool_lookup(pool,handles[i]))handles[live++]=handles[i];
  count=live;
  if(count){struct ssx3_audio_voice_group **groups=malloc(count*sizeof *groups);
   if(!groups)result.native_error=ENOMEM;
   else {for(size_t i=0;i<count;i++)groups[i]=ssx3_audio_voice_pool_lookup(pool,handles[i]);
    error=retained?pool_publish_event_locked(pool,groups,count,tag):ssx3_audio_voice_pool_publish_event(pool,groups,count,tag);free(groups);
    if(error)result.native_error=error;else result.game_result=last_handle;}
  }
  else result.game_result=last_handle;
 }
 if(result.native_error||game_failure){
  if(!retained){
   for(size_t i=0;i<count;i++){struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,handles[i]);if(voice){int e=ssx3_audio_voice_pool_release(pool,voice);if(e)result.partial=1;}}
  }else{
   size_t live=0;
   for(size_t i=0;i<count;i++){
    uint32_t handle=handles[i];struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,handle);
    if(!voice)continue;
    int e=ssx3_audio_voice_pool_release_locked(pool,voice);
    if(e){
     if(!retained->cleanup_error)retained->cleanup_error=e;
     if(!result.native_error)result.native_error=e;
     handles[live++]=handle;
     for(size_t j=i+1;j<count;j++)handles[live++]=handles[j];
     break;
    }
    if(ssx3_audio_voice_pool_lookup(pool,handle))handles[live++]=handle;
   }
   if(live){result.partial=1;retained->handles=handles;retained->count=live;retained->pool=pool;handles=NULL;}
   if(retained->cleanup_error)result.partial=1;
  }
 }
release:
 ssx3_script_sound_bank_operation_release(bank);
leave:
 --registry->active_events;
unlock:
 error=ssx3_native_audio_actor_unlock(actor);if(!result.native_error)result.native_error=error;
 if(error&&retained&&handles&&count&&result.game_result>=0&&!retained->handles){
  retained->handles=handles;retained->count=count;retained->pool=pool;handles=NULL;result.partial=1;
 }
 free(handles);return result;
}
struct ssx3_audio_event_result ssx3_audio_event_start(struct ssx3_script_sound_registry *registry,struct ssx3_audio_voice_pool *pool,struct ssx3_audio_bank_notifications *notifications,struct ssx3_audio_random *random,int16_t slot,size_t instrument,const struct ssx3_audio_event_request *request)
{return start(registry,pool,notifications,random,slot,instrument,request,NULL);}
struct ssx3_audio_event_result ssx3_audio_event_start_owned(struct ssx3_script_sound_registry *registry,struct ssx3_audio_voice_pool *pool,struct ssx3_audio_bank_notifications *notifications,struct ssx3_audio_random *random,int16_t slot,size_t instrument,const struct ssx3_audio_event_request *request,struct ssx3_audio_event_retained *retained)
{
 if(!retained)return (struct ssx3_audio_event_result){.native_error=EINVAL,.game_result=-9};
 return start(registry,pool,notifications,random,slot,instrument,request,retained);
}
int ssx3_audio_event_retained_handoff_error(struct ssx3_audio_voice_pool *pool,struct ssx3_audio_event_retained *retained,int *diagnostic)
{
 if(!diagnostic)return EINVAL;*diagnostic=0;if(!pool||!pool->actor||!retained)return EINVAL;
 if(retained->abort_running)return EBUSY;
 if((retained->pool&&retained->pool!=pool)||(retained->count&&(!retained->handles||retained->pool!=pool)))return EINVAL;
 *diagnostic=retained->cleanup_error;retained->cleanup_error=0;return 0;
}
int ssx3_audio_event_retained_abort_continue(struct ssx3_audio_voice_pool *pool,
 struct ssx3_audio_event_retained *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!pool||!pool->actor||!retained)return EINVAL;
 out->cleanup_error=retained->cleanup_error;
 if(retained->abort_running)return EBUSY;
 if((retained->pool&&retained->pool!=pool)||(retained->count&&retained->pool!=pool))return EINVAL;
 if(!retained->count){free(retained->handles);retained->handles=NULL;out->completed=1;retained->cleanup_error=0;retained->pool=NULL;return out->cleanup_error;}
 if(!retained->handles)return EINVAL;
 retained->abort_running=1;int error=ssx3_native_audio_actor_lock(pool->actor);if(error){retained->abort_running=0;return error;}
 size_t live=0;int first=0;
 for(size_t i=0;i<retained->count;i++){
  uint32_t handle=retained->handles[i];struct ssx3_audio_voice_group *voice=pool_lookup_locked(pool,handle);
  if(!voice)continue;
  int e=ssx3_audio_voice_pool_release_locked(pool,voice);if(e&&!first)first=e;
  if(pool_lookup_locked(pool,handle))retained->handles[live++]=handle;
 }
 retained->count=live;if(!live){free(retained->handles);retained->handles=NULL;out->completed=1;}
 int unlock=ssx3_native_audio_actor_unlock(pool->actor);
 if(unlock&&!retained->cleanup_error)retained->cleanup_error=unlock;
 out->cleanup_error=retained->cleanup_error;retained->abort_running=0;
 if(out->completed){retained->cleanup_error=0;retained->pool=NULL;return out->cleanup_error;}
 return first?first:unlock?unlock:EBUSY;
}
int ssx3_audio_event_retained_abort(struct ssx3_audio_voice_pool *pool,struct ssx3_audio_event_retained *retained,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int error=ssx3_audio_event_retained_abort_continue(pool,retained,&out);*completed=out.completed;return error;
}
