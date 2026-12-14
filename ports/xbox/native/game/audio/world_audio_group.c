#include "audio/world_audio_group.h"
#include "audio/sound_process.h"
#include "audio/sound_inherited.h"
#include "services/renderer_numeric.h"
#include "audio/audio_voice_pool.h"
#include "audio/audio_event.h"
#include "audio/audio_voice_pool_actor.h"
#include "services/game_random.h"
#include "services/process_callbacks.h"
#include "services/game_process_context.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_sound_view.h"
#include "audio/sound_spatial.h"
#include "player/player_owner.h"
#include "physics/player_contact_physics.h"
#include <errno.h>
#include <fenv.h>
#include <stdlib.h>
#include <string.h>
static int source_actor(struct ssx3_native_sound_context *sound)
{
 if(!sound||!sound->process||!sound->process->callbacks)return EINVAL;
 return ssx3_process_callbacks_is_actor(sound->process->callbacks)?0:EPERM;
}

static void destroy_group_owner(void *receiver)
{
 struct ssx3_world_audio_group_owner *owner=receiver;
 free(owner->groups);free(owner);
}
int ssx3_world_audio_group_construct(struct ssx3_world_audio_group_owner **out,
 struct ssx3_native_sound_context *sound,size_t count,int32_t bank)
{
 if(!out||*out||!sound||!count||count>2||bank<0||(size_t)bank>=sound->inherited.effects.count)return EINVAL;
 int actor=source_actor(sound);if(actor)return actor;
 struct ssx3_world_audio_group_owner *owner=calloc(1,sizeof *owner);if(!owner)return ENOMEM;
 owner->attachment_owner=(struct ssx3_sound_attachment_owner){1,destroy_group_owner,owner};
 *out=owner;owner->sound=sound;owner->count=count;owner->active_listener=-1;
 owner->groups=calloc(count,sizeof *owner->groups);if(!owner->groups)return ENOMEM;
 for(size_t i=0;i<count;i++){
  struct ssx3_world_audio_group *g=&owner->groups[i];
  g->owner=owner;
  g->position.owner=&owner->attachment_owner;g->position.vector=g->position.values;
  g->midi_handle=-1;g->midi_bank_slot=-1;g->bank=bank;g->viewport=-1;g->profile=3;g->retiring_member=g->retiring_cluster=-1;
  g->adding_member=g->adding_cluster=-1;
  for(unsigned j=0;j<3;j++){
   g->clusters[j].event=g->clusters[j].handle=-1;
   g->clusters[j].position.owner=&owner->attachment_owner;
   g->clusters[j].position.vector=g->clusters[j].position.values;
  }
  for(unsigned j=0;j<15;j++)g->members[j].cluster=-1;
 }
 return 0;
}
/* 100BE0 -> 1007C0. The Source monitor owns the attachment loan which
 * keeps this group allocation alive for the duration of the callback. */
static struct ssx3_sound_monitor_callback_result callback_result(int error,unsigned completed)
{return (struct ssx3_sound_monitor_callback_result){error,completed};}
static struct ssx3_sound_monitor_callback_result group_monitor_update(void *receiver,struct ssx3_sound_bank_monitor *monitor,float elapsed)
{
 struct ssx3_world_audio_group *g=receiver;
 if(!g||!g->owner||!monitor)return callback_result(EINVAL,0);
 struct ssx3_native_sound_context *sound=g->owner->sound;
 if(!sound)return callback_result(EINVAL,0);
 if(monitor->handle<0){struct ssx3_sound_monitor_outcome outcome={0};
  /* FE8B0 acts on this exact cell. It may release the final attachment
   * loan, so do not touch the receiver after the reset returns. */
  int error=ssx3_sound_monitor_reset(&sound->inherited,monitor,&outcome);
  return callback_result(error,(unsigned)outcome.backend_completed);
 }
 if(!g->bend_pending){
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(g->fade,0.0f);
  /*1007E5 TEST AH,41 /JNP skips ordered LESS/EQUAL; unordered enters. */
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)return callback_result(0,1);
  if(g->profile<0||g->profile>=3||!sound->events.crowd.complete)return callback_result(ENODATA,0);
  struct ssx3_world_crowd_profile *p=&sound->events.crowd.profiles[g->profile];
  g->fade=ssx3_native_original_sub_f32(g->fade,elapsed);
  int32_t bend=64;
  if(ssx3_native_original_compare_f32(g->fade,p->decay)==SSX3_NUM_GREATER){
   double v=ssx3_native_pc24_sub_extended(g->fade,p->decay);
   v=ssx3_native_pc24_subtract_reverse_memory(v,p->attack);
   v=ssx3_native_pc24_mul_extended(v,p->max_bend);
   v=ssx3_native_pc24_divide_memory(v,p->attack);
   uint32_t bits=ssx3_native_pc24_integer_low_word(v)+64u;memcpy(&bend,&bits,4);
  }else if(ssx3_native_original_compare_f32(g->fade,0.0f)==SSX3_NUM_GREATER){
   double v=ssx3_native_pc24_mul_pair_extended(g->fade,p->max_bend);
   v=ssx3_native_pc24_divide_memory(v,p->decay);
   uint32_t bits=ssx3_native_pc24_integer_low_word(v)+64u;memcpy(&bend,&bits,4);
  }
  g->bend_monitor=monitor;g->bend_value=bend;g->bend_pending=1;
 }else if(g->bend_monitor!=monitor)return callback_result(EBUSY,0);
 struct ssx3_audio_voice_pool *pool=sound->inherited.effects.voices;
 if(!pool||!pool->actor)return callback_result(ENODEV,0);
 int error=ssx3_native_audio_actor_lock(pool->actor);if(error)return callback_result(error,0);
 int32_t ignored;error=ssx3_audio_voice_pool_set_bend_locked(pool,(uint32_t)monitor->handle,g->bend_value,&ignored);
 if(!error){g->bend_pending=0;g->bend_monitor=NULL;}
 int unlock=ssx3_native_audio_actor_unlock(pool->actor);return callback_result(error?error:unlock,!error);
}
/* 101610. The position is the actual caller-frame loan and volume is copied. A
 * group owns the member before starting a newly allocated cluster; native
 * failures retain that prefix and the in-progress sound frame for cleanup. */
int ssx3_world_audio_group_add(struct ssx3_world_audio_group_owner *owner,unsigned listener,
 struct ssx3_sound_context_attachment *position,int32_t volume,int32_t event,int32_t *handle)
{
 if(!owner||!owner->sound||!owner->sound->process||!owner->groups||listener>=owner->count||!handle)return EINVAL;
 int actor=source_actor(owner->sound);if(actor)return actor;
 if(owner->closing)return EBUSY;
 *handle=-1;struct ssx3_native_sound_context *sound=owner->sound;
 if(sound->inherited.context.depth<0||sound->inherited.context.depth>=4)return EINVAL;
 struct ssx3_world_audio_group *g=&owner->groups[listener];
 if(owner->active_kind&&(owner->active_kind!=1||owner->active_listener!=(int32_t)listener))return EBUSY;
 if(g->retire_phase||g->bend_pending||g->midi_phase||g->stop_pending)return EBUSY;
 if(g->add_aborting)return EBUSY;
 if(g->add_error)return g->add_error;
 if(!g->add_phase){
  if(g->count>=15)return 0;
  if(!position)return 0;
  if(!position->vector)return EINVAL;
  unsigned member;for(member=0;member<15&&g->members[member].position;member++);
  if(member==15)return EINVAL;
  unsigned cluster;for(cluster=0;cluster<3;cluster++)if(g->clusters[cluster].event==event)break;
  int matched=cluster<3;
  if(!matched){
   cluster=0;
   while(cluster<3&&g->clusters[cluster].count)++cluster;
   if(cluster==3)return ENOSPC;
  }
  int error=ssx3_sound_attachment_owner_retain(position->owner);if(error)return error;
  struct ssx3_world_audio_group_member *m=&g->members[member];
  m->position=position;m->position_owner=position->owner;m->volume=volume;m->cluster=(int32_t)cluster;
  struct ssx3_world_audio_group_cluster *c=&g->clusters[cluster];
  if(!g->count){g->viewport=sound->inherited.context.viewport[sound->inherited.context.depth];
   g->volume_control=sound->inherited.context.volume_control[sound->inherited.context.depth];
   memcpy(g->position.values,position->vector,sizeof g->position.values);}
  ++g->count;g->adding_member=(int32_t)member;g->adding_cluster=(int32_t)cluster;
  ++c->count;if(matched){*handle=(int32_t)((member<<8)|listener);g->adding_member=g->adding_cluster=-1;return 0;}
  c->event=event;c->handle=-1;c->monitor=NULL;memcpy(c->position.values,position->vector,sizeof c->position.values);
  ++g->cluster_count;g->add_phase=1;owner->active_kind=1;owner->active_listener=(int32_t)listener;
 }
 struct ssx3_world_audio_group_member *m=&g->members[g->adding_member];
 struct ssx3_world_audio_group_cluster *c=&g->clusters[g->adding_cluster];
 if(m->position!=position||m->volume!=volume||c->event!=event)return EBUSY;
 struct ssx3_sound_context *context=&sound->inherited.context;
 if(g->add_phase==1){
  int error=ssx3_sound_context_push(context);if(error)return error;g->context_pushed=1;
  int frame=context->depth;g->context_frame=frame;context->attachment[frame]=&c->position;
  g->launch_volume=g->restarting?g->restart_volume:volume;
  /* FF870 saves the original gain, then mutes this attached lower voice. */
  context->base_volume[frame]=0;context->current[frame].layer.volume=0;context->external_volume[frame]=1;
  context->close_on_end[frame]=0;context->viewport[frame]=g->viewport;context->volume_control[frame]=g->volume_control;
  context->frame_control[frame]=(struct ssx3_sound_monitor_callback){group_monitor_update,g};
  g->add_phase=2;
 }
 if(g->add_phase==2){
  if(g->bank<0||(size_t)g->bank>=sound->inherited.effects.count)return g->add_error=EINVAL;
  struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[g->bank];
  int32_t slot=effect->state==1?effect->bank_slot:-1;
  struct ssx3_audio_event_result result=ssx3_audio_event_start(&sound->process->device.banks,
   sound->process->device.tick.pool,&sound->process->device.notifications,&sound->process->device.random,
   (int16_t)slot,(size_t)event,&context->current[context->depth]);
  c->handle=result.game_result;g->add_phase=3;
  if(result.native_error||result.partial)return g->add_error=result.native_error?result.native_error:EIO;
 }
 if(g->add_phase==3){
  struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[g->bank];
  int32_t slot=effect->state==1?effect->bank_slot:-1;
  int error=ssx3_sound_monitor_open_effect(&sound->inherited,c->handle,slot,event,g->launch_volume,&c->monitor);
  if(error)return g->add_error=error;g->add_phase=4;
 }
 if(g->context_pushed){if(context->depth!=g->context_frame)return EBUSY;int error=ssx3_sound_context_pop(context);if(error)return g->add_error=error;g->context_pushed=0;}
 *handle=(g->adding_member<<8)|(int32_t)listener;
 g->adding_member=g->adding_cluster=-1;g->add_phase=0;owner->active_kind=0;owner->active_listener=-1;return 0;
}
static void group_child(struct ssx3_sound_cancel_outcome *parent,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!parent->operation_error)parent->operation_error=child->operation_error;
 if(child->cleanup_error&&!parent->cleanup_error)parent->cleanup_error=child->cleanup_error;
}
static void group_monitor_error(struct ssx3_sound_cancel_outcome *state,const struct ssx3_sound_monitor_outcome *child,int error)
{
 if(child->consumed_error&&!state->cleanup_error)state->cleanup_error=child->consumed_error;
 if(child->backend_completed&&error&&!state->cleanup_error)state->cleanup_error=error;
}
int ssx3_world_audio_group_abort_add_continue(struct ssx3_world_audio_group_owner *owner,unsigned listener,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!owner||!owner->sound||!owner->groups||listener>=owner->count)return EINVAL;
 int error=source_actor(owner->sound);if(error)return error;
 struct ssx3_world_audio_group *g=&owner->groups[listener];
 if(!g->add_phase){out->completed=1;return 0;}
 struct ssx3_native_sound_context *sound=owner->sound;
 struct ssx3_world_audio_group_cluster *c=&g->clusters[g->adding_cluster];
 if(!g->add_aborting){
  g->add_aborting=1;g->add_cancel.operation_error=g->add_error;
  if(c->monitor&&c->monitor->mode==1&&c->monitor->handle==c->handle){error=ssx3_sound_inherited_handoff_stop_error(&sound->inherited,1,c->handle,&g->add_cancel.operation_error);if(error)goto pending;}
 }
 if(g->add_phase<5){
  if(c->monitor&&c->monitor->mode==1&&c->monitor->handle==c->handle){
   struct ssx3_sound_monitor_outcome child={0};error=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,c->handle,0.0f,&child);
   group_monitor_error(&g->add_cancel,&child,error);if(!child.backend_completed)goto pending;
  }
  c->monitor=NULL;
  if(c->handle>=0){
   struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;if(!pool||!pool->actor){error=EINVAL;goto pending;}
   error=ssx3_native_audio_actor_lock(pool->actor);if(error)goto pending;
   struct ssx3_audio_voice_group *voice=pool_lookup_locked(pool,(uint32_t)c->handle);
   if(voice)error=ssx3_audio_voice_pool_release_locked(pool,voice);
   if(!error)c->handle=-1;
   int unlock=ssx3_native_audio_actor_unlock(pool->actor);
   if(unlock&&!g->add_cancel.cleanup_error)g->add_cancel.cleanup_error=unlock;
   if(error)goto pending;
  }
  if(g->context_pushed){if(sound->inherited.context.depth!=g->context_frame){error=EBUSY;goto pending;}error=ssx3_sound_context_pop(&sound->inherited.context);if(error)goto pending;g->context_pushed=0;}
  g->add_phase=5;
 }
 {struct ssx3_sound_cancel_outcome child={0};
  error=ssx3_world_audio_group_remove_continue(owner,(g->adding_member<<8)|(int32_t)listener,0.0f,&child);
  group_child(&g->add_cancel,&child);if(!child.completed)goto pending;}
 *out=g->add_cancel;out->completed=1;g->add_cancel=(struct ssx3_sound_cancel_outcome){0};
 g->add_error=0;g->add_phase=g->add_aborting=0;g->adding_member=g->adding_cluster=-1;
 owner->active_kind=0;owner->active_listener=-1;return out->cleanup_error;
pending:
 *out=g->add_cancel;return error?error:EBUSY;
}
int ssx3_world_audio_group_abort_add(struct ssx3_world_audio_group_owner *owner,unsigned listener,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_world_audio_group_abort_add_continue(owner,listener,&out);*consumed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
/* 100580/100690 select a real loaded profile cue and 1024E0 starts the
 * corresponding MIDI owner. The caller chooses the source cue family. */
int ssx3_world_audio_group_play(struct ssx3_world_audio_group_owner *owner,unsigned listener,unsigned profile,unsigned cue_kind)
{
 if(!owner||!owner->sound||!owner->sound->process||!owner->groups||listener>=owner->count||profile>=3||cue_kind>=3)return EINVAL;
 if(cue_kind==2)return ENOTSUP; /* 10149B needs the real 10FE20 player result. */
 int actor=source_actor(owner->sound);if(actor)return actor;
 if(owner->closing)return EBUSY;
 struct ssx3_native_sound_context *sound=owner->sound;struct ssx3_world_audio_group *g=&owner->groups[listener];
 if(owner->active_kind&&(owner->active_kind!=2||owner->active_listener!=(int32_t)listener))return EBUSY;
 if(g->play_aborting||g->retire_phase||g->add_phase||g->bend_pending||g->stop_pending||g->midi_error)return g->midi_error?g->midi_error:EBUSY;
 if(g->midi_phase&&(g->profile!=(int32_t)profile||g->midi_kind!=cue_kind))return EBUSY;
 if(!g->midi_phase){
  if(ssx3_native_original_compare_f32(g->fade,0.25f)==SSX3_NUM_GREATER)g->fade=0.25f;
  g->state=0;g->midi_bank_slot=-1;g->midi_start_attempted=0;
  if(g->midi_handle>=0){struct ssx3_sound_monitor_outcome outcome={0};
   int error=ssx3_sound_inherited_stop_monitor(&sound->inherited,2,g->midi_handle,0.0f,&outcome);
   if(error&&!outcome.backend_completed)return error;
   g->midi_handle=-1;g->midi_monitor=NULL;if(error)return g->midi_error=error;
  }
  if(!g->count)return 0;
  if(!sound->events.crowd.complete||!sound->process->random)return ENODATA;
  struct ssx3_world_crowd_profile *p=&sound->events.crowd.profiles[profile];
  g->profile=(int32_t)profile;g->midi_kind=cue_kind;g->fade=ssx3_native_original_add_f32(p->decay,p->attack);
  size_t count=p->cue_count[cue_kind];if(!count)return 0;
  g->midi_cue=&p->cues[cue_kind][ssx3_game_random_next(sound->process->random)%count];
  g->midi_phase=1;owner->active_kind=2;owner->active_listener=(int32_t)listener;
 }
 struct ssx3_sound_context *context=&sound->inherited.context;
 if(g->midi_phase==1){int error=ssx3_sound_context_push(context);if(error)return error;g->midi_context_pushed=1;g->midi_context_frame=context->depth;
  int frame=context->depth;context->attachment[frame]=&g->position;context->viewport[frame]=g->viewport;context->volume_control[frame]=g->volume_control;
  context->external_volume[frame]=1;g->midi_volume=g->volume;context->base_volume[frame]=g->midi_volume;
  int32_t volume=g->volume<0?0:g->volume>=127?127:g->volume;
  context->current[frame].layer.volume=(int8_t)volume;g->midi_phase=2;
 }
 if(g->midi_phase==2){
  /* 1024E0 resets the current volume when a real position is attached. */
  context->base_volume[context->depth]=0;context->current[context->depth].layer.volume=0;
  g->midi_handle=-1;
  if(g->bank>=0&&(size_t)g->bank<sound->inherited.effects.count){
   struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[g->bank];
   if(effect->state==1&&context->radius[context->depth]==0){
    g->midi_bank_slot=effect->bank_slot;g->midi_start_attempted=1;
    int error=ssx3_sound_midi_start(&sound->events.midi_tick,&sound->events.crowd,g->midi_cue,
     (int16_t)g->midi_bank_slot,-1,&context->current[context->depth],&g->midi_handle);
    g->midi_phase=3;if(error)return g->midi_error=error;
   }else g->midi_phase=3;
  }else g->midi_phase=3;
 }
 if(g->midi_phase==3){struct ssx3_sound_group_monitor_binding binding;
  int error=ssx3_sound_midi_monitor_binding(&sound->events.midi_tick,&binding);if(error)return g->midi_error=error;
  if(g->midi_start_attempted)binding.recipe=(struct ssx3_sound_midi_recipe){&sound->events.crowd,g->midi_cue,(int16_t)g->midi_bank_slot,-1};
  error=ssx3_sound_monitor_open_group(&sound->inherited,g->midi_handle,&binding,g->midi_volume,&g->midi_monitor);
  if(error)return g->midi_error=error;g->midi_phase=4;
 }
 if(g->midi_context_pushed){if(context->depth!=g->midi_context_frame)return EBUSY;int error=ssx3_sound_context_pop(context);if(error)return g->midi_error=error;g->midi_context_pushed=0;}
 g->action=cue_kind==1?-1-(int32_t)profile:(int32_t)profile+1;g->midi_cue=NULL;g->midi_phase=0;owner->active_kind=0;owner->active_listener=-1;return 0;
}
int ssx3_world_audio_group_abort_play_continue(struct ssx3_world_audio_group_owner *owner,unsigned listener,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!owner||!owner->sound||!owner->groups||listener>=owner->count)return EINVAL;
 int error=source_actor(owner->sound);if(error)return error;
 struct ssx3_world_audio_group *g=&owner->groups[listener];struct ssx3_native_sound_context *sound=owner->sound;
 if(!g->play_aborting){g->play_aborting=1;g->play_cancel.operation_error=g->midi_error;
  if(g->midi_phase&&g->midi_monitor&&g->midi_monitor->mode==2&&g->midi_monitor->handle==g->midi_handle){error=ssx3_sound_inherited_handoff_stop_error(&sound->inherited,2,g->midi_handle,&g->play_cancel.operation_error);if(error)goto pending;}}
 if(g->midi_phase){
  if(g->midi_monitor&&g->midi_monitor->mode==2&&g->midi_monitor->handle==g->midi_handle){
   struct ssx3_sound_monitor_outcome child={0};error=ssx3_sound_inherited_stop_monitor(&sound->inherited,2,g->midi_handle,0.0f,&child);
   group_monitor_error(&g->play_cancel,&child,error);if(!child.backend_completed)goto pending;
  }
  g->midi_monitor=NULL;
  if(g->midi_handle>=0){struct ssx3_sound_group_monitor_binding binding;
   error=ssx3_sound_midi_monitor_binding(&sound->events.midi_tick,&binding);if(error)goto pending;
   struct ssx3_audio_voice_pool *pool=sound->inherited.effects.voices;if(!pool||!pool->actor){error=ENODEV;goto pending;}
   error=ssx3_native_audio_actor_lock(pool->actor);if(error)goto pending;int32_t ignored;
   error=binding.ops->stop_locked(binding.receiver,g->midi_handle,&ignored);if(!error)g->midi_handle=-1;
   int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(unlock&&!g->play_cancel.cleanup_error)g->play_cancel.cleanup_error=unlock;
   if(error)goto pending;
  }
  if(g->midi_context_pushed){if(sound->inherited.context.depth!=g->midi_context_frame){error=EBUSY;goto pending;}error=ssx3_sound_context_pop(&sound->inherited.context);if(error)goto pending;g->midi_context_pushed=0;}
  g->midi_phase=0;g->midi_cue=NULL;owner->active_kind=0;owner->active_listener=-1;
 }
 *out=g->play_cancel;out->completed=1;g->play_cancel=(struct ssx3_sound_cancel_outcome){0};g->play_aborting=0;g->midi_error=0;g->update_midi_launching=0;return out->cleanup_error;
pending:
 *out=g->play_cancel;return error?error:EBUSY;
}
int ssx3_world_audio_group_abort_play(struct ssx3_world_audio_group_owner *owner,unsigned listener,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_world_audio_group_abort_play_continue(owner,listener,&out);*consumed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_world_audio_group_stop_action_continue(struct ssx3_world_audio_group_owner *owner,unsigned listener,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!owner||!owner->sound||!owner->groups||listener>=owner->count)return EINVAL;
 int error=source_actor(owner->sound);if(error)return error;
 struct ssx3_world_audio_group *g=&owner->groups[listener];*out=g->stop_out;
 if(owner->active_kind||g->retire_phase||g->bend_pending)return EBUSY;
 if(g->midi_error){out->operation_error=g->midi_error;return g->midi_error;}
 if(g->state==2&&!g->stop_pending){
  if(ssx3_native_original_compare_f32(g->fade,0.25f)==SSX3_NUM_GREATER)g->fade=0.25f;
  g->state=0;if(g->midi_handle>=0)g->stop_pending=1;
 }
 if(g->stop_pending){struct ssx3_sound_monitor_outcome child={0};
  error=ssx3_sound_inherited_stop_monitor(&owner->sound->inherited,2,g->midi_handle,0.0f,&child);
  group_monitor_error(&g->stop_out,&child,error);
  if(!child.backend_completed){*out=g->stop_out;return error?error:EBUSY;}
  g->midi_handle=-1;g->midi_monitor=NULL;g->stop_pending=0;
 }
 g->state=0;*out=g->stop_out;out->completed=1;g->stop_out=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;
}
int ssx3_world_audio_group_stop_action(struct ssx3_world_audio_group_owner *owner,unsigned listener)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_world_audio_group_stop_action_continue(owner,listener,&out);return out.completed&&out.operation_error?out.operation_error:e;}
/* 100330 splits the low-byte listener and high-byte member. 100150 first
 * consumes the member, then retires a cluster and finally the group MIDI
 * player only when their actual reference counts reach zero. */
int ssx3_world_audio_group_set_volume(struct ssx3_world_audio_group_owner *owner,int32_t handle,int32_t volume)
{
 if(!owner||!owner->groups)return EINVAL;if(handle<0)return 0;
 int actor=source_actor(owner->sound);if(actor)return actor;
 if(owner->closing)return EBUSY;
 unsigned listener=(unsigned)handle&255u,member=(unsigned)handle>>8;
 if(listener>=owner->count||member>=15)return EINVAL;
 struct ssx3_world_audio_group *g=&owner->groups[listener];
 if(owner->active_kind)return EBUSY;
 if(g->add_phase||g->retire_phase||g->midi_phase||g->bend_pending)return EBUSY;
 if(g->members[member].position)g->members[member].volume=volume;return 0;
}
static int32_t add_i32(int32_t a,int32_t b)
{uint32_t bits=(uint32_t)a+(uint32_t)b;int32_t out;memcpy(&out,&bits,4);return out;}
static int32_t mul_i32(int32_t a,int32_t b)
{uint32_t bits=(uint32_t)a*(uint32_t)b;int32_t out;memcpy(&out,&bits,4);return out;}
static int32_t sar12(int32_t v)
{uint32_t u=(uint32_t)v;uint32_t r=(u>>12)|((u&UINT32_C(0x80000000))?UINT32_C(0xfff00000):0u);int32_t out;memcpy(&out,&r,4);return out;}
/* 10FE20: classify airborne player trick tier for crowd air-tier MIDI cues.
 * Leaves pitch/volume scales at their incoming 0x1000 default. */
static int eval_group_air_tier(struct ssx3_native_sound_context *sound,int32_t viewport,
 int32_t *pitch_scale,int32_t *vol_scale,int32_t *tier_out)
{
 (void)pitch_scale;(void)vol_scale;
 struct ssx3_native_game_process_context *game=ssx3_native_game_process_current();
 if(!game||!game->gameplay||!game->gameplay->players)return ENODATA;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
 int error=ssx3_native_gameplay_sound_view(game->gameplay,&views,&replay);if(error)return error;
 (void)views;struct ssx3_player *player=NULL;
 error=ssx3_sound_select_player(game->gameplay->players,replay?*replay:15,viewport,&player);if(error)return error;
 if(!player)return ENODATA;
 if(player->physics.mode!=1){*tier_out=3;return 0;}
 if(viewport<0||viewport>=2)return ERANGE;
 float score=sound->player_trick_score[viewport];
 const struct ssx3_player_contact_physics *contact=player->contact_physics;
 if(!contact)return ENODATA;
 if(contact->state!=1&&contact->state!=3){*tier_out=3;return 0;}
 float diff=ssx3_native_original_sub_f32(contact->depth,contact->depth_reference);
 enum ssx3_numeric_order depth_order=ssx3_native_original_compare_f32(diff,3.0f);
 if(depth_order!=SSX3_NUM_LESS&&depth_order!=SSX3_NUM_EQUAL){*tier_out=3;return 0;}
 if(ssx3_native_original_compare_f32(score,0.0f)!=SSX3_NUM_GREATER){*tier_out=3;return 0;}
 if(ssx3_native_original_compare_f32(score,0.25f)==SSX3_NUM_LESS){*tier_out=0;return 0;}
 if(ssx3_native_original_compare_f32(score,0.5f)==SSX3_NUM_LESS){*tier_out=1;return 0;}
 *tier_out=2;return 0;
}
static void weighted_position(float out[4],const float in[4],int32_t incoming,int32_t previous)
{
 float numerator=ssx3_native_original_i32_f32(incoming);
 float denominator=ssx3_native_original_i32_f32(add_i32(previous,incoming));
 float ratio=ssx3_native_original_div_f32(numerator,denominator);
 for(unsigned axis=0;axis<3;axis++){
  double v=ssx3_native_pc24_sub_extended(in[axis],out[axis]);
  v=ssx3_native_pc24_mul_extended(v,ratio);
  v=ssx3_native_pc24_add_memory_extended(v,out[axis]);out[axis]=ssx3_native_pc24_store_extended(v);
 }
}
/* 100D40 first copies the member inputs and produces the weighted aggregate
 * in source order. The captured values survive a native effect continuation. */
static int group_aggregate(struct ssx3_world_audio_group *g)
{
 unsigned first=0;while(first<15&&!g->members[first].position)first++;
 if(first==15||g->count<=0)return EINVAL;
 int32_t maximum=g->members[first].volume,extra=0;
 int32_t cluster_max[3]={0},cluster_extra[3]={0};
 memset(g->update_clusters,0,sizeof g->update_clusters);
 for(unsigned i=0;i<3;i++)g->update_cluster_member[i]=-1;
 struct ssx3_world_audio_group_member *m=&g->members[first];
 if(m->cluster<0||m->cluster>=3)return EINVAL;
 memcpy(g->update_position,m->position->vector,sizeof g->update_position);
 memcpy(g->update_clusters[m->cluster],m->position->vector,sizeof g->update_clusters[0]);
 cluster_max[m->cluster]=maximum;g->update_cluster_member[m->cluster]=(int32_t)first;
 int seen=1;
 for(unsigned i=first+1;i<15&&seen<g->count;i++){
  m=&g->members[i];if(!m->position)continue;
  if(m->cluster<0||m->cluster>=3)return EINVAL;unsigned c=(unsigned)m->cluster;
  weighted_position(g->update_position,m->position->vector,m->volume,maximum);
  if(m->volume>maximum){extra=add_i32(extra,maximum>>2);maximum=m->volume;}
  else extra=add_i32(extra,m->volume>>2);
  if(g->cluster_count>1){weighted_position(g->update_clusters[c],m->position->vector,m->volume,cluster_max[c]);
   if(m->volume>cluster_max[c]){cluster_extra[c]=add_i32(cluster_extra[c],cluster_max[c]>>2);cluster_max[c]=m->volume;}
   else cluster_extra[c]=add_i32(cluster_extra[c],m->volume>>2);}
  if(g->update_cluster_member[c]<0)g->update_cluster_member[c]=(int32_t)i;
  ++seen;
 }
 if(seen!=g->count)return EINVAL;
 g->update_volume=add_i32(maximum,extra);
 for(unsigned c=0;c<3;c++)g->update_cluster_volume[c]=add_i32(cluster_max[c],cluster_extra[c]);
 return 0;
}
int ssx3_world_audio_group_update(struct ssx3_world_audio_group_owner *owner,unsigned listener)
{
 if(!owner||!owner->sound||!owner->groups||listener>=owner->count)return EINVAL;
 int actor=source_actor(owner->sound);if(actor)return actor;
 if(owner->closing)return EBUSY;
 struct ssx3_world_audio_group *g=&owner->groups[listener];
 if(g->retire_phase||g->bend_pending||g->stop_pending||
    (g->midi_phase&&!(g->update_phase==3&&g->update_midi_launching)))return EBUSY;
 if(!g->update_phase){
  if(owner->active_kind)return EBUSY;if(!g->count)return 0;
  int error=group_aggregate(g);if(error)return error;
  g->update_cursor=0;g->update_phase=1;g->update_midi_launching=0;
  owner->active_kind=3;owner->active_listener=(int32_t)listener;
 }else if(owner->active_listener!=(int32_t)listener||
  (owner->active_kind!=3&&!(owner->active_kind==1&&g->restarting)&&
   !(owner->active_kind==2&&g->update_midi_launching)))return EBUSY;
 while(g->update_phase==1&&g->update_cursor<3){
  unsigned cindex=g->update_cursor;struct ssx3_world_audio_group_cluster *c=&g->clusters[cindex];
  if(!c->count||c->handle<0){++g->update_cursor;continue;}
  int32_t value=g->cluster_count==1?g->update_volume:g->update_cluster_volume[cindex];
  if(g->cluster_count==1)memcpy(c->position.values,g->update_position,sizeof c->position.values);
  else memcpy(c->position.values,g->update_clusters[cindex],sizeof c->position.values);
  if(!g->restarting){struct ssx3_sound_bank_monitor *monitor=NULL;
   int error=ssx3_sound_inherited_find_monitor(&owner->sound->inherited,1,c->handle,&monitor);if(error)return error;
   if(monitor){monitor->volume=value;++g->update_cursor;continue;}
   int32_t member=g->update_cluster_member[cindex];if(member<0||member>=15)return EINVAL;
   g->adding_member=member;g->adding_cluster=(int32_t)cindex;g->restart_volume=value;
   g->restarting=1;g->add_phase=1;owner->active_kind=1;
  }
  struct ssx3_world_audio_group_member *member=&g->members[g->adding_member];int32_t ignored;
  int error=ssx3_world_audio_group_add(owner,listener,member->position,member->volume,c->event,&ignored);
  if(error)return error;g->restarting=0;owner->active_kind=3;owner->active_listener=(int32_t)listener;++g->update_cursor;
 }
 if(g->update_phase==1){
  g->update_pitch_scale=0x1000;g->update_vol_scale=0x1000;g->update_tier=3;g->update_phase=2;
 }
 if(g->update_phase==2){
  if(g->state){
   int32_t tier=3;
   int error=eval_group_air_tier(owner->sound,g->viewport,&g->update_pitch_scale,&g->update_vol_scale,&tier);
   if(error)return error;
   if(tier>0&&tier<3)g->action=tier;
   if(g->state==1&&tier!=3){g->update_tier=tier;g->update_phase=3;}
   else g->update_phase=4;
  }else g->update_phase=4;
 }
 if(g->update_phase==3){
  struct ssx3_native_sound_context *sound=owner->sound;
  if(!g->update_midi_launching){
   if(ssx3_native_original_compare_f32(g->fade,0.25f)==SSX3_NUM_GREATER)g->fade=0.25f;
   g->state=0;
   if(g->midi_handle>=0){struct ssx3_sound_monitor_outcome outcome={0};
    int error=ssx3_sound_inherited_stop_monitor(&sound->inherited,2,g->midi_handle,0.0f,&outcome);
    if(error&&!outcome.backend_completed)return error;
    g->midi_handle=-1;g->midi_monitor=NULL;if(error)return error;
   }
   if(g->update_tier<0||g->update_tier>=3)return EINVAL;
   if(!sound->events.crowd.complete||!sound->process->random)return ENODATA;
   struct ssx3_world_crowd_profile *p=&sound->events.crowd.profiles[g->update_tier];
   size_t count=p->cue_count[2];
   if(!count){g->update_phase=4;}
   else{
    g->midi_cue=&p->cues[2][ssx3_game_random_next(sound->process->random)%count];
    g->midi_bank_slot=-1;g->midi_start_attempted=0;g->midi_kind=2;g->midi_phase=1;
    g->update_midi_launching=1;owner->active_kind=2;owner->active_listener=(int32_t)listener;
   }
  }
  if(g->update_midi_launching){
   if(g->play_aborting)return EBUSY;
   if(g->midi_error)return g->midi_error;
   struct ssx3_sound_context *context=&sound->inherited.context;
   if(g->midi_phase==1){int error=ssx3_sound_context_push(context);if(error)return error;g->midi_context_pushed=1;g->midi_context_frame=context->depth;
    int frame=context->depth;context->attachment[frame]=&g->position;context->viewport[frame]=g->viewport;context->volume_control[frame]=g->volume_control;
    context->external_volume[frame]=1;g->midi_volume=sar12(mul_i32(g->update_vol_scale,g->update_volume));context->base_volume[frame]=g->midi_volume;
    int32_t volume=g->midi_volume<0?0:g->midi_volume>=127?127:g->midi_volume;
    context->current[frame].layer.volume=(int8_t)volume;g->midi_phase=2;
   }
   if(g->midi_phase==2){
    context->base_volume[context->depth]=0;context->current[context->depth].layer.volume=0;
    g->midi_handle=-1;
    if(g->bank>=0&&(size_t)g->bank<sound->inherited.effects.count){
     struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[g->bank];
     if(effect->state==1&&context->radius[context->depth]==0){
      g->midi_bank_slot=effect->bank_slot;g->midi_start_attempted=1;
      int error=ssx3_sound_midi_start(&sound->events.midi_tick,&sound->events.crowd,g->midi_cue,
       (int16_t)g->midi_bank_slot,-1,&context->current[context->depth],&g->midi_handle);
      g->midi_phase=3;if(error)return g->midi_error=error;
     }else g->midi_phase=3;
    }else g->midi_phase=3;
   }
   if(g->midi_phase==3){struct ssx3_sound_group_monitor_binding binding;
    int error=ssx3_sound_midi_monitor_binding(&sound->events.midi_tick,&binding);if(error)return g->midi_error=error;
    if(g->midi_start_attempted)binding.recipe=(struct ssx3_sound_midi_recipe){&sound->events.crowd,g->midi_cue,(int16_t)g->midi_bank_slot,-1};
    error=ssx3_sound_monitor_open_group(&sound->inherited,g->midi_handle,&binding,g->midi_volume,&g->midi_monitor);
    if(error)return g->midi_error=error;g->midi_phase=4;
   }
   if(g->midi_context_pushed){if(context->depth!=g->midi_context_frame)return EBUSY;int error=ssx3_sound_context_pop(context);if(error)return g->midi_error=error;g->midi_context_pushed=0;}
   g->midi_cue=NULL;g->midi_phase=0;g->update_midi_launching=0;owner->active_kind=3;owner->active_listener=(int32_t)listener;
   if(g->midi_handle>=0)g->state=2;
   g->update_phase=4;
  }
 }
 if(g->midi_handle>=0){struct ssx3_sound_bank_monitor *monitor=NULL;
  int error=ssx3_sound_inherited_find_monitor(&owner->sound->inherited,2,g->midi_handle,&monitor);if(error)return error;
  if(monitor){
   if(g->state==2){
    error=ssx3_sound_monitor_set_factor(&owner->sound->inherited,monitor,g->update_pitch_scale);if(error)return error;
    monitor->volume=sar12(mul_i32(g->update_vol_scale,g->update_volume));
   }else monitor->volume=g->update_volume;
  }else {if(ssx3_native_original_compare_f32(g->fade,0.25f)==SSX3_NUM_GREATER)g->fade=0.25f;
   g->state=0;struct ssx3_sound_monitor_outcome outcome={0};
   error=ssx3_sound_inherited_stop_monitor(&owner->sound->inherited,2,g->midi_handle,0.0f,&outcome);
   if(error&&!outcome.backend_completed)return error;
   g->midi_handle=-1;g->midi_monitor=NULL;g->action=0;if(error)return error;}
 }
 g->volume=g->update_volume;memcpy(g->position.values,g->update_position,sizeof g->position.values);
 g->update_phase=0;owner->active_kind=0;owner->active_listener=-1;return 0;
}
int ssx3_world_audio_group_remove_continue(struct ssx3_world_audio_group_owner *owner,int32_t handle,float seconds,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!owner||!owner->sound||!owner->groups)return EINVAL;
 int actor=source_actor(owner->sound);if(actor)return actor;
 if(handle<0){out->completed=1;return 0;}
 unsigned listener=(unsigned)handle&255u,member=(unsigned)handle>>8;
 if(listener>=owner->count||member>=15)return EINVAL;
 struct ssx3_world_audio_group *g=&owner->groups[listener];*out=g->remove_out;
 if(owner->active_kind&&!(owner->active_kind==1&&owner->active_listener==(int32_t)listener&&g->add_phase==5))return EBUSY;
 if(g->bend_pending||g->stop_pending)return EBUSY;
 if(g->retire_phase){
  uint32_t oldbits,newbits;memcpy(&oldbits,&g->retire_seconds,4);memcpy(&newbits,&seconds,4);
  if(g->retiring_member!=(int32_t)member||oldbits!=newbits)return EBUSY;
 }else{
  struct ssx3_world_audio_group_member *m=&g->members[member];
  if(!m->position){out->completed=1;return 0;}
  if(m->cluster<0||m->cluster>=3||g->count<=0)return EINVAL;
  struct ssx3_world_audio_group_cluster *c=&g->clusters[m->cluster];
  if(c->count<=0)return EINVAL;
  g->retiring_member=(int32_t)member;g->retiring_cluster=m->cluster;g->retire_seconds=seconds;
  --g->count;--c->count;m->position=NULL;m->cluster=-1;
  ssx3_sound_attachment_owner_release(m->position_owner);m->position_owner=NULL;
  g->retire_phase=c->count?3:1;
 }
 struct ssx3_world_audio_group_cluster *c=&g->clusters[g->retiring_cluster];
 if(g->retire_phase==1){
  if(c->handle>=0){struct ssx3_sound_monitor_outcome result={0};
   int error=ssx3_sound_inherited_stop_monitor(&owner->sound->inherited,1,c->handle,seconds,&result);
   group_monitor_error(&g->remove_out,&result,error);
   if(!result.backend_completed){*out=g->remove_out;return error?error:EBUSY;}
  }
  c->event=c->handle=-1;--g->cluster_count;g->action=0;g->retire_phase=3;
 }
 if(g->retire_phase==3){
  if(!g->count){
   if(ssx3_native_original_compare_f32(g->fade,0.25f)==SSX3_NUM_GREATER)g->fade=0.25f;
   if(g->midi_handle>=0){
    uint32_t bits;memcpy(&bits,&seconds,sizeof bits);
    uint32_t magnitude=bits&UINT32_C(0x7fffffff);
    int nan=magnitude>UINT32_C(0x7f800000);
    if(nan&&!(bits&UINT32_C(0x00400000)))feraiseexcept(FE_INVALID);
    if(!magnitude){struct ssx3_sound_monitor_outcome result={0};
     int error=ssx3_sound_inherited_stop_monitor(&owner->sound->inherited,2,g->midi_handle,seconds,&result);
     group_monitor_error(&g->remove_out,&result,error);
     if(!result.backend_completed){*out=g->remove_out;return error?error:EBUSY;}
    }
    g->midi_handle=-1;if(g->state==2)g->state=1;
   }
   g->volume=0;g->viewport=-1;
  }
  g->retire_phase=0;g->retiring_member=g->retiring_cluster=-1;
 }
 *out=g->remove_out;out->completed=1;g->remove_out=(struct ssx3_sound_cancel_outcome){0};g->retire_error=0;return out->cleanup_error;
}
int ssx3_world_audio_group_remove(struct ssx3_world_audio_group_owner *owner,int32_t handle,float seconds)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_world_audio_group_remove_continue(owner,handle,seconds,&out);return out.completed&&out.operation_error?out.operation_error:e;}
/* Source teardown abandons a stopped update's stack snapshot only after any
 * nested real launch has retired its frame and voice. */
int ssx3_world_audio_group_quiesce_continue(struct ssx3_world_audio_group_owner *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!owner)return EINVAL;
 int actor=source_actor(owner->sound);if(actor)return actor;
 if(!owner->active_kind){out->completed=1;return 0;}
 if(owner->active_listener<0||(size_t)owner->active_listener>=owner->count)return EINVAL;
 unsigned listener=(unsigned)owner->active_listener;struct ssx3_world_audio_group *g=&owner->groups[listener];int error=0;
 if(owner->active_kind==1)error=ssx3_world_audio_group_abort_add_continue(owner,listener,out);
 else if(owner->active_kind==2)error=ssx3_world_audio_group_abort_play_continue(owner,listener,out);
 else if(owner->active_kind==3){g->update_phase=0;owner->active_kind=0;owner->active_listener=-1;out->completed=1;}
 else return EINVAL;
 if(out->completed){g->restarting=0;g->update_midi_launching=0;g->update_phase=0;return out->cleanup_error;}return error?error:EBUSY;
}
int ssx3_world_audio_group_quiesce(struct ssx3_world_audio_group_owner *owner,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_world_audio_group_quiesce_continue(owner,&out);*consumed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_world_audio_group_close_continue(struct ssx3_world_audio_group_owner **slot,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!slot)return EINVAL;
 struct ssx3_world_audio_group_owner *owner=*slot;if(!owner){out->completed=1;return 0;}
 int error=source_actor(owner->sound);if(error)return error;
 if(!owner->closing){
  owner->closing=1;
  if(owner->groups)for(size_t i=0;i<owner->count;i++){
   struct ssx3_world_audio_group *g=&owner->groups[i];
   int prior=g->add_error?g->add_error:g->midi_error?g->midi_error:g->retire_error;
   if(prior&&!owner->close_out.operation_error)owner->close_out.operation_error=prior;
   if(g->remove_out.cleanup_error&&!owner->close_out.operation_error)owner->close_out.operation_error=g->remove_out.cleanup_error;
   g->remove_out.cleanup_error=0;g->retire_error=0;
   if(g->stop_out.cleanup_error&&!owner->close_out.operation_error)owner->close_out.operation_error=g->stop_out.cleanup_error;
   g->stop_out.cleanup_error=0;
   if(g->retire_phase){
    struct ssx3_world_audio_group_cluster *c=&g->clusters[g->retiring_cluster];
    error=ssx3_sound_inherited_handoff_stop_error(&owner->sound->inherited,1,c->handle,&owner->close_out.operation_error);if(error)goto pending;
    error=ssx3_sound_inherited_handoff_stop_error(&owner->sound->inherited,2,g->midi_handle,&owner->close_out.operation_error);if(error)goto pending;
   }
   if(g->stop_pending){error=ssx3_sound_inherited_handoff_stop_error(&owner->sound->inherited,2,g->midi_handle,&owner->close_out.operation_error);if(error)goto pending;}
  }
 }
 if(owner->active_kind){struct ssx3_sound_cancel_outcome child={0};error=ssx3_world_audio_group_quiesce_continue(owner,&child);
  group_child(&owner->close_out,&child);if(!child.completed)goto pending;}
 if(owner->groups)for(size_t i=0;i<owner->count;i++){
  struct ssx3_world_audio_group *g=&owner->groups[i];
  if(g->stop_pending){
   if(g->midi_error){if(!owner->close_out.operation_error)owner->close_out.operation_error=g->midi_error;g->midi_error=0;}
   struct ssx3_sound_cancel_outcome child={0};error=ssx3_world_audio_group_stop_action_continue(owner,(unsigned)i,&child);
   group_child(&owner->close_out,&child);if(!child.completed)goto pending;
  }
  if(g->restarting&&!g->add_phase){g->restarting=0;g->update_phase=0;}
  if(g->midi_phase||g->midi_error||g->play_aborting){struct ssx3_sound_cancel_outcome child={0};
   error=ssx3_world_audio_group_abort_play_continue(owner,(unsigned)i,&child);group_child(&owner->close_out,&child);if(!child.completed)goto pending;}
  if(g->bend_pending){struct ssx3_sound_monitor_callback_result child=group_monitor_update(g,g->bend_monitor,0.0f);
   if(child.completed&&child.native_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=child.native_error;
   if(!child.completed){error=child.native_error?child.native_error:EBUSY;goto pending;}}
  if(g->add_phase){struct ssx3_sound_cancel_outcome child={0};error=ssx3_world_audio_group_abort_add_continue(owner,(unsigned)i,&child);
   group_child(&owner->close_out,&child);if(!child.completed)goto pending;}
  if(g->retire_phase){struct ssx3_sound_cancel_outcome child={0};
   error=ssx3_world_audio_group_remove_continue(owner,(g->retiring_member<<8)|(int32_t)i,g->retire_seconds,&child);
   group_child(&owner->close_out,&child);if(!child.completed)goto pending;}
  for(unsigned j=0;j<15;j++)if(g->members[j].position){struct ssx3_sound_cancel_outcome child={0};
   error=ssx3_world_audio_group_remove_continue(owner,(int32_t)((j<<8)|i),0.0f,&child);
   group_child(&owner->close_out,&child);if(!child.completed)goto pending;
  }
  if(g->count||g->cluster_count>0||g->midi_handle>=0){error=EBUSY;goto pending;}
  for(unsigned j=0;owner->sound->inherited.monitors&&j<64;j++){
   struct ssx3_sound_bank_monitor *m=&owner->sound->inherited.monitors[j];
   int owned=m->mode==2&&m->attachment==&g->position;
   if(m->mode==1)for(unsigned c=0;c<3;c++)if(m->attachment==&g->clusters[c].position)owned=1;
   if(!owned)continue;
   struct ssx3_sound_monitor_outcome child={0};error=ssx3_sound_monitor_reset(&owner->sound->inherited,m,&child);
   group_monitor_error(&owner->close_out,&child,error);if(!child.backend_completed)goto pending;
  }
 }
 if(!owner->callbacks_retired){struct ssx3_sound_monitor_outcome child={0};
  error=ssx3_sound_inherited_reset_callback_continue(&owner->sound->inherited,group_monitor_update,&owner->callback_reset,&child);
  if(owner->callback_reset.first_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=owner->callback_reset.first_error;
  group_monitor_error(&owner->close_out,&child,error);if(!child.backend_completed)goto pending;owner->callbacks_retired=1;
 }
 *out=owner->close_out;out->completed=1;*slot=NULL;ssx3_sound_attachment_owner_release(&owner->attachment_owner);return out->cleanup_error;
pending:
 *out=owner->close_out;return error?error:EBUSY;
}
int ssx3_world_audio_group_close(struct ssx3_world_audio_group_owner **slot)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_world_audio_group_close_continue(slot,&out);return out.completed&&out.operation_error?out.operation_error:e;}
