#include "native_world_audio_event.h"
#include "native_world_audio_triggers.h"
#include "native_sound_process.h"
#include "native_renderer_numeric.h"
#include "native_process_callbacks.h"
#include "native_world_audio_group.h"
#include "native_grid_object.h"
#include "native_grid_property.h"
#include "native_game_process_context.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_sound_view.h"
#include "native_sound_spatial.h"
#include "native_player_owner.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

static int actor(struct ssx3_native_sound_context *sound)
{
 if(!sound||!sound->process||sound->process->published!=sound||!sound->process->callbacks)return EINVAL;
 return ssx3_process_callbacks_is_actor(sound->process->callbacks)?0:EPERM;
}
int ssx3_world_audio_event_start(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,int32_t bank,int32_t instrument)
{
 int error=actor(sound);if(error)return error;
 if(!instance||!instance->active||bank<0||(size_t)bank>=sound->inherited.effects.count||instrument<0){fprintf(stderr,"SOUND_WORLD_LEAF stage=event_admission bank=%d instrument=%d bank_count=%zu instance=%p active=%d\n",bank,instrument,sound->inherited.effects.count,(void *)instance,instance?instance->active:0);return EINVAL;}
 if(instance->launch_error)return instance->launch_error;
 if(instance->launch_phase==3&&instance->sound_handle==-1)instance->launch_phase=0;
 struct ssx3_sound_context *context=&sound->inherited.context;
 if(instance->launch_phase==0){
  error=ssx3_sound_context_push(context);if(error)return error;
  instance->context_pushed=1;
  int32_t frame=context->depth;
  double scaled=ssx3_native_pc24_mul_pair_extended(instance->property_strength,127.0f);
  uint32_t bits=ssx3_native_pc24_integer_low_word(scaled);int32_t volume;
  memcpy(&volume,&bits,sizeof volume);instance->launch_volume=volume;context->base_volume[frame]=volume;
  int32_t clipped=volume<0?0:volume>=127?127:volume;
  context->current[frame].layer.volume=(int8_t)clipped;
  context->volume_control[frame]=&sound->settings.values[5].effective;
  context->viewport[frame]=instance->property_listener;
  if(instance->property_mode){
   context->attachment[frame]=&instance->position;
   context->external_volume[frame]=1;context->close_on_end[frame]=0;
   /* FF870's positional branch invokes 20400(0) before voice launch. */
   context->base_volume[frame]=0;context->current[frame].layer.volume=0;
  }else {
   error=ssx3_sound_context_scale_volume(context,*context->volume_control[frame]);
   if(error){fprintf(stderr,"SOUND_WORLD_LEAF stage=event_phase line=%d error=%d bank=%d instrument=%d phase=%u depth=%d handle=%d\n",__LINE__,error,bank,instrument,instance->launch_phase,context->depth,instance->sound_handle);instance->launch_error=error;return error;}
  }
  instance->launch_phase=1;
 }
 if(instance->launch_phase==1){
  struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[bank];
  int32_t slot=effect->state==1?effect->bank_slot:-1;
  struct ssx3_audio_event_result result=ssx3_audio_event_start_owned(&sound->process->device.banks,
   sound->process->device.tick.pool,&sound->process->device.notifications,&sound->process->device.random,
   (int16_t)slot,(size_t)instrument,&context->current[context->depth],&instance->launch_retained);
  instance->sound_handle=result.game_result;instance->launch_phase=2;
  if(result.native_error||result.partial){fprintf(stderr,"SOUND_WORLD_LEAF stage=event_voice bank=%d slot=%d instrument=%d error=%d partial=%u result=%d retained=%zu\n",bank,slot,instrument,result.native_error,result.partial,result.game_result,instance->launch_retained.count);instance->launch_error=result.native_error?result.native_error:EIO;return instance->launch_error;}
 }
 if(instance->launch_phase==2){
  if(instance->sound_handle>=0||!context->close_on_end[context->depth]){struct ssx3_sound_bank_monitor *monitor=NULL;
   struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[bank];
   int32_t slot=effect->state==1?effect->bank_slot:-1;
   error=ssx3_sound_monitor_open_effect(&sound->inherited,instance->sound_handle,slot,instrument,instance->launch_volume,&monitor);
   if(error){fprintf(stderr,"SOUND_WORLD_LEAF stage=event_phase line=%d error=%d bank=%d instrument=%d phase=%u depth=%d handle=%d\n",__LINE__,error,bank,instrument,instance->launch_phase,context->depth,instance->sound_handle);instance->launch_error=error;return error;}
   instance->monitor=monitor;
  }
  instance->launch_phase=3;
 }
 if(instance->context_pushed){error=ssx3_sound_context_pop(context);if(error){fprintf(stderr,"SOUND_WORLD_LEAF stage=event_phase line=%d error=%d bank=%d instrument=%d phase=%u depth=%d handle=%d\n",__LINE__,error,bank,instrument,instance->launch_phase,context->depth,instance->sound_handle);instance->launch_error=error;return error;}instance->context_pushed=0;}
 return 0;
}
int ssx3_world_audio_event_abort(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;
 int error=actor(sound);if(error)return error;if(!instance)return EINVAL;
 int first=instance->launch_error;
 if(instance->monitor&&instance->monitor->mode==1&&instance->monitor->handle==instance->sound_handle){
  struct ssx3_sound_monitor_outcome outcome={0};
  error=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,instance->sound_handle,0.0f,&outcome);
  if(error&&!outcome.backend_completed)return error;
  if(error&&!first)first=error;instance->launch_error=first;
 }
 instance->monitor=NULL;
 if(instance->launch_retained.handles||instance->launch_retained.count){int done=0;
  error=ssx3_audio_event_retained_abort(sound->process->device.tick.pool,&instance->launch_retained,&done);
  if(!done)return error?error:EBUSY;
  if(error&&!first)first=error;instance->launch_error=first;
 }
 if(instance->launch_phase>=2&&instance->sound_handle>=0){
  struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;
  if(!pool||!pool->actor)return EINVAL;
  error=ssx3_native_audio_actor_lock(pool->actor);if(error)return error;
  struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)instance->sound_handle);
  if(voice)error=ssx3_audio_voice_pool_release_locked(pool,voice);
  if(!error)instance->sound_handle=-1;
  int unlock=ssx3_native_audio_actor_unlock(pool->actor);
  if(error||unlock)return error?error:unlock;
 }
 if(instance->context_pushed){error=ssx3_sound_context_pop(&sound->inherited.context);if(error)return error;instance->context_pushed=0;}
 instance->launch_phase=0;instance->launch_error=0;*consumed=1;return first;
}
/* 11E78D -> 101BF0: publish the caller's actual listener, gain and optional
 * dynamic position in its nested sound frame before the grouped admission. */
int ssx3_world_audio_group_event_start(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,int32_t event)
{
 int error=actor(sound);if(error)return error;
 if(!instance||!instance->active||instance->property_listener<0){fprintf(stderr,"SOUND_WORLD_LEAF stage=group_admission event=%d instance=%p active=%d listener=%d\n",event,(void *)instance,instance?instance->active:0,instance?instance->property_listener:-1);return EINVAL;}
 instance->grouped=1;
 if(instance->group_launch_error)return instance->group_launch_error;
 struct ssx3_sound_context *context=&sound->inherited.context;
 if(!instance->group_launch_phase){
  error=ssx3_sound_context_push(context);if(error)return error;instance->group_context_pushed=1;
  int frame=context->depth;uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(instance->property_strength,127.0f));
  int32_t volume;memcpy(&volume,&bits,4);context->base_volume[frame]=volume;
  int32_t clipped=volume<0?0:volume>=127?127:volume;context->current[frame].layer.volume=(int8_t)clipped;
  context->volume_control[frame]=&sound->settings.values[5].effective;
  context->viewport[frame]=instance->property_listener;
  if(instance->property_mode){context->attachment[frame]=&instance->position;context->external_volume[frame]=1;context->close_on_end[frame]=0;}
  instance->group_launch_phase=1;
 }
 if(!sound->events.event_groups){
  /* 101BF0 returns -1 before its usual frame decrement in this branch. The
   * actual sound context retains that committed frame until its real close. */
  instance->sound_handle=-1;instance->group_context_pushed=0;instance->group_launch_phase=0;return 0;
 }
 if(instance->group_launch_phase==1){
  instance->sound_handle=-1;
  if(instance->property_mode){int32_t handle=-1;
   error=ssx3_world_audio_group_add(sound->events.event_groups,(unsigned)instance->property_listener,&instance->position,
    context->base_volume[context->depth],event,&handle);
   if(error){fprintf(stderr,"SOUND_WORLD_LEAF stage=group_add error=%d event=%d listener=%d mode=%u depth=%d base_volume=%d handle=%d\n",error,event,instance->property_listener,instance->property_mode,context->depth,context->base_volume[context->depth],handle);return instance->group_launch_error=error;}instance->sound_handle=handle;
  }
  instance->group_launch_phase=2;
 }
 if(instance->group_context_pushed){error=ssx3_sound_context_pop(context);if(error)return instance->group_launch_error=error;instance->group_context_pushed=0;}
 instance->group_launch_phase=0;return 0;
}
int ssx3_world_audio_group_event_abort(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;int error=actor(sound);if(error)return error;if(!instance)return EINVAL;
 if(!instance->group_launch_phase&&!instance->group_context_pushed&&!instance->group_launch_error){*consumed=1;return 0;}
 int first=instance->group_launch_error;
 if(sound->events.event_groups&&instance->property_listener>=0){
  struct ssx3_world_audio_group_owner *groups=sound->events.event_groups;
  if((size_t)instance->property_listener>=groups->count){
   if(instance->sound_handle>=0||(groups->active_kind&&groups->active_listener==instance->property_listener))return EINVAL;
  }else {int group_consumed=0;
  error=ssx3_world_audio_group_abort_add(groups,(unsigned)instance->property_listener,&group_consumed);
  if(!group_consumed)return error?error:EBUSY;if(error&&!first)first=error;instance->group_launch_error=first;
  if(instance->group_launch_phase==2&&instance->sound_handle>=0){
   error=ssx3_world_audio_group_remove(sound->events.event_groups,instance->sound_handle,0.0f);
   struct ssx3_world_audio_group *g=&sound->events.event_groups->groups[instance->property_listener];
   if(g->retire_phase)return error?error:EBUSY;if(error&&!first)first=error;
   instance->group_launch_error=first;instance->sound_handle=-1;
  }
  }
 }
 if(instance->group_context_pushed){error=ssx3_sound_context_pop(&sound->inherited.context);if(error)return error;instance->group_context_pushed=0;}
 instance->group_launch_phase=0;instance->group_launch_error=0;*consumed=1;return first;
}
/* 11EB90 clears the active cell before 11D750 removes its real grouped
 * member with the source 0.25-second retirement duration. */
int ssx3_world_audio_group_event_retire(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;int error=actor(sound);if(error)return error;
 if(!instance||(!instance->active&&!instance->group_retiring))return EINVAL;
 if(!instance->group_retiring){instance->active=0;instance->group_retiring=1;}
 if(instance->group_launch_phase||instance->group_context_pushed||instance->group_launch_error){int done=0;error=ssx3_world_audio_group_event_abort(sound,instance,&done);
  if(!done)return error?error:EBUSY;if(error&&!instance->group_launch_error)instance->group_launch_error=error;}
 if(instance->sound_handle>=0){
  if(!sound->events.event_groups)return ENODATA;
  error=ssx3_world_audio_group_remove(sound->events.event_groups,instance->sound_handle,0.25f);
  unsigned listener=(unsigned)instance->sound_handle&255u;
  if(listener>=sound->events.event_groups->count)return EINVAL;
  if(sound->events.event_groups->groups[listener].retire_phase)return error?error:EBUSY;
  if(error&&!instance->group_launch_error)instance->group_launch_error=error;instance->sound_handle=-1;
 }
 if(instance->property_source){if(!instance->property_source->audio_borrows)return EINVAL;
  --instance->property_source->audio_borrows;instance->property_source=NULL;}
 if(instance->property_object){ssx3_grid_object_property_release(instance->property_object);instance->property_object=NULL;}
 instance->object=instance->source=NULL;instance->property_refreshed=0;instance->group_retiring=0;
 instance->pending_a=instance->pending_b=0;instance->named_bank[0]=0;instance->named_load_error=0;instance->sound_handle=-1;instance->attenuation=-1.0f;
 error=instance->group_launch_error;instance->group_launch_error=0;*consumed=1;return error;
}
/* 11DEF0 clears active before entering 11D750. Once a native stop has
 * committed, retain its error and never issue that stop a second time. */
static int event_retire(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *v,int *consumed)
{
 *consumed=0;
 if(!v->active&&!v->group_retiring)return EINVAL;
 if(!v->group_retiring){v->active=0;v->group_retiring=1;v->retirement_phase=0;v->retirement_error=0;}
 if(v->retirement_phase==0){
  /* A native partial launch has no completed Source call to fade. Cancel its
   * owned context/voice/monitor first, preserving any consumed error. */
  if(v->launch_error||v->context_pushed||v->launch_retained.handles||v->launch_retained.count||(v->launch_phase&&v->launch_phase<3)){
   int done=0;int e=ssx3_world_audio_event_abort(sound,v,&done);
   if(!done)return e?e:EBUSY;
   if(e&&!v->retirement_error)v->retirement_error=e;
   v->retirement_phase=2;
  }else v->retirement_phase=1;
 }
 if(v->retirement_phase==1){
  /* Source skips only -9999, including a real -1 monitor lookup otherwise. */
  if(v->sound_handle!=-9999){struct ssx3_sound_monitor_outcome outcome={0};
   int e=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,v->sound_handle,0.25f,&outcome);
   if(e&&!outcome.backend_completed)return e;
   if(e&&!v->retirement_error)v->retirement_error=e;
  }
  v->retirement_phase=2;
 }
 if(v->retirement_phase==2){
  if(v->property_source){if(!v->property_source->audio_borrows)return EINVAL;
   --v->property_source->audio_borrows;v->property_source=NULL;}
  if(v->property_object){ssx3_grid_object_property_release(v->property_object);v->property_object=NULL;}
  /* The fading monitor retains the actual attachment owner independently. */
  v->monitor=NULL;v->object=v->source=NULL;v->property_refreshed=0;
  v->pending_a=v->pending_b=0;v->named_bank[0]=0;v->named_load_error=0;v->sound_handle=-1;v->attenuation=-1.0f;
  v->launch_phase=v->context_pushed=0;v->launch_error=0;
  v->group_retiring=0;v->retirement_phase=0;
 }
 int e=v->retirement_error;v->retirement_error=0;*consumed=1;return e;
}
int ssx3_world_audio_group_retire_all(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_process *process,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;int error=actor(sound);if(error)return error;if(!process)return EINVAL;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 struct ssx3_world_audio_triggers *o=process->published?process->published:process->constructing;
 if(o&&o->instances)for(unsigned i=0;i<40;i++){
  struct ssx3_world_audio_instance *v=&o->instances[i];
  if(!v->active&&!v->group_retiring)continue;
  int retired=0;error=v->grouped?ssx3_world_audio_group_event_retire(sound,v,&retired):event_retire(sound,v,&retired);
  if(!retired){if(!error)error=EBUSY;fprintf(stderr,"SOUND_WORLD_ABORT_FAILURE stage=instance index=%u error=%d active=%u grouped=%u retiring=%u retire_phase=%u retire_error=%d id=%d listener=%d shape=%d handle=%d object=%p source=%p source_borrows=%zu launch_phase=%u launch_error=%d group_phase=%u group_error=%d context_pushed=%u/%u retained=%zu\n",i,error,v->active,v->grouped,v->group_retiring,v->retirement_phase,v->retirement_error,v->property_id,v->property_listener,v->property_shape_index,v->sound_handle,(void *)v->property_object,(void *)v->property_source,v->property_source?v->property_source->audio_borrows:0,v->launch_phase,v->launch_error,v->group_launch_phase,v->group_launch_error,v->context_pushed,v->group_context_pushed,v->launch_retained.count);goto done;}
  if(error&&!process->retirement_error)process->retirement_error=error;
 }
 process->tick_active=0;process->tick_cursor=0;*consumed=1;error=process->retirement_error;process->retirement_error=0;
done:atomic_store_explicit(&process->operation_active,0,memory_order_release);return error;
}
static int unlaunched_reset(struct ssx3_world_audio_instance *v)
{
 if(!v||!v->active||!v->property_object||!v->property_source||!v->property_source->audio_borrows)return EINVAL;
 if(v->sound_handle!=-1||v->group_retiring||v->retirement_phase||v->retirement_error||v->launch_error||
    (v->launch_phase&&v->launch_phase!=3)||v->context_pushed||v->launch_retained.handles||v->launch_retained.count||
    v->monitor||v->group_launch_phase||v->group_context_pushed||v->group_launch_error)return EBUSY;
 --v->property_source->audio_borrows;v->property_source=NULL;ssx3_grid_object_property_release(v->property_object);v->property_object=NULL;
 v->active=0;v->property_refreshed=0;v->object=v->source=NULL;v->pending_a=v->pending_b=0;
 v->named_bank[0]=0;v->named_load_error=0;v->sound_handle=-1;v->attenuation=-1.0f;
 v->launch_phase=0;v->context_pushed=0;v->launch_error=0;v->grouped=0;v->group_retiring=0;v->retirement_phase=0;v->retirement_error=0;
 return 0;
}

int ssx3_world_audio_group_instance_update(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_process *process,struct ssx3_world_audio_instance *instance)
{
 int error=actor(sound);if(error)return error;
 if(!process||!instance||!instance->active||!instance->property_object)return EINVAL;
 struct ssx3_world_audio_triggers *owner=process->published;
 if(!owner||!owner->complete||!owner->definitions_available)return ENODATA;
 int32_t index=instance->property_id;if(index<0)return EINVAL;
 const struct ssx3_world_audio_definition *d=(size_t)index<owner->definition_count?&owner->definitions[index]:NULL;
 if(d&&((d->kind!=1&&d->kind!=3)||(d->kind==1&&d->effect_type==3)))return ENOTSUP;
 if(d&&(d->primary_condition==1||d->first_condition==1))return ENOTSUP;
 if(instance->launch_error)return instance->launch_error;
 if(instance->sound_handle==-1){
  if(d&&d->kind==1&&d->effect_type==5){
   instance->grouped=1;instance->pending_a=d->effect_type;instance->pending_b=d->effect_id;
   return ssx3_world_audio_group_event_start(sound,instance,d->effect_id);
  }
  /* 11E1C0 checks the same object/shape-index pair, irrespective of listener.
   * 11DC80 removes the later duplicate without starting a sound. */
  for(unsigned i=0;i<40;i++){struct ssx3_world_audio_instance *other=&owner->instances[i];
   if(other!=instance&&other->active&&other->property_object==instance->property_object&&other->property_shape_index==instance->property_shape_index){
    instance->active=0;instance->property_refreshed=0;
    if(!instance->property_source->audio_borrows)return EINVAL;
    --instance->property_source->audio_borrows;instance->property_source=NULL;
    ssx3_grid_object_property_release(instance->property_object);instance->property_object=NULL;
    instance->object=instance->source=NULL;instance->pending_a=instance->pending_b=0;instance->named_bank[0]=0;instance->named_load_error=0;instance->attenuation=-1.0f;return 0;
   }
  }
  if(!d)return unlaunched_reset(instance);
  instance->grouped=0;
  if(d->kind==3){
   /* 11E600 permits one named ambient definition for the selected Player.
    * The real 114230 owner drives the asynchronous bank-3 load; pending is
    * an original return, not an invented voice or completion. */
   struct ssx3_native_game_process_context *game=ssx3_native_game_process_current();
   if(!game||!game->gameplay||!game->gameplay->players)return ENODATA;
   const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
   int e=ssx3_native_gameplay_sound_view(game->gameplay,&views,&replay);if(e)return e;
   (void)views;struct ssx3_player *player=NULL;
   e=ssx3_sound_select_player(game->gameplay->players,replay?*replay:15,-1,&player);if(e)return e;
   if(!player)return ENODATA;
   int reject=player->local_human_index!=instance->property_listener;
   for(unsigned i=0;!reject&&i<40;i++){struct ssx3_world_audio_instance *other=&owner->instances[i];
    if(other->active&&other->named_bank[0]&&other->property_id!=instance->property_id)reject=1;
   }
   if(reject){instance->active=0;instance->property_refreshed=0;
    if(!instance->property_source->audio_borrows)return EINVAL;
    --instance->property_source->audio_borrows;instance->property_source=NULL;
    ssx3_grid_object_property_release(instance->property_object);instance->property_object=NULL;
    instance->object=instance->source=NULL;instance->pending_a=instance->pending_b=0;
    instance->named_bank[0]=0;instance->named_load_error=0;instance->attenuation=-1.0f;return 0;
   }
   if(!instance->named_bank[0])memcpy(instance->named_bank,d->name,sizeof instance->named_bank);
   instance->pending_a=3;instance->pending_b=0;
   if(instance->named_load_error)return instance->named_load_error;
   int result=-1;e=ssx3_native_sound_context_world_bank(sound,instance->named_bank,&result);if(e)return instance->named_load_error=e;
   if(result!=1)return 0;
   return ssx3_world_audio_event_start(sound,instance,3,0);
  }
  instance->pending_a=d->effect_type;instance->pending_b=d->effect_id;
  return ssx3_world_audio_event_start(sound,instance,d->effect_type,d->effect_id);
 }
 if(!d)return ENOTSUP;
 if(!instance->grouped){
  if(instance->sound_handle==-9999)return 0;
  struct ssx3_sound_bank_monitor *monitor=NULL;
  int e=ssx3_sound_inherited_find_monitor(&sound->inherited,1,instance->sound_handle,&monitor);if(e)return e;
  if(monitor){uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(instance->property_strength,127.0f));
   int32_t volume;memcpy(&volume,&bits,4);monitor->volume=volume;}
  return 0;
 }
 if(d->first_condition==1)return ENOTSUP;
 if(instance->sound_handle==-9999)return 0;
 if(!sound->events.event_groups)return ENODATA;
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(instance->property_strength,127.0f));
 int32_t volume;memcpy(&volume,&bits,4);
 return ssx3_world_audio_group_set_volume(sound->events.event_groups,instance->sound_handle,volume);
}
int ssx3_world_audio_group_tick(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_process *process,uint8_t paused)
{
 int error=actor(sound);if(error)return error;if(!process)return EINVAL;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 if(paused){error=process->tick_active?EBUSY:0;goto done;}
 struct ssx3_world_audio_triggers *o=process->published;
 if(!o||!o->instances){error=ENODATA;goto done;}
 if(!process->tick_active){process->tick_active=1;process->tick_cursor=0;}
 while(process->tick_cursor<40){struct ssx3_world_audio_instance *instance=&o->instances[process->tick_cursor];
  if(instance->active||instance->group_retiring){
   if(instance->group_retiring||!instance->property_refreshed){
    int consumed=0;error=instance->grouped?ssx3_world_audio_group_event_retire(sound,instance,&consumed):event_retire(sound,instance,&consumed);
    if(!consumed){if(!error)error=EBUSY;fprintf(stderr,"SOUND_WORLD_FAILURE stage=retire cursor=%u error=%d grouped=%u retiring=%u retire_phase=%u launch_phase=%u launch_error=%d group_phase=%u group_error=%d handle=%d\n",process->tick_cursor,error,instance->grouped,instance->group_retiring,instance->retirement_phase,instance->launch_phase,instance->launch_error,instance->group_launch_phase,instance->group_launch_error,instance->sound_handle);goto done;}
    ++process->tick_cursor;if(error)goto done;continue;
   }
   error=ssx3_world_audio_group_instance_update(sound,process,instance);if(error){
    const struct ssx3_world_audio_definition *d=instance->property_id>=0&&(size_t)instance->property_id<o->definition_count&&o->definitions?&o->definitions[instance->property_id]:NULL;
    int bank=d?d->effect_type:-1;int slot=-1,bank_state=-1;if(bank>=0&&(size_t)bank<sound->inherited.effects.count){bank_state=sound->inherited.effects.states[bank].state;slot=sound->inherited.effects.states[bank].bank_slot;}
    fprintf(stderr,"SOUND_WORLD_FAILURE stage=update cursor=%u error=%d id=%d listener=%d shape=%d object=%p source=%p active=%u refreshed=%u grouped=%u mode=%u handle=%d strength=%g def_count=%zu def_kind=%d condition=%d/%d/%d effect=%d/%d bank_state=%d bank_slot=%d context_depth=%d launch_phase=%u launch_error=%d group_phase=%u group_error=%d pushed=%u/%u retained=%zu monitor=%p\n",process->tick_cursor,error,instance->property_id,instance->property_listener,instance->property_shape_index,(void *)instance->property_object,(void *)instance->property_source,instance->active,instance->property_refreshed,instance->grouped,instance->property_mode,instance->sound_handle,(double)instance->property_strength,o->definition_count,d?d->kind:-1,d?d->primary_condition:-1,d?d->first_condition:-1,d?d->second_condition:-1,d?d->effect_type:-1,d?d->effect_id:-1,bank_state,slot,sound->inherited.context.depth,instance->launch_phase,instance->launch_error,instance->group_launch_phase,instance->group_launch_error,instance->context_pushed,instance->group_context_pushed,instance->launch_retained.count,(void *)instance->monitor);goto done;}
   instance->property_refreshed=0;
  }
  ++process->tick_cursor;
 }
 process->tick_active=0;process->tick_cursor=0;error=0;
done:atomic_store_explicit(&process->operation_active,0,memory_order_release);return error;
}
