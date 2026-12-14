#include "player/animation/sound.h"
#include "audio/gameplay/sound_gameplay_begin_tail.h"
#include "player/state/lifecycle.h"
#include "audio/speech/player_entity.h"
#include "audio/process/sound_process.h"
#include "audio/process/sound_context.h"
#include "audio/process/sound_inherited.h"
#include "audio/world/sound_spatial.h"
#include "audio/process/event.h"
#include "player/state/owner.h"
#include "scripts/player/player_script.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/sound_view.h"
#include "services/process/process_callbacks.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include <errno.h>
#include <limits.h>
#include <string.h>
int ssx3_player_animation_sound(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,uint16_t token,
 const struct ssx3_player_script *existing_scope_loan,struct ssx3_player_animation_sound_operation *op)
{
 int32_t instrument;if(token==0x50)instrument=0x51;else if(token==0x51)instrument=0x50;
 else if(token==0x52)instrument=0x52;else return 0;
 if(!player)return EINVAL;if(!player->view_icon_class||!player->animation_events_enabled)return 0;
 if(!sound)return ENODATA;
 int32_t result;
 return ssx3_player_position_sound_start(sound,player,entity,0,instrument,127,
  &sound->settings.values[5].effective,existing_scope_loan,op,&result);
}
static int position_sound_start_on_source(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,int32_t effect_id,int32_t instrument,int32_t volume,float *gain,
 const struct ssx3_player_script *existing_scope_loan,int pan_fields,int two_player_pan,int32_t side,
 const int32_t *subject,const float *range,unsigned mode,
 struct ssx3_player_animation_sound_operation *op,int32_t *game_result)
{
 if(!game_result)return EINVAL;*game_result=-1;
 if(!player||!op)return EINVAL;if(op->fault)return op->fault;if(op->active)return EBUSY;
 if(!sound||!sound->process||!sound->process->callbacks)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(effect_id<0||(size_t)effect_id>=sound->inherited.effects.count||instrument<0||!gain||!sound->inherited.monitors)return EINVAL;
 if(!entity||entity->player!=player)return ENODATA;
 if(existing_scope_loan&&(!existing_scope_loan->leave_active||existing_scope_loan->player!=player||
    existing_scope_loan->scope_entity!=entity))return EINVAL;
 int error=existing_scope_loan?ssx3_speech_player_entity_retain_existing(entity):ssx3_speech_player_entity_retain(entity);
 if(error)return error;
 if(sound->process->script_operations==UINT_MAX){ssx3_speech_player_entity_release(entity);return EOVERFLOW;}
 ++sound->process->script_operations;
 op->active=1;op->sound=sound;op->entity=entity;op->handle=-1;
 struct ssx3_sound_context *context=&sound->inherited.context;
 error=ssx3_sound_context_push(context);if(error)goto failed;
 int32_t frame=context->depth;op->frame=frame;op->frame_active=1;
 context->base_volume[frame]=volume;
 context->current[frame].layer.volume=(int8_t)(volume<0?0:volume>=127?127:volume);
 context->volume_control[frame]=gain;context->attachment[frame]=&entity->position;
 if(mode&4u)context->position_static[frame]=1;
 if(mode&64u)context->frame_control[frame]=(struct ssx3_sound_monitor_callback){.invoke=instrument==51?ssx3_sound_gameplay_loop_51:ssx3_sound_gameplay_loop_52,.receiver=sound};
 if(mode&8u)context->frame_control[frame]=(struct ssx3_sound_monitor_callback){.invoke=(mode&32u)?ssx3_sound_gameplay_edge_monitor:(mode&16u)?ssx3_sound_gameplay_surface_monitor:ssx3_sound_gameplay_ground_monitor,.receiver=sound};
 if(mode&128u)context->frame_control[frame]=(struct ssx3_sound_monitor_callback){.invoke=ssx3_sound_gameplay_mode_monitor,.receiver=sound};
 if(subject)context->subject[frame]=(struct ssx3_sound_subject){.kind=SSX3_SOUND_SUBJECT_CATEGORY,.value.category=*subject};
 if(range){memcpy(&context->radius[frame],range,4);memcpy(&context->vanish[frame],range,4);}
 if(mode&1u)context->close_on_end[frame]=0;
 if(mode&2u)context->subject[frame]=(struct ssx3_sound_subject){.kind=SSX3_SOUND_SUBJECT_PLAYER,.value.player=(struct ssx3_player *)player};
 if(pan_fields&&two_player_pan){context->two_player_pan[frame]=1;context->two_player_side[frame]=side;}
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 if(!process)error=ENODEV;
 if(!error&&process->gameplay)error=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);
 if(!error&&!(mode&256u))error=ssx3_sound_player_viewport(process->gameplay,views,player,&context->viewport[frame]);
 /* FF870 sets the launch event to zero when an attachment is present;
  * FEF30 captures the original 127 for later real spatial updates. */
 if(!error){context->base_volume[frame]=0;context->current[frame].layer.volume=0;}
 if(!error){
   struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[effect_id];
  int32_t bank=effect->state==1?effect->bank_slot:-1;
   struct ssx3_audio_event_result result=ssx3_audio_event_start_owned(&sound->process->device.banks,
    sound->process->device.tick.pool,&sound->process->device.notifications,&sound->process->device.random,
    (int16_t)bank,(size_t)instrument,&context->current[frame],&op->retained);
    op->started=1;op->handle=result.game_result;
   error=result.native_error?result.native_error:result.partial?EIO:0;
   if(!error&&(result.game_result>=0||!context->close_on_end[frame])){
     error=ssx3_sound_monitor_open_effect(&sound->inherited,result.game_result,-1,instrument,volume,&op->monitor);
     if(op->monitor){effect=&sound->inherited.effects.states[effect_id];op->monitor->bank_slot=effect->state==1?effect->bank_slot:-1;}
   }
  }
 if(error)goto failed;
 error=ssx3_sound_context_pop(context);if(error)goto failed;
 op->frame_active=0;*game_result=op->handle;
 ssx3_speech_player_entity_release(entity);--sound->process->script_operations;memset(op,0,sizeof *op);return 0;
failed:
 op->error=error;op->fault=error;return error;
}
struct position_sound_call {
 struct ssx3_native_sound_context *sound;const struct ssx3_player *player;
 struct ssx3_native_speech_entity *entity;
 int32_t effect,instrument,volume,side;float *gain;
 const struct ssx3_player_script *scope;
 int pan_fields,two_player_pan;const int32_t *subject;const float *range;unsigned mode;
 struct ssx3_player_animation_sound_operation *operation;int32_t *result;int error;
};
static void position_sound_on_source(void *context)
{
 struct position_sound_call *c=context;
 c->error=position_sound_start_on_source(c->sound,c->player,c->entity,c->effect,c->instrument,
  c->volume,c->gain,c->scope,c->pan_fields,c->two_player_pan,c->side,c->subject,c->range,
  c->mode,c->operation,c->result);
}
static int position_sound_start(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,int32_t effect,int32_t instrument,int32_t volume,float *gain,
 const struct ssx3_player_script *scope,int pan_fields,int two_player_pan,int32_t side,
 const int32_t *subject,const float *range,unsigned mode,
 struct ssx3_player_animation_sound_operation *op,int32_t *result)
{
 if(!result)return EINVAL;*result=-1;
 if(!player||!op)return EINVAL;if(op->fault)return op->fault;if(op->active)return EBUSY;
 if(!sound||!sound->process||!sound->process->callbacks)return ENODATA;
 if(ssx3_process_callbacks_is_actor(sound->process->callbacks))
  return position_sound_start_on_source(sound,player,entity,effect,instrument,volume,gain,scope,
   pan_fields,two_player_pan,side,subject,range,mode,op,result);
 if(!sound->process->world||!sound->process->world->renderer)return EPERM;
 struct position_sound_call call={.sound=sound,.player=player,.entity=entity,.effect=effect,
  .instrument=instrument,.volume=volume,.gain=gain,.scope=scope,.pan_fields=pan_fields,
  .two_player_pan=two_player_pan,.side=side,.subject=subject,.range=range,.mode=mode,
  .operation=op,.result=result};
 int native=0;
 /* Actual operation/monitor/context fields commit on Source before its wait
  * ends; a rendezvous error leaves those same owners for Source retirement. */
 if(!ssx3_renderer_source_call(sound->process->world->renderer,position_sound_on_source,&call,&native))return native?native:EIO;
 return call.error;
}
int ssx3_player_position_sound_start(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,int32_t effect_id,int32_t instrument,int32_t volume,float *gain,
 const struct ssx3_player_script *scope,struct ssx3_player_animation_sound_operation *op,int32_t *result)
{return position_sound_start(sound,player,entity,effect_id,instrument,volume,gain,scope,0,0,0,NULL,NULL,0,op,result);}
/* 11E460 uses the real Player viewport and copies the Player position into
 * the monitor (Source context +38), instead of keeping a live position loan. */
int ssx3_player_position_sound_start_collision(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,int32_t effect,int32_t instrument,int32_t volume,float *gain,
 struct ssx3_player_animation_sound_operation *op,int32_t *result)
{return position_sound_start(sound,player,entity,effect,instrument,volume,gain,NULL,0,0,0,NULL,NULL,4,op,result);}
int ssx3_player_position_sound_start_pan(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,int32_t effect_id,int32_t instrument,int32_t volume,float *gain,
 int pan,int32_t side,struct ssx3_player_animation_sound_operation *op,int32_t *result)
{return position_sound_start(sound,player,entity,effect_id,instrument,volume,gain,NULL,1,pan,side,NULL,NULL,0,op,result);}

int ssx3_player_position_sound_start_range(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,int32_t effect,int32_t instrument,int32_t volume,float *gain,
 float range,int pan,int32_t side,struct ssx3_player_animation_sound_operation *op,int32_t *result)
{return position_sound_start(sound,player,entity,effect,instrument,volume,gain,NULL,1,pan,side,NULL,&range,0,op,result);}

int ssx3_player_position_sound_start_character(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,int32_t effect,int32_t instrument,int32_t volume,float *gain,
 int32_t character,float range,int pan,int32_t side,struct ssx3_player_animation_sound_operation *op,int32_t *result)
{return position_sound_start(sound,player,entity,effect,instrument,volume,gain,NULL,1,pan,side,&character,&range,0,op,result);}

struct animation_sound_abort_call {struct ssx3_player_animation_sound_operation *operation;struct ssx3_sound_cancel_outcome *out;int error,called;};
static void animation_sound_abort_on_source(void *context)
{struct animation_sound_abort_call *c=context;c->error=ssx3_player_animation_sound_abort_continue(c->operation,c->out);c->called=1;}
int ssx3_player_animation_sound_abort_continue(struct ssx3_player_animation_sound_operation *op,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!op)return EINVAL;
 out->operation_error=op->error?op->error:op->fault;
 if(!op->active){memset(op,0,sizeof *op);out->completed=1;return 0;}
 if(op->aborting)*out=op->cancel;
 struct ssx3_native_sound_context *sound=op->sound;
 if(!sound||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks)){
  if(!sound->process->world||!sound->process->world->renderer)return EPERM;
  struct animation_sound_abort_call call={.operation=op,.out=out};int native=0;
  if(!ssx3_renderer_source_call(sound->process->world->renderer,animation_sound_abort_on_source,&call,&native)){
   int e=native?native:EIO;
   if(call.called){if(!out->cleanup_error)out->cleanup_error=e;if(!out->completed&&!op->cancel.cleanup_error)op->cancel.cleanup_error=e;}
   return e;
  }
  return call.error;
 }
 if(!op->aborting){op->cancel.operation_error=out->operation_error;op->aborting=1;}
 int error=0;
 if(op->monitor&&op->monitor->mode==1&&op->monitor->handle==op->handle){
  struct ssx3_sound_monitor_outcome child={0};error=ssx3_sound_monitor_reset(&sound->inherited,op->monitor,&child);
  if(child.consumed_error&&!op->cancel.cleanup_error)op->cancel.cleanup_error=child.consumed_error;
  if(!child.backend_completed)goto pending;
  if(error&&!op->cancel.cleanup_error)op->cancel.cleanup_error=error;
 }
 op->monitor=NULL;
 if(op->started&&op->handle>=0){
  struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;
  if(!pool||!pool->actor){error=EINVAL;goto pending;}
  error=ssx3_native_audio_actor_lock(pool->actor);if(error)goto pending;
  struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)op->handle);
  if(voice)error=ssx3_audio_voice_pool_release_locked(pool,voice);
  if(!error)op->handle=-1;
  int unlock=ssx3_native_audio_actor_unlock(pool->actor);
  if(unlock&&!op->cancel.cleanup_error)op->cancel.cleanup_error=unlock;
  if(error||unlock){if(!error)error=unlock;goto pending;}
 }
 if(op->frame_active){
  if(sound->inherited.context.depth!=op->frame){error=EBUSY;goto pending;}
  error=ssx3_sound_context_pop(&sound->inherited.context);if(error)goto pending;op->frame_active=0;
 }
 if(op->entity){ssx3_speech_player_entity_release(op->entity);op->entity=NULL;}
 if(op->retained.count||op->retained.cleanup_error){struct ssx3_sound_cancel_outcome child={0};
  error=ssx3_audio_event_retained_abort_continue(sound->process->device.tick.pool,&op->retained,&child);
  if(child.cleanup_error&&!op->cancel.cleanup_error)op->cancel.cleanup_error=child.cleanup_error;
  if(!child.completed)goto pending;
 }
 if(!sound->process->script_operations){error=EINVAL;goto pending;}
 --sound->process->script_operations;
 *out=op->cancel;out->completed=1;memset(op,0,sizeof *op);return out->cleanup_error;
pending:
 *out=op->cancel;return error?error:EBUSY;
}
int ssx3_player_animation_sound_abort(struct ssx3_player_animation_sound_operation *op,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_animation_sound_abort_continue(op,&out);*consumed=(int)out.completed;
 return out.completed&&out.operation_error?out.operation_error:e;
}

/*112630/112940: their 10F9D0/10F9E0 descriptors are authenticated RET8,
 *so no effectful callback is manufactured. Persistent monitor and Player
 *subject are real source publications and retain the actual entity loan. */
int ssx3_player_position_sound_start_loop(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,int32_t instrument,int32_t volume,float *gain,
 int pan,int32_t side,struct ssx3_player_animation_sound_operation *op,int32_t *result)
{return position_sound_start(sound,player,entity,0,instrument,volume,gain,NULL,1,pan,side,NULL,NULL,67,op,result);}

/* 1158C0's actual Human Player loop: effect1/instrument0, zero base
 * volume, gain6, retained Player position and 100-unit range. */
static int rider_pan(struct ssx3_native_game_process_context *process,int *pan)
{
 *pan=0;if(!process)return ENOTSUP;
 if(process->game_mode.selection.session!=2)return process->game_mode.selection.session==0||process->game_mode.selection.session==1?0:ENOTSUP;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 if(process->gameplay){int e=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(e)return e;}
 *pan=!(state&&*state!=0&&*state<10);return 0;
}
int ssx3_player_position_sound_start_ground(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,struct ssx3_player_animation_sound_operation *op,int32_t *result)
{
 if(!sound||!player||!op||!result)return EINVAL;
 if(!player->view_icon_class||!player->animation_events_enabled){*result=-1;return 0;}
 int present=0;int e=ssx3_player_service_kind_access((struct ssx3_player *)player,0,&present);if(e)return e;
 (void)present; /* 4BB70 result is discarded. */
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 int pan=0;e=rider_pan(process,&pan);if(e)return e;
 float range=process->player.peer_sound_listener_range;
 return position_sound_start(sound,player,entity,1,0,0,&sound->settings.values[6].effective,
  NULL,1,pan,player->local_human_index,NULL,&range,11,op,result);
}

/* 115C60 selects the actual Human or non-Human callback and range. */
int ssx3_player_position_sound_start_surface(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,int32_t surface,struct ssx3_player_animation_sound_operation *op,int32_t *result)
{
 if(!sound||!player||!op||!result)return EINVAL;
 int human=player->view_icon_class&&player->animation_events_enabled;
 if(!human){
  struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
  if(!process)return ENODATA;if(surface<0||surface>8)return ERANGE;
  float range=process->player.rider_nonhuman_sound_range;
  return position_sound_start(sound,player,entity,1,surface*8+6,0,&sound->settings.values[6].effective,
   NULL,0,0,0,NULL,&range,387,op,result);
 }
 int present=0;int e=ssx3_player_service_kind_access((struct ssx3_player *)player,0,&present);if(e)return e;
 (void)present; /* 4BB70 result is discarded. */
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 int pan=0;e=rider_pan(process,&pan);if(e)return e;
 if(surface<0||surface>8)return ERANGE;
 float range=process->player.peer_sound_listener_range;
 return position_sound_start(sound,player,entity,1,surface*8+4,0,&sound->settings.values[6].effective,
  NULL,1,pan,player->local_human_index,NULL,&range,27,op,result);
}

int ssx3_player_position_sound_start_edge(struct ssx3_native_sound_context *sound,const struct ssx3_player *player,
 struct ssx3_native_speech_entity *entity,int32_t surface,struct ssx3_player_animation_sound_operation *op,int32_t *result)
{
 if(!sound||!player||!op||!result)return EINVAL;
 if(!player->view_icon_class||!player->animation_events_enabled){*result=-1;return 0;}
 int present=0;int e=ssx3_player_service_kind_access((struct ssx3_player *)player,0,&present);if(e)return e;
 (void)present; /* 4BB70 result is discarded. */
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 int pan=0;e=rider_pan(process,&pan);if(e)return e;
 if(surface<0||surface>8)return ERANGE;
 float range=process->player.peer_sound_listener_range;
 return position_sound_start(sound,player,entity,1,surface*8+3,0,&sound->settings.values[6].effective,
  NULL,1,pan,player->local_human_index,NULL,&range,43,op,result);
}
