#include "audio/world_audio_event.h"
#include "audio/world_audio_triggers.h"
#include "audio/sound_process.h"
#include "services/renderer_numeric.h"
#include "services/process_callbacks.h"
#include "audio/world_audio_group.h"
#include "audio/audio_voice_pool_actor.h"
#include "grid/grid_object.h"
#include "grid/grid_actor_binding.h"
#include "grid/grid_property.h"
#include "services/game_process_context.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_sound_view.h"
#include "audio/sound_spatial.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "services/game_services.h"
#include "physics/sound_collision_speech.h"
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
 if(instance->launch_aborting||instance->group_retiring)return EBUSY;
 if(instance->launch_error)return instance->launch_error;
 if(instance->launch_phase==3&&instance->sound_handle==-1)instance->launch_phase=0;
 struct ssx3_sound_context *context=&sound->inherited.context;
 if(instance->launch_phase==0){
  error=ssx3_sound_context_push(context);if(error)return error;
  instance->context_pushed=1;instance->context_frame=context->depth;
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
 if(instance->context_pushed){if(context->depth!=instance->context_frame)return EBUSY;error=ssx3_sound_context_pop(context);if(error){fprintf(stderr,"SOUND_WORLD_LEAF stage=event_phase line=%d error=%d bank=%d instrument=%d phase=%u depth=%d handle=%d\n",__LINE__,error,bank,instrument,instance->launch_phase,context->depth,instance->sound_handle);instance->launch_error=error;return error;}instance->context_pushed=0;}
 return 0;
}
static void world_child(struct ssx3_sound_cancel_outcome *parent,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!parent->operation_error)parent->operation_error=child->operation_error;
 if(child->cleanup_error&&!parent->cleanup_error)parent->cleanup_error=child->cleanup_error;
}
static void world_monitor_error(struct ssx3_sound_cancel_outcome *parent,const struct ssx3_sound_monitor_outcome *child,int error)
{
 if(child->consumed_error&&!parent->cleanup_error)parent->cleanup_error=child->consumed_error;
 if(child->backend_completed&&error&&!parent->cleanup_error)parent->cleanup_error=error;
}
int ssx3_world_audio_event_abort_continue(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};int error=actor(sound);if(error)return error;if(!instance)return EINVAL;
 if(!instance->launch_aborting){instance->launch_aborting=1;instance->launch_cancel.operation_error=instance->launch_error;
  if(instance->monitor&&instance->monitor->mode==1&&instance->monitor->handle==instance->sound_handle){error=ssx3_sound_inherited_handoff_stop_error(&sound->inherited,1,instance->sound_handle,&instance->launch_cancel.operation_error);if(error)goto pending;}}
 if(instance->monitor&&instance->monitor->mode==1&&instance->monitor->handle==instance->sound_handle){
  struct ssx3_sound_monitor_outcome child={0};error=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,instance->sound_handle,0.0f,&child);
  world_monitor_error(&instance->launch_cancel,&child,error);if(!child.backend_completed)goto pending;
 }
 instance->monitor=NULL;
 if(instance->launch_retained.handles||instance->launch_retained.count||instance->launch_retained.cleanup_error){struct ssx3_sound_cancel_outcome child={0};
  error=ssx3_audio_event_retained_abort_continue(sound->process->device.tick.pool,&instance->launch_retained,&child);
  world_child(&instance->launch_cancel,&child);if(!child.completed)goto pending;
 }
 if(instance->launch_phase>=2&&instance->sound_handle>=0){
  struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;if(!pool||!pool->actor){error=EINVAL;goto pending;}
  error=ssx3_native_audio_actor_lock(pool->actor);if(error)goto pending;
  struct ssx3_audio_voice_group *voice=pool_lookup_locked(pool,(uint32_t)instance->sound_handle);
  if(voice)error=ssx3_audio_voice_pool_release_locked(pool,voice);if(!error)instance->sound_handle=-1;
  int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(unlock&&!instance->launch_cancel.cleanup_error)instance->launch_cancel.cleanup_error=unlock;
  if(error)goto pending;
 }
 if(instance->context_pushed){if(sound->inherited.context.depth!=instance->context_frame){error=EBUSY;goto pending;}error=ssx3_sound_context_pop(&sound->inherited.context);if(error)goto pending;instance->context_pushed=0;}
 *out=instance->launch_cancel;out->completed=1;instance->launch_cancel=(struct ssx3_sound_cancel_outcome){0};
 instance->launch_aborting=instance->launch_phase=0;instance->launch_error=0;return out->cleanup_error;
pending:
 *out=instance->launch_cancel;return error?error:EBUSY;
}
int ssx3_world_audio_event_abort(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_world_audio_event_abort_continue(sound,instance,&out);*consumed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
/* 11E78D -> 101BF0: publish the caller's actual listener, gain and optional
 * dynamic position in its nested sound frame before the grouped admission. */
int ssx3_world_audio_group_event_start(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,int32_t event)
{
 int error=actor(sound);if(error)return error;
 if(!instance||!instance->active||instance->property_listener<0){fprintf(stderr,"SOUND_WORLD_LEAF stage=group_admission event=%d instance=%p active=%d listener=%d\n",event,(void *)instance,instance?instance->active:0,instance?instance->property_listener:-1);return EINVAL;}
 instance->grouped=1;
 if(instance->group_aborting||instance->group_retiring)return EBUSY;
 if(instance->group_launch_error)return instance->group_launch_error;
 struct ssx3_sound_context *context=&sound->inherited.context;
 if(!instance->group_launch_phase){
  error=ssx3_sound_context_push(context);if(error)return error;instance->group_context_pushed=1;instance->group_context_frame=context->depth;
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
 if(instance->group_context_pushed){if(context->depth!=instance->group_context_frame)return EBUSY;error=ssx3_sound_context_pop(context);if(error)return instance->group_launch_error=error;instance->group_context_pushed=0;}
 instance->group_launch_phase=0;return 0;
}
int ssx3_world_audio_group_event_abort_continue(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};int error=actor(sound);if(error)return error;if(!instance)return EINVAL;
 if(!instance->group_aborting&&!instance->group_launch_phase&&!instance->group_context_pushed&&!instance->group_launch_error){out->completed=1;return 0;}
 if(!instance->group_aborting){instance->group_aborting=1;instance->group_cancel.operation_error=instance->group_launch_error;}
 if(sound->events.event_groups&&instance->property_listener>=0){
  struct ssx3_world_audio_group_owner *groups=sound->events.event_groups;
  if((size_t)instance->property_listener>=groups->count){
   if(instance->sound_handle>=0||(groups->active_kind&&groups->active_listener==instance->property_listener)){error=EINVAL;goto pending;}
  }else {
   struct ssx3_sound_cancel_outcome child={0};error=ssx3_world_audio_group_abort_add_continue(groups,(unsigned)instance->property_listener,&child);
   world_child(&instance->group_cancel,&child);if(!child.completed)goto pending;
   if(instance->group_launch_phase==2&&instance->sound_handle>=0){
    child=(struct ssx3_sound_cancel_outcome){0};error=ssx3_world_audio_group_remove_continue(groups,instance->sound_handle,0.0f,&child);
    world_child(&instance->group_cancel,&child);if(!child.completed)goto pending;instance->sound_handle=-1;
   }
  }
 }
 if(instance->group_context_pushed){if(sound->inherited.context.depth!=instance->group_context_frame){error=EBUSY;goto pending;}error=ssx3_sound_context_pop(&sound->inherited.context);if(error)goto pending;instance->group_context_pushed=0;}
 *out=instance->group_cancel;out->completed=1;instance->group_cancel=(struct ssx3_sound_cancel_outcome){0};
 instance->group_launch_phase=instance->group_aborting=0;instance->group_launch_error=0;return out->cleanup_error;
pending:
 *out=instance->group_cancel;return error?error:EBUSY;
}
int ssx3_world_audio_group_event_abort(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_world_audio_group_event_abort_continue(sound,instance,&out);*consumed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
static int world_release_instance(struct ssx3_world_audio_instance *v)
{
 if(v->property_source){if(!v->property_source->audio_borrows)return EINVAL;
  --v->property_source->audio_borrows;v->property_source=NULL;}
 if(v->property_object){ssx3_grid_object_property_release(v->property_object);v->property_object=NULL;}
 v->monitor=NULL;v->object=v->source=NULL;v->property_refreshed=0;
 v->pending_a=v->pending_b=0;v->named_bank[0]=0;v->named_load_error=0;v->sound_handle=-1;v->attenuation=-1.0f;v->flag2=0;v->retrigger_pending=0;
 v->launch_phase=v->context_pushed=0;v->launch_error=0;v->group_retiring=0;v->retirement_phase=0;return 0;
}
int ssx3_world_audio_group_event_retire_continue(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};int error=actor(sound);if(error)return error;
 if(!instance||(!instance->active&&!instance->group_retiring))return EINVAL;
 if(!instance->group_retiring){instance->active=0;instance->group_retiring=1;
  instance->retire_cancel.operation_error=instance->group_launch_error?instance->group_launch_error:instance->named_load_error;}
 if(instance->group_launch_phase||instance->group_context_pushed||instance->group_launch_error||instance->group_aborting){
  struct ssx3_sound_cancel_outcome child={0};error=ssx3_world_audio_group_event_abort_continue(sound,instance,&child);
  world_child(&instance->retire_cancel,&child);if(!child.completed)goto pending;
 }
 if(instance->sound_handle>=0){
  if(!sound->events.event_groups){error=ENODATA;goto pending;}
  struct ssx3_sound_cancel_outcome child={0};error=ssx3_world_audio_group_remove_continue(sound->events.event_groups,instance->sound_handle,0.25f,&child);
  world_child(&instance->retire_cancel,&child);if(!child.completed)goto pending;instance->sound_handle=-1;
 }
 error=world_release_instance(instance);if(error)goto pending;
 *out=instance->retire_cancel;out->completed=1;instance->retire_cancel=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;
pending:
 *out=instance->retire_cancel;return error?error:EBUSY;
}
int ssx3_world_audio_group_event_retire(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *instance,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_world_audio_group_event_retire_continue(sound,instance,&out);*consumed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
static int event_retire_continue(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *v,
 struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};int error=0;
 if(!v->active&&!v->group_retiring)return EINVAL;
 if(!v->group_retiring){v->active=0;v->group_retiring=1;v->retirement_phase=0;
  v->retire_cancel.operation_error=v->launch_error?v->launch_error:v->named_load_error;}
 if(v->retirement_phase==0){
  if(v->launch_error||v->context_pushed||v->launch_retained.handles||v->launch_retained.count||v->launch_aborting||(v->launch_phase&&v->launch_phase<3)){
   struct ssx3_sound_cancel_outcome child={0};error=ssx3_world_audio_event_abort_continue(sound,v,&child);
   world_child(&v->retire_cancel,&child);if(!child.completed)goto pending;v->retirement_phase=2;
  }else v->retirement_phase=1;
 }
 if(v->retirement_phase==1){
  if(v->sound_handle!=-9999){struct ssx3_sound_monitor_outcome child={0};
   error=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,v->sound_handle,0.25f,&child);
   world_monitor_error(&v->retire_cancel,&child,error);if(!child.backend_completed)goto pending;
  }
  v->retirement_phase=2;
 }
 error=world_release_instance(v);if(error)goto pending;
 *out=v->retire_cancel;out->completed=1;v->retire_cancel=(struct ssx3_sound_cancel_outcome){0};v->retirement_error=0;return out->cleanup_error;
pending:
 *out=v->retire_cancel;return error?error:EBUSY;
}
static int event_retire(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_instance *v,int *consumed)
{
 *consumed=0;struct ssx3_sound_cancel_outcome out={0};int e=event_retire_continue(sound,v,&out);
 *consumed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_world_audio_group_retire_all_continue(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_process *process,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};int error=actor(sound);if(error)return error;if(!process)return EINVAL;
 if(process->retirement_active)*out=process->retire_out;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 struct ssx3_world_audio_triggers *o=process->published?process->published:process->constructing;
 if(!process->retirement_active){
  process->retirement_active=1;process->retirement_cursor=0;process->retirement_owner=o;
  process->retire_out.operation_error=process->retirement_error;process->retirement_error=0;
  if(o&&o->instances)for(unsigned i=0;i<40;i++){
   struct ssx3_world_audio_instance *v=&o->instances[i];if(!v->group_retiring)continue;
   if(v->retire_cancel.cleanup_error&&!process->retire_out.operation_error)process->retire_out.operation_error=v->retire_cancel.cleanup_error;
   v->retire_cancel.cleanup_error=0;
   if(!v->grouped&&v->retirement_phase==1&&v->sound_handle!=-9999){
    error=ssx3_sound_inherited_handoff_stop_error(&sound->inherited,1,v->sound_handle,&process->retire_out.operation_error);if(error)goto pending;
   }
  }
 }else if(o!=process->retirement_owner){error=EBUSY;goto pending;}
 if(o&&o->instances)while(process->retirement_cursor<40){
  struct ssx3_world_audio_instance *v=&o->instances[process->retirement_cursor];
  if(v->active||v->group_retiring){struct ssx3_sound_cancel_outcome child={0};
   error=v->grouped?ssx3_world_audio_group_event_retire_continue(sound,v,&child):event_retire_continue(sound,v,&child);
   world_child(&process->retire_out,&child);if(!child.completed)goto pending;
  }
  ++process->retirement_cursor;
 }
 process->tick_active=process->tick_cursor=0;*out=process->retire_out;out->completed=1;
 process->retire_out=(struct ssx3_sound_cancel_outcome){0};process->retirement_owner=NULL;
 process->retirement_active=process->retirement_cursor=0;
 atomic_store_explicit(&process->operation_active,0,memory_order_release);return out->cleanup_error;
pending:
 *out=process->retire_out;atomic_store_explicit(&process->operation_active,0,memory_order_release);return error?error:EBUSY;
}
int ssx3_world_audio_group_retire_all(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_process *process,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_world_audio_group_retire_all_continue(sound,process,&out);*consumed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
static int unlaunched_reset(struct ssx3_world_audio_instance *v)
{
 if(!v||!v->active||!v->property_object||!v->property_source||!v->property_source->audio_borrows)return EINVAL;
 if(v->sound_handle!=-1||v->group_retiring||v->retirement_phase||v->retirement_error||v->launch_error||
    (v->launch_phase&&v->launch_phase!=3)||v->context_pushed||v->launch_retained.handles||v->launch_retained.count||
    v->monitor||v->group_launch_phase||v->group_context_pushed||v->group_launch_error)return EBUSY;
 --v->property_source->audio_borrows;v->property_source=NULL;ssx3_grid_object_property_release(v->property_object);v->property_object=NULL;
 v->active=0;v->property_refreshed=0;v->object=v->source=NULL;v->pending_a=v->pending_b=0;
 v->named_bank[0]=0;v->named_load_error=0;v->sound_handle=-1;v->attenuation=-1.0f;v->flag2=0;v->retrigger_pending=0;
 v->launch_phase=0;v->context_pushed=0;v->launch_error=0;v->grouped=0;v->group_retiring=0;v->retirement_phase=0;v->retirement_error=0;
 return 0;
}

static int first_condition_trigger(struct ssx3_world_audio_instance *instance,int *triggered)
{
 *triggered=0;
 if(!instance->property_object||!instance->property_object->actor)return 0;
 float current=0.0f;
 int e=ssx3_grid_actor_audio_phase(instance->property_object->actor,&current);if(e)return e;
 int less=ssx3_native_original_compare_f32(current,instance->attenuation)==SSX3_NUM_LESS;
 if(instance->flag2&&!less){instance->attenuation=current;instance->flag2=0;*triggered=1;return 0;}
 instance->attenuation=current;instance->flag2=(uint8_t)less;return 0;
}
int ssx3_world_audio_group_instance_update(struct ssx3_native_sound_context *sound,struct ssx3_world_audio_process *process,struct ssx3_world_audio_instance *instance)
{
 int error=actor(sound);if(error)return error;
 if(!process||!instance||!instance->active||!instance->property_object)return EINVAL;
 if(process->retirement_active)return EBUSY;
 struct ssx3_world_audio_triggers *owner=process->published;
 if(!owner||!owner->complete||!owner->definitions_available)return ENODATA;
 int32_t index=instance->property_id;if(index<0)return EINVAL;
 const struct ssx3_world_audio_definition *d=(size_t)index<owner->definition_count?&owner->definitions[index]:NULL;
 if(d&&(d->kind!=1&&d->kind!=2&&d->kind!=3&&d->kind!=4))return ENOTSUP;
 if(instance->launch_aborting||instance->group_retiring)return EBUSY;
 if(instance->launch_error)return instance->launch_error;
 if(instance->group_launch_error)return instance->group_launch_error;
 if(instance->sound_handle==-1){
  if(instance->group_launch_phase)return ssx3_world_audio_group_event_start(sound,instance,instance->pending_b);
  if(instance->launch_phase&&instance->launch_phase<3)return ssx3_world_audio_event_start(sound,instance,instance->pending_a,instance->pending_b);
  int grouped=0;
  if(d&&(d->kind==1||d->kind==2)){
   if(d->kind==2){
    if(!sound->process->random)return ENODATA;
    int32_t probe_type=0,probe_id=0;int probe_found=0;
    int e=ssx3_world_audio_resolve_definition(owner,index,sound->process->random,&probe_type,&probe_id,&probe_found);
    if(e)return e;
    grouped=probe_found&&probe_type==5;
   }else grouped=d->effect_type==5;
  }
  instance->grouped=(uint8_t)grouped;
  if(!instance->grouped){
   for(unsigned i=0;i<40;i++){struct ssx3_world_audio_instance *other=&owner->instances[i];
    if(other!=instance&&other->active&&other->property_object==instance->property_object&&other->property_shape_index==instance->property_shape_index)
     return unlaunched_reset(instance);
   }
  }
  if(!d)return unlaunched_reset(instance);
  int32_t effect_type=0,effect_id=0;int found=0,special_handled=0;
  if(d->kind==4){
   if(index==77){
    struct ssx3_native_game_process_context *game=ssx3_native_game_process_current();
    if(!game||!game->gameplay||!game->gameplay->players||!sound->process->services)return ENODATA;
    struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
    int e=ssx3_game_services_player_state_borrow_marshaled(sound->process->services,&characters,&data);if(e)return e;
    struct ssx3_player_reset_services services={.module=game->gameplay,.players=game->gameplay->players,.characters=characters,.service_data=data};
    e=ssx3_sound_special77(sound,&services,instance->property_listener,&found);if(e)return e;
    special_handled=1;
   }
  }else {
   if(d->kind==2&&!sound->process->random)return ENODATA;
   int e=ssx3_world_audio_resolve_definition(owner,index,sound->process->random,&effect_type,&effect_id,&found);if(e)return e;
  }
  instance->pending_a=effect_type;instance->pending_b=effect_id;
  if(!found)return unlaunched_reset(instance);
  if(special_handled){instance->sound_handle=-9999;return 0;}
  int bank_result=-1;
  if(effect_type==3){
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
   if(reject)return unlaunched_reset(instance);
   if(!instance->named_bank[0]){
    if(d->kind!=3)return unlaunched_reset(instance);
    memcpy(instance->named_bank,d->name,sizeof instance->named_bank);
   }
   if(instance->named_load_error)return instance->named_load_error;
   e=ssx3_native_sound_context_world_bank(sound,instance->named_bank,&bank_result);if(e)return instance->named_load_error=e;
  }
  if(d->primary_condition==1&&!ssx3_world_audio_object_selected(owner,instance->property_object))return unlaunched_reset(instance);
  if(effect_type==3&&bank_result!=1)return 0;
  if(d->first_condition==1){
   int triggered=0;int e=first_condition_trigger(instance,&triggered);if(e)return e;
   if(!triggered){instance->sound_handle=-9999;return 0;}
  }
  if(instance->grouped)return ssx3_world_audio_group_event_start(sound,instance,effect_id);
  return ssx3_world_audio_event_start(sound,instance,effect_type,effect_id);
 }
 if(!d)return ENOTSUP;
 if(instance->launch_phase&&instance->launch_phase<3)return ssx3_world_audio_event_start(sound,instance,instance->pending_a,instance->pending_b);
 if(d->first_condition==1){
  int triggered=instance->retrigger_pending!=0;
  if(!triggered){int e=first_condition_trigger(instance,&triggered);if(e)return e;}
  if(triggered){
   instance->retrigger_pending=1;
   if(instance->sound_handle!=-9999){
    struct ssx3_sound_monitor_outcome child={0};
    int e=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,instance->sound_handle,0.1f,&child);
    if(child.consumed_error)return child.consumed_error;
    if(!child.backend_completed)return e?e:EBUSY;
    if(e)return e;
    instance->sound_handle=-9999;instance->monitor=NULL;
   }
   instance->retrigger_pending=0;instance->launch_phase=0;
   return ssx3_world_audio_event_start(sound,instance,instance->pending_a,instance->pending_b);
  }
 }
 if(!instance->grouped){
  if(instance->sound_handle==-9999)return 0;
  struct ssx3_sound_bank_monitor *monitor=NULL;
  int e=ssx3_sound_inherited_find_monitor(&sound->inherited,1,instance->sound_handle,&monitor);if(e)return e;
  if(monitor){uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(instance->property_strength,127.0f));
   int32_t volume;memcpy(&volume,&bits,4);monitor->volume=volume;}
  return 0;
 }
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
 if(process->retirement_active){error=EBUSY;goto done;}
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
