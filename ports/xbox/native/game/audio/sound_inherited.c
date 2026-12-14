#include "audio/sound_inherited.h"
#include "audio/sound_cancel_outcome.h"
#include "audio/sound_streams.h"
#include "services/strm_owner.h"
#include "audio/sound_midi_tick.h"
#include "audio/audio_stream_registry.h"
#include "audio/audio_voice_pool.h"
#include "services/renderer_numeric.h"
#include "services/game_process_context.h"
#include "audio/sound_process.h"
#include "audio/sound_spatial.h"
#include "gameplay/gameplay_sound_view.h"
#include "gameplay/game_view_layout.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* FUCOMPP accepts a quiet NaN; its original FLD still signals a signaling
 * input. The shared ordered FCOMP helper would signal both kinds. */
static int duration_is_zero(float seconds)
{
 uint32_t bits;memcpy(&bits,&seconds,sizeof bits);
 (void)ssx3_native_pc24_load_extended(seconds);
 return (bits&UINT32_C(0x7fffffff))==0;
}
int ssx3_sound_inherited_construct(struct ssx3_sound_inherited *o,struct ssx3_sound_inherited_publication *p,struct ssx3_script_sound_registry *banks,struct ssx3_audio_voice_pool *voices,struct ssx3_audio_bank_notifications *notifications,size_t effect_count)
{
 if(!o||!p||!banks||!voices||!notifications||o->publication)return EINVAL;
 o->publication=p;
 int error=ssx3_sound_loader_construct(&o->loader);if(error)return error;
 p->loader=&o->loader;o->loader_published=1;
 o->context_started=1;error=ssx3_sound_context_construct(&o->context);if(error)return error;
 error=ssx3_sound_clock_initialize(&o->clock,&p->clock);
 if(o->clock.publication==&p->clock)o->clock_published=1;
 if(error)return error;
 o->monitor_depth=0;
 o->monitor_flags[0]=o->monitor_flags[1]=1;
 o->monitors=malloc(64*sizeof *o->monitors);if(!o->monitors)return ENOMEM;
 for(size_t i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *m=&o->monitors[i];
  m->mode=0;m->notification_state=0;m->enabled=0;m->sentinel_threshold=-1.0f;
  m->center_scale=0x8000;m->handle=-1;m->floor_value=-30000;m->last_volume=-1;
  m->retirement_error=0;m->reset_error=0;m->pending_volume_valid=0;m->stream=NULL;
  m->midi_recipe=(struct ssx3_sound_midi_recipe){0};
  m->attachment=NULL;m->attachment_owner=NULL;m->subject=(struct ssx3_sound_subject){0};m->group=(struct ssx3_sound_group_monitor_binding){0};m->fade_forces_close=0;m->fade_pending=0;m->reset_pending=0;
  m->frame_control=(struct ssx3_sound_monitor_callback){0};
  m->pan_pending=m->factor_pending=0;
 }
 int native_error=0;
 if(!ssx3_script_sound_effects_open(&o->effects,banks,voices,notifications,effect_count,&native_error))return native_error?native_error:EIO;
 p->effects_owner=o;o->effects_published=1;return 0;
}
static int release_monitor_backing(struct ssx3_sound_bank_monitor *m)
{
 int error=ssx3_sound_midi_recipe_release(&m->group,&m->midi_recipe);
 if(m->midi_recipe.source)return error?error:EBUSY;
 struct ssx3_sound_attachment_owner *attachment=m->attachment_owner;
 struct ssx3_sound_group_monitor_binding group=m->group;
 m->attachment_owner=NULL;m->attachment=NULL;m->group=(struct ssx3_sound_group_monitor_binding){0};
 m->frame_control=(struct ssx3_sound_monitor_callback){0};m->fade_forces_close=0;m->fade_pending=0;m->reset_pending=0;
 m->pan_pending=m->factor_pending=0;
 ssx3_sound_attachment_owner_release(attachment);
 if(group.ops)group.ops->release(group.receiver);
 return error;
}
static int reset_stream_monitor(struct ssx3_sound_bank_monitor *m)
{
 /* FE390 has no lower-device operation for mode three; FE8B0 resets the
  * actual monitor after marking it released. */
 if(!m->notification_state){m->enabled=0;m->notification_state=1;}
 m->mode=0;m->notification_state=0;
 m->center_scale=0x8000;m->floor_value=0xffff;
 m->last_volume=-1;m->retirement_error=0;m->pending_volume_valid=0;
 ssx3_sound_stream_release(m->stream);m->stream=NULL;int error=release_monitor_backing(m);
 int first=m->reset_error?m->reset_error:error;m->reset_error=0;return first;
}
static int fade_backend(struct ssx3_sound_inherited *,struct ssx3_sound_bank_monitor *,struct ssx3_sound_monitor_outcome *);
static int finish_pending_fade(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,int *pending_io,int *pending_audio)
{
 if(pending_io)*pending_io=0;if(pending_audio)*pending_audio=0;if(!m->fade_pending)return 0;
 struct ssx3_sound_monitor_outcome outcome={.game_result=-1};
 int error=fade_backend(o,m,&outcome);if(pending_io)*pending_io=outcome.pending_io;if(pending_audio)*pending_audio=outcome.pending_audio;
 if(outcome.consumed_error&&!m->reset_error)m->reset_error=outcome.consumed_error;
 if(outcome.backend_completed){m->fade_pending=0;if(error&&!m->reset_error)m->reset_error=error;}
 else if(error!=EBUSY&&error!=EAGAIN)m->retirement_error=error;
 return error;
}
static int cancel_spatial(struct ssx3_sound_inherited *,struct ssx3_sound_bank_monitor *,int *);
static int reset_effect_monitor(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m)
{
 m->retire_pending_audio=m->retire_pending_io=0;{int pending=0,error=cancel_spatial(o,m,&pending);if(error){m->retire_pending_audio=(uint8_t)pending;return error;}}
 if(m->retirement_error)return m->retirement_error;
 {int pending_io=0,pending_audio=0,error=finish_pending_fade(o,m,&pending_io,&pending_audio);if(error){m->retire_pending_io=(uint8_t)pending_io;m->retire_pending_audio=(uint8_t)pending_audio;return error;}}
 int result=0;
 if(!m->notification_state||m->reset_pending){
  m->enabled=0;m->notification_state=1;m->reset_pending=1;
  struct ssx3_audio_voice_pool *pool=o->effects.voices;
  if(!pool||!pool->actor)return EINVAL;
  int error=ssx3_native_audio_actor_lock(pool->actor);if(error)return error;
  int32_t ignored;
  error=ssx3_audio_voice_pool_ramp_volume_locked(pool,(uint32_t)m->handle,25,-1,&ignored);
  int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(unlock)m->retire_pending_audio=0;
  if(error){if(error!=EBUSY&&error!=EAGAIN)m->retirement_error=error;return error;}
  m->reset_pending=0;
  result=unlock;if(result&&!m->reset_error)m->reset_error=result;
 }
 m->mode=0;m->notification_state=0;m->center_scale=0x8000;
 m->last_volume=-1;m->floor_value=0xffff;m->pending_volume_valid=0;release_monitor_backing(m);
 int first=m->reset_error?m->reset_error:result;m->reset_error=0;return first;
}
static int effect_monitor_live(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,int *live)
{
 struct ssx3_audio_voice_pool *pool=o->effects.voices;if(!pool||!pool->actor||!live)return EINVAL;
 int error=ssx3_native_audio_actor_lock(pool->actor);if(error)return error;
 *live=m->handle>=0&&ssx3_audio_voice_pool_lookup(pool,(uint32_t)m->handle)!=NULL;
 return ssx3_native_audio_actor_unlock(pool->actor);
}
static int group_monitor_live(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,int *live)
{
 struct ssx3_audio_voice_pool *pool=o->effects.voices;
 if(!pool||!pool->actor||!m->group.ops||!m->group.ops->live_locked)return ENODEV;
 int e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
 e=m->group.ops->live_locked(m->group.receiver,m->handle,live);
 int unlock=ssx3_native_audio_actor_unlock(pool->actor);return e?e:unlock;
}
static int reset_group_monitor(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m)
{
 m->retire_pending_audio=m->retire_pending_io=0;{int pending=0,error=cancel_spatial(o,m,&pending);if(error){m->retire_pending_audio=(uint8_t)pending;return error;}}
 if(m->retirement_error)return m->retirement_error;
 {int pending_io=0,pending_audio=0,error=finish_pending_fade(o,m,&pending_io,&pending_audio);if(error){m->retire_pending_io=(uint8_t)pending_io;m->retire_pending_audio=(uint8_t)pending_audio;return error;}}
 int result=0;
 if(!m->notification_state||m->reset_pending){
  m->enabled=0;m->notification_state=1;m->reset_pending=1;
  struct ssx3_audio_voice_pool *pool=o->effects.voices;
  if(!pool||!pool->actor||!m->group.ops||!m->group.ops->ramp_volume_locked)return ENODEV;
  int e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
  int32_t ignored;e=m->group.ops->ramp_volume_locked(m->group.receiver,m->handle,25,-1,&ignored);
  int unlock=ssx3_native_audio_actor_unlock(pool->actor);
  if(e){if(e!=EBUSY&&e!=EAGAIN)m->retirement_error=e;return e;}
  m->reset_pending=0;
  result=unlock;if(result&&!m->reset_error)m->reset_error=result;
 }
 int release=release_monitor_backing(m);if(m->midi_recipe.source)return release?release:EBUSY;
 m->mode=0;m->notification_state=0;m->center_scale=0x8000;
 m->last_volume=-1;m->floor_value=0xffff;m->pending_volume_valid=0;
 int first=m->reset_error?m->reset_error:result?result:release;m->reset_error=0;return first;
}
/* FE8F0 is shared by allocation, lookup and update. In particular, a
 * stream allocation may encounter a still-live effect monitor first. */
static int monitor_vacant_impl(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,int *vacant)
{
 m->retire_pending_audio=m->retire_pending_io=0;*vacant=m->mode==0;if(*vacant)return 0;
 if(m->fade_pending)return EBUSY;
 if(m->reset_pending){
  int e=m->mode==1?reset_effect_monitor(o,m):m->mode==2?reset_group_monitor(o,m):m->mode==3?reset_stream_monitor(m):ENOTSUP;
  if(!e)*vacant=1;return e;
 }
 if(!m->close_on_end)return 0;
 if(m->retirement_error)return m->retirement_error;
 int live=0,error;
 if(m->mode==1){
  error=effect_monitor_live(o,m,&live);if(error)return error;
  if(!live){error=reset_effect_monitor(o,m);if(error)return error;*vacant=1;}
 }else if(m->mode==2){
  error=group_monitor_live(o,m,&live);if(error)return error;
  if(!live){error=reset_group_monitor(o,m);if(error)return error;*vacant=1;}
 }else if(m->mode==3){
  struct ssx3_audio_track_query_result query;
  error=ssx3_sound_stream_track_query(m->stream,m->handle,&query);if(error)return error;
  if(query.game_result<0||query.state==3){error=reset_stream_monitor(m);if(error)return error;*vacant=1;}
 }else return ENOTSUP;
 return 0;
}
static int monitor_vacant(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,int *vacant)
{
 int e=monitor_vacant_impl(o,m,vacant);if(e)fprintf(stderr,"SOUND_MONITOR_FAILURE error=%d index=%td mode=%d handle=%d bank=%d instrument=%d close=%u reset=%u fade=%u retirement_error=%d attachment=%p group=%p stream=%p\n",e,o&&o->monitors?m-o->monitors:-1,m->mode,m->handle,m->bank_slot,m->instrument,m->close_on_end,m->reset_pending,m->fade_pending,m->retirement_error,(void *)m->attachment,(void *)m->group.receiver,(void *)m->stream);return e;
}

/* FEF30 copies a static position into the monitor; a dynamic position is
 * a borrow. The native callback already contains its resolved receiver. */
static int monitor_context(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,const struct ssx3_sound_context *c,int32_t frame)
{
 struct ssx3_sound_context_attachment *position=c->attachment[frame];
 if(c->position_static[frame]&&!position)return EINVAL;
 if(position&&!position->vector)return EINVAL;
 if(position){
  struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
  if(!process)return ENODEV;
  if(!process->gameplay)m->previous_distance=1.0f;
  else{
   if(!o||!o->owner)return EINVAL;
   const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
   int error=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(error)return error;
   error=ssx3_sound_spatial_initial(views,c,frame,o->owner->constructor_mode,&m->previous_distance);if(error)return error;
  }
 }
 struct ssx3_sound_attachment_owner *owner=position&&!c->position_static[frame]?position->owner:NULL;
 int error=ssx3_sound_attachment_owner_retain(owner);if(error)return error;
 ssx3_sound_attachment_owner_release(m->attachment_owner);m->attachment_owner=owner;
 m->volume_control=c->volume_control[frame];m->attachment=position;
 if(position&&c->position_static[frame]){
  memcpy(m->attachment_storage.values,position->vector,sizeof m->attachment_storage.values);
  m->attachment_storage.owner=NULL;m->attachment_storage.vector=m->attachment_storage.values;m->attachment=&m->attachment_storage;
 }
 m->subject=c->subject[frame];m->viewport=c->viewport[frame];m->vanish=c->vanish[frame];m->radius=c->radius[frame];
 m->external_volume=c->external_volume[frame];m->map_to_max_volume=c->map_to_max_volume[frame];
 if(!m->fade_forces_close)m->close_on_end=c->close_on_end[frame];
 m->two_player_pan=c->two_player_pan[frame];m->two_player_side=c->two_player_side[frame];
 m->delay=c->delay[frame];m->frame_control=c->frame_control[frame];return 0;
}

int ssx3_sound_inherited_find_monitor(struct ssx3_sound_inherited *o,int32_t mode,int32_t handle,
 struct ssx3_sound_bank_monitor **out)
{
 if(!out)return EINVAL;*out=NULL;
 if(!o||!o->monitors||mode<1||mode>3)return EINVAL;
 for(unsigned i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *m=&o->monitors[i];int vacant;
  /* FF260 calls FE8F0 on each physical cell before testing its identity. */
  int error=monitor_vacant(o,m,&vacant);if(error)return error;if(vacant)continue;
  if(m->mode==mode&&m->handle==handle){*out=m;return 0;}
 }
 return 0;
}
int ssx3_sound_inherited_stop_effect_monitor(struct ssx3_sound_inherited *o,int32_t handle)
{
 struct ssx3_sound_bank_monitor *m=NULL;int error=ssx3_sound_inherited_find_monitor(o,1,handle,&m);
 return error?error:m?reset_effect_monitor(o,m):0;
}
static int fade_backend(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,
 struct ssx3_sound_monitor_outcome *out)
{
 out->backend_completed=0;
 if(m->mode==3){
  if(m->fade_target==-1){struct ssx3_native_strm_retirement result={0};
   int error=ssx3_sound_stream_reset_continue(m->stream,&result);
   out->pending_io=result.pending_io&&!result.operation_error&&!result.cleanup_error;out->backend_completed=result.completed;out->consumed_error=result.operation_error?result.operation_error:result.cleanup_error;
   out->game_result=result.completed;if(result.completed)out->changed=1;
   return result.completed?result.cleanup_error:error?error:EBUSY;
  }
  int error=ssx3_sound_stream_set_base_volume(m->stream,m->fade_target);
  out->backend_completed=!error;if(!error)out->changed=1;out->game_result=0;return error;
 }
 struct ssx3_audio_voice_pool *pool=o->effects.voices;
 if(!pool||!pool->actor)return ENODEV;
 if(m->mode==2&&(!m->group.ops||!m->group.ops->ramp_volume_locked||!m->group.ops->set_volume_locked))return ENODEV;
 int e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
 if(m->mode==1)e=m->fade_ticks?
  ssx3_audio_voice_pool_ramp_volume_locked(pool,(uint32_t)m->handle,m->fade_ticks,m->fade_target,&out->game_result):
  ssx3_audio_voice_pool_set_volume_locked(pool,(uint32_t)m->handle,m->fade_target,&out->game_result);
 else if(m->mode==2)e=m->fade_ticks?
  m->group.ops->ramp_volume_locked(m->group.receiver,m->handle,m->fade_ticks,m->fade_target,&out->game_result):
  m->group.ops->set_volume_locked(m->group.receiver,m->handle,m->fade_target,&out->game_result);
 else e=ENOTSUP;
 out->backend_completed=!e;if(!e)out->changed=1;
 int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(unlock)out->pending_audio=0;return e?e:unlock;
}
/* FE3F0 operates on this physical cell. Keeping this separate from the
 * FF260 handle search lets FF320 preserve its physical scan and retries. */
static int fade_cell(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,
 float seconds,int32_t target,int close_on_end,struct ssx3_sound_monitor_outcome *out)
{
 uint32_t seconds_bits;memcpy(&seconds_bits,&seconds,4);
 out->matched=1;if(m->reset_error&&!out->consumed_error)out->consumed_error=m->reset_error;
  if(m->retirement_error)return out->native_error=m->retirement_error;
  if(m->fade_pending){
   if(m->fade_seconds_bits!=seconds_bits||m->fade_requested_target!=target||m->fade_close!=!!close_on_end)return out->native_error=EBUSY;
  }else{
   /* FE3F0 publishes sticky completion before its existing-notification test. */
   if(close_on_end){m->fade_forces_close=1;m->close_on_end=1;out->changed=1;}
   if(m->notification_state){out->backend_completed=1;return 0;}
   m->fade_requested_target=target;m->fade_close=!!close_on_end;
   if(target==-1){m->notification_state=1;out->changed=1;}
   else if(target<0)target=0;else if(target>=127)target=127;
   m->fade_target=target;m->fade_seconds_bits=seconds_bits;m->fade_ticks=0;
   if(m->mode!=3&&!duration_is_zero(seconds)){
    double ticks=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(seconds),100.0f);
    uint32_t bits=ssx3_native_pc24_integer_low_word(ticks);memcpy(&m->fade_ticks,&bits,4);
    /* A nonzero source duration whose conversion truncates to zero still
     * calls 18F040, which admits at least one real process tick. */
    if(!m->fade_ticks)m->fade_ticks=1;
   }
   m->fade_pending=1;
  }
  int e=fade_backend(o,m,out);
  if(out->backend_completed)m->fade_pending=0;
  else if(e!=EAGAIN&&e!=EBUSY)m->retirement_error=e;
 if(e&&out->backend_completed&&!out->consumed_error)out->consumed_error=e;
 return out->native_error=e;
}
int ssx3_sound_inherited_fade_monitor(struct ssx3_sound_inherited *o,int32_t mode,int32_t handle,
 float seconds,int32_t target,int close_on_end,struct ssx3_sound_monitor_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_monitor_outcome){.game_result=-1};
 if(!o||!o->monitors||mode<1||mode>3)return out->native_error=EINVAL;
 for(unsigned i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *m=&o->monitors[i];int vacant;int32_t before=m->mode;
  int e=0,retained=m->reset_error;
  if(m->fade_pending&&m->mode==mode&&m->handle==handle)vacant=0;
  else e=monitor_vacant(o,m,&vacant);
  if(!retained)retained=m->reset_error;if(e&&m->mode==0&&!retained)retained=e;
  if(retained&&!out->consumed_error)out->consumed_error=retained;
  if(m->mode!=before)out->changed=1;
  if(before==mode&&m->handle==handle&&m->mode==0)out->backend_completed=1;
  if(e)return out->native_error=e;
  if(vacant||m->mode!=mode||m->handle!=handle)continue;
  return fade_cell(o,m,seconds,target,close_on_end,out);
 }
 out->backend_completed=1;return 0;
}
/* FF320: preserve the physical cursor across a partially committed fade. */
int ssx3_sound_inherited_fade_bank(struct ssx3_sound_inherited *o,int32_t bank,
 float seconds,unsigned *cursor)
{
 if(!o||!o->monitors||!cursor||*cursor>64)return EINVAL;
 while(*cursor<64){struct ssx3_sound_bank_monitor *m=&o->monitors[*cursor];
  int vacant=0,e=0;
  if(!(m->fade_pending&&m->mode==1&&m->bank_slot==bank))e=monitor_vacant(o,m,&vacant);
  if(e)return e;
  if(!vacant&&m->mode==1&&m->bank_slot==bank){
   struct ssx3_sound_monitor_outcome out={.game_result=-1};
   e=fade_cell(o,m,seconds,-1,1,&out);
   if(e){if(out.backend_completed)++*cursor;return e;}
  }
  ++*cursor;
 }
 return 0;
}
int ssx3_sound_monitor_open_group(struct ssx3_sound_inherited *o,int32_t handle,
 const struct ssx3_sound_group_monitor_binding *binding,int32_t volume,struct ssx3_sound_bank_monitor **out)
{
 if(o&&o->close_active)return EBUSY;
 if(!o||!o->monitors||!binding||!binding->ops||!binding->ops->retain||!binding->ops->release||
    !binding->ops->live_locked||!binding->ops->ramp_volume_locked||!binding->ops->set_volume_locked||!binding->ops->stop_locked||
    !binding->ops->set_pan_locked||!binding->ops->set_factor_locked||
    !out||o->context.depth<0||o->context.depth>=4)return EINVAL;
 *out=NULL;int32_t frame=o->context.depth;if(o->context.frame_flag[frame])return ENOTSUP;
 uint32_t ordinal=++o->monitor_depth;int error=0;
 for(unsigned i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *m=&o->monitors[i];int vacant;
  error=monitor_vacant(o,m,&vacant);if(error)break;if(!vacant||--ordinal)continue;
  error=binding->ops->retain(binding->receiver);if(error)break;
  error=monitor_context(o,m,&o->context,frame);if(error){binding->ops->release(binding->receiver);break;}
  m->group=*binding;m->mode=2;m->handle=handle;m->enabled=handle>=0;m->notification_state=0;
  m->last_volume=-1;m->floor_value=0xffff;m->retirement_error=0;m->pending_volume_valid=0;
  m->center_scale=0x8000;m->volume=volume;m->stream=NULL;
  m->sentinel_threshold=-1.0f;*out=m;
  error=ssx3_sound_midi_recipe_capture(&m->group,handle,&m->midi_recipe);break;
 }
 if(!error&&!*out){
  /* FEF30's actual exhausted-monitor branch retires the new mode-two
   * player; it does not leave an unmonitored live effect behind. */
  struct ssx3_audio_voice_pool *pool=o->effects.voices;
  if(!pool||!pool->actor)error=ENODEV;
  else {error=ssx3_native_audio_actor_lock(pool->actor);if(!error){
   int32_t ignored;error=binding->ops->stop_locked(binding->receiver,handle,&ignored);
   int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(!error)error=unlock;
  }}
 }
 --o->monitor_depth;return error;
}
/* FF320 with zero duration: retain the current physical cursor across a real
 * native failure, so a retry does not replay already completed stops. */
int ssx3_sound_inherited_stop_bank_continue(struct ssx3_sound_inherited *o,int32_t bank,
 struct ssx3_sound_bank_stop *state,int *done)
{
 if(!done)return EINVAL;*done=0;
 if(!o||!o->monitors||!state||state->cursor>64)return EINVAL;
 if(state->running)return EBUSY;
 if(state->active&&(state->owner!=o||state->bank!=bank))return EBUSY;
 if(!state->active){
  if(o->close_active)return EBUSY;if(o->monitor_scan_borrowers==UINT_MAX)return EOVERFLOW;
  *state=(struct ssx3_sound_bank_stop){.owner=o,.bank=bank,.active=1};++o->monitor_scan_borrowers;
 }
 state->running=1;
 while(state->cursor<64){struct ssx3_sound_bank_monitor *m=&o->monitors[state->cursor];int vacant=0;
  if(m->fade_pending){int error=finish_pending_fade(o,m,NULL,NULL);
   if(m->reset_error&&!state->first_error)state->first_error=m->reset_error;
   if(m->fade_pending){state->running=0;return error?error:EBUSY;}
  }
  int error=monitor_vacant(o,m,&vacant);
  if(m->reset_error&&!state->first_error)state->first_error=m->reset_error;
  if(error){
   if(m->mode){state->running=0;return error;}
   if(!state->first_error)state->first_error=error;
  }
  if(!vacant&&m->mode==1&&m->bank_slot==bank){
   struct ssx3_sound_monitor_outcome cell={0};error=ssx3_sound_monitor_reset(o,m,&cell);
   if(cell.consumed_error&&!state->first_error)state->first_error=cell.consumed_error;
   if(!cell.backend_completed){state->running=0;return error?error:EBUSY;}
   if(error&&!state->first_error)state->first_error=error;
  }
  ++state->cursor;
 }
 int first=state->first_error;--o->monitor_scan_borrowers;memset(state,0,sizeof *state);*done=1;return first;
}
int ssx3_sound_inherited_stop_monitor(struct ssx3_sound_inherited *o,int32_t mode,int32_t handle,
 float seconds,struct ssx3_sound_monitor_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_monitor_outcome){.game_result=-1};
 if(!o||!o->monitors||mode<1||mode>3)return out->native_error=EINVAL;
 int prefix_error=0;
 for(unsigned i=0;i<64;i++){struct ssx3_sound_bank_monitor *m=&o->monitors[i];
  int match=m->mode==mode&&m->handle==handle;
  if(m->fade_pending){int error=finish_pending_fade(o,m,&out->pending_io,&out->pending_audio);
   if(m->reset_error&&!prefix_error)prefix_error=m->reset_error;
   if(m->fade_pending){out->consumed_error=prefix_error;if(prefix_error)out->pending_io=out->pending_audio=0;return out->native_error=error?error:EBUSY;}
  }
  if(match)break;
 }
 if(!duration_is_zero(seconds)){
  int error=ssx3_sound_inherited_fade_monitor(o,mode,handle,seconds,-1,1,out);
  if(prefix_error)out->consumed_error=prefix_error;
  if(out->backend_completed&&out->consumed_error)error=out->consumed_error;
  return out->native_error=error;
 }
 out->consumed_error=prefix_error;
 for(unsigned i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *m=&o->monitors[i];int vacant;int32_t before=m->mode;
  int retained=m->reset_error,e=monitor_vacant(o,m,&vacant);
  if(e){out->pending_io=m->retire_pending_io;out->pending_audio=m->retire_pending_audio;}
  if(!retained)retained=m->reset_error;if(e&&m->mode==0&&!retained)retained=e;
  if(retained&&!out->consumed_error)out->consumed_error=retained;
  if(m->mode!=before)out->changed=1;
  if(before==mode&&m->handle==handle&&m->mode==0)out->backend_completed=1;
  if(e)return out->native_error=e;
  if(vacant||m->mode!=mode||m->handle!=handle)continue;
  out->matched=1;out->changed=1;
  if(mode==1){e=reset_effect_monitor(o,m);out->pending_audio=m->retire_pending_audio;out->pending_io=m->retire_pending_io;}
  else if(mode==2){e=reset_group_monitor(o,m);out->pending_audio=m->retire_pending_audio;out->pending_io=m->retire_pending_io;}
  else e=reset_stream_monitor(m);
  out->backend_completed=m->mode==0&&!m->midi_recipe.source;
  if(!out->consumed_error)out->consumed_error=m->reset_error;
  if(e&&out->backend_completed&&!out->consumed_error)out->consumed_error=e;
  return out->native_error=e;
 }
 out->backend_completed=1;return 0;
}

int ssx3_sound_monitor_open_effect_context(struct ssx3_sound_inherited *o,struct ssx3_sound_context *context,int32_t handle,int32_t bank,int32_t instrument,int32_t volume,
 struct ssx3_sound_bank_monitor **out)
{
 if(o&&o->close_active)return EBUSY;
 if(!o||!o->monitors||!context||!out||context->depth<0||context->depth>=4)return EINVAL;
 *out=NULL;int32_t frame=context->depth;
 if(context->frame_flag[frame])return ENOTSUP;
 uint32_t ordinal=++o->monitor_depth;int error=0;
 for(unsigned i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *m=&o->monitors[i];int vacant;
  error=monitor_vacant(o,m,&vacant);if(error)break;
  if(!vacant||--ordinal)continue;
  error=monitor_context(o,m,context,frame);if(error)break;
  /* FEF30 resets the chosen cell, then publishes its real mode and handle. */
  m->mode=1;m->notification_state=0;m->enabled=handle>=0;m->handle=handle;
  m->last_volume=-1;m->floor_value=0xffff;m->retirement_error=0;m->pending_volume_valid=0;
  m->center_scale=0x8000;m->volume=volume;
  m->bank_slot=bank;m->instrument=instrument;
  m->sentinel_threshold=-1.0f;m->stream=NULL;*out=m;break;
 }
 if(!error&&!*out){
  /* The same FEF30 failure branch calls 18E6B0 for mode one. */
  struct ssx3_audio_voice_pool *pool=o->effects.voices;
  if(!pool||!pool->actor)error=ENODEV;
  else {error=ssx3_native_audio_actor_lock(pool->actor);if(!error){
   struct ssx3_audio_voice_group *voice=handle>=0?ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle):NULL;
   if(voice)error=ssx3_audio_voice_pool_release_locked(pool,voice);
   int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(!error)error=unlock;
  }}
 }
 --o->monitor_depth;return error;
}
int ssx3_sound_monitor_open_effect(struct ssx3_sound_inherited *o,int32_t handle,int32_t bank,int32_t instrument,int32_t volume,
 struct ssx3_sound_bank_monitor **out)
{return o?ssx3_sound_monitor_open_effect_context(o,&o->context,handle,bank,instrument,volume,out):EINVAL;}
/* Cancel the native continuation before a monitor's backing is released. */
static int cancel_spatial(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,int *pending)
{
 if(pending)*pending=0;if(o->spatial_monitor!=m)return 0;
 if(o->spatial_partial.count){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_audio_event_retained_abort_continue(o->effects.voices,&o->spatial_partial,&child);
  if(child.cleanup_error&&!m->reset_error)m->reset_error=child.cleanup_error;if(!child.completed){if(pending&&!child.operation_error&&!child.cleanup_error)*pending=child.pending;return e?e:EBUSY;}}
 if(o->spatial_context_active){int e=ssx3_sound_context_pop(&o->context);if(e)return e;o->spatial_context_active=0;}
 if(o->spatial_phase==4)m->notification_state=0;
 o->spatial_phase=0;o->spatial_error=0;o->spatial_monitor=NULL;return 0;
}
int ssx3_sound_monitor_reset(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,
 struct ssx3_sound_monitor_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_monitor_outcome){.game_result=-1};
 if(!o||!m)return out->native_error=EINVAL;
 out->matched=1;out->consumed_error=m->reset_error;
 int first_error=m->reset_error,error=cancel_spatial(o,m,&out->pending_audio);
 if(m->reset_error&&!first_error)first_error=m->reset_error;out->consumed_error=first_error;
 if(error)return out->native_error=error;
 if(m->fade_pending){
  error=finish_pending_fade(o,m,&out->pending_io,&out->pending_audio);
  if(m->reset_error&&!first_error)first_error=m->reset_error;
  out->consumed_error=first_error;
  if(m->fade_pending)return out->native_error=error?error:EBUSY;
 }
 if(m->mode==1){error=reset_effect_monitor(o,m);out->pending_audio=m->retire_pending_audio;out->pending_io=m->retire_pending_io;}
 else if(m->mode==2){error=reset_group_monitor(o,m);out->pending_audio=m->retire_pending_audio;out->pending_io=m->retire_pending_io;}
 else if(m->mode==3)error=reset_stream_monitor(m);
 else if(m->mode==0){
  m->notification_state=0;m->center_scale=0x8000;m->last_volume=-1;m->floor_value=0xffff;
  error=release_monitor_backing(m);
 }else error=ENOTSUP;
 out->backend_completed=m->mode==0&&!m->midi_recipe.source;
 out->changed=out->backend_completed||m->notification_state!=0;
 if(m->reset_error&&!first_error)first_error=m->reset_error;
 if(out->backend_completed){if(error&&!first_error)first_error=error;m->reset_error=0;}
 out->consumed_error=first_error;
 return out->native_error=out->backend_completed?first_error:error;
}
int ssx3_sound_inherited_stop_player_subject(struct ssx3_sound_inherited *o,
 struct ssx3_player *player,unsigned *cursor,int *pending_error)
{
 if(!o||!o->monitors||!player||!cursor||!pending_error||*cursor>64)return EINVAL;
 while(*cursor<64){
  struct ssx3_sound_bank_monitor *m=&o->monitors[*cursor];
  if(m->subject.kind==SSX3_SOUND_SUBJECT_PLAYER&&m->subject.value.player==player){
   struct ssx3_sound_monitor_outcome outcome={0};int error=ssx3_sound_monitor_reset(o,m,&outcome);
   if(outcome.consumed_error&&!*pending_error)*pending_error=outcome.consumed_error;
   if(!outcome.backend_completed)return error?error:EBUSY;
   m->subject=(struct ssx3_sound_subject){0};if(error&&!*pending_error)*pending_error=error;
  }
  ++*cursor;
 }
 return *pending_error;
}
int ssx3_sound_inherited_reset_callback_continue(struct ssx3_sound_inherited *o,
 ssx3_sound_monitor_method invoke,struct ssx3_sound_callback_reset *state,struct ssx3_sound_monitor_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_monitor_outcome){.game_result=-1};
 if(!o||!o->monitors||!state||state->cursor>64)return out->native_error=EINVAL;
 if(state->running)return out->native_error=EBUSY;
 if(state->active&&(state->owner!=o||state->invoke!=invoke))return out->native_error=EBUSY;
 if(!state->active){
  if(o->close_active)return out->native_error=EBUSY;
  if(o->monitor_scan_borrowers==UINT_MAX)return out->native_error=EOVERFLOW;
  *state=(struct ssx3_sound_callback_reset){.owner=o,.invoke=invoke,.active=1};++o->monitor_scan_borrowers;
 }
 state->running=1;
 while(state->cursor<64){struct ssx3_sound_bank_monitor *m=&o->monitors[state->cursor];
  if(m->frame_control.invoke!=invoke){++state->cursor;continue;}
  struct ssx3_sound_monitor_outcome cell={0};int error=ssx3_sound_monitor_reset(o,m,&cell);
  if(cell.changed)state->changed=1;
  if(cell.consumed_error&&!state->first_error)state->first_error=cell.consumed_error;
  if(!cell.backend_completed){
   out->pending_io=cell.pending_io;out->pending_audio=cell.pending_audio;out->matched=state->matched+1;out->changed=state->changed;out->consumed_error=state->first_error;
   state->running=0;return out->native_error=error?error:EBUSY;
  }
  if(error&&!state->first_error)state->first_error=error;
  ++state->cursor;++state->matched;
 }
 out->matched=state->matched;out->changed=state->changed;out->backend_completed=1;
 out->consumed_error=state->first_error;out->native_error=state->first_error;
 --o->monitor_scan_borrowers;memset(state,0,sizeof *state);return out->native_error;
}
int ssx3_sound_inherited_handoff_callback_error(struct ssx3_sound_inherited *o,
 struct ssx3_sound_callback_reset *state,int *diagnostic)
{
 if(!diagnostic)return EINVAL;*diagnostic=0;
 if(!o||!o->monitors||!state||state->cursor>64)return EINVAL;
 if(o->close_running)return EBUSY;
 if(state->running||(state->active&&state->owner!=o))return EBUSY;
 if(!state->active)return 0;
 int first=state->first_error;
 if(state->cursor<64){struct ssx3_sound_bank_monitor *m=&o->monitors[state->cursor];
  if(m->frame_control.invoke==state->invoke){if(!first)first=m->reset_error;m->reset_error=0;}
 }
 state->first_error=0;*diagnostic=first;return 0;
}
int ssx3_sound_inherited_handoff_stop_error(struct ssx3_sound_inherited *o,
 int32_t mode,int32_t handle,int *diagnostic)
{
 if(!diagnostic)return EINVAL;*diagnostic=0;
 if(!o||!o->monitors||mode<1||mode>3)return EINVAL;
 if(o->close_running)return EBUSY;
 for(unsigned i=0;i<64;i++){struct ssx3_sound_bank_monitor *m=&o->monitors[i];
  if(m->mode==mode&&m->handle==handle){*diagnostic=m->reset_error;m->reset_error=0;break;}
 }
 return 0;
}
static int32_t difference32(int32_t left,int32_t right)
{uint32_t bits=(uint32_t)left-(uint32_t)right;int32_t value;memcpy(&value,&bits,sizeof value);return value;}
static int monitor_control(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,
 int is_factor,int32_t value,int32_t secondary,int *completed)
{
 *completed=0;
 if(m->mode==3){
  struct ssx3_audio_stream_mutation_result out={0};
  int error=is_factor?ssx3_sound_stream_set_factor(m->stream,value,&out):
   ssx3_sound_stream_set_pan(m->stream,value,secondary,&out);
  *completed=(int)out.completed;return error;
 }
 struct ssx3_audio_voice_pool *pool=o->effects.voices;
 if(!pool||!pool->actor)return ENODEV;
 if(m->mode==2&&(!m->group.ops||(is_factor?!m->group.ops->set_factor_locked:!m->group.ops->set_pan_locked)))return ENODEV;
 int error=ssx3_native_audio_actor_lock(pool->actor);if(error)return error;
 int32_t ignored;
 if(m->mode==1)error=is_factor?
  ssx3_audio_voice_pool_set_factor_locked(pool,(uint32_t)m->handle,value,&ignored):
  ssx3_audio_voice_pool_set_pan_locked(pool,(uint32_t)m->handle,value,secondary,&ignored);
 else if(m->mode==2)error=is_factor?
  m->group.ops->set_factor_locked(m->group.receiver,m->handle,value,&ignored):
  m->group.ops->set_pan_locked(m->group.receiver,m->handle,value,secondary,&ignored);
 else error=ENOTSUP;
 *completed=!error;
 int unlock=ssx3_native_audio_actor_unlock(pool->actor);return error?error:unlock;
}
int ssx3_sound_monitor_set_pan(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,
 int32_t pan,int32_t secondary)
{
 if(!o||!m||m->mode<1||m->mode>3)return EINVAL;
 if(m->retirement_error)return m->retirement_error;
 if(m->pan_pending){if(m->pending_pan!=pan||m->pending_secondary!=secondary)return EBUSY;}
 else {
  int32_t delta=difference32(pan,m->floor_value);
  if(delta> -512&&delta<512)return 0;
  /*FE0A0 publishes the horizontal value before the lower actor call.
   * Its deadband deliberately ignores a secondary-only change. */
  m->floor_value=pan;m->pending_pan=pan;m->pending_secondary=secondary;m->pan_pending=1;
 }
 int completed=0,error=monitor_control(o,m,0,pan,secondary,&completed);
 if(completed)m->pan_pending=0;
 else if(error!=EBUSY&&error!=EAGAIN)m->retirement_error=error;
 return error;
}
static int monitor_set_factor_continue(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,int32_t factor,int *done)
{
 *done=0;
 if(!o||!m||m->mode<0||m->mode>3)return EINVAL;
 if(m->retirement_error)return m->retirement_error;
 if(factor<0)factor=0;else if(factor>=0x3fff)factor=0x3fff;
 if(m->factor_pending){if(m->pending_factor!=factor)return EBUSY;}
 else {
  int32_t previous;memcpy(&previous,&m->center_scale,sizeof previous);
  int32_t delta=difference32(factor,previous);
  if(delta> -256&&delta<256){*done=1;return 0;}
  m->center_scale=(uint32_t)factor;m->pending_factor=factor;m->factor_pending=1;
 }
 /* FE130 still updates its cached factor after a callback's FE8B0 cleared
  * this physical cell. Mode zero has no lower-device operation. */
 int completed=m->mode==0,error=0;
 if(!completed)error=monitor_control(o,m,1,factor,0,&completed);
 if(completed){m->factor_pending=0;*done=1;}
 else if(error!=EBUSY&&error!=EAGAIN)m->retirement_error=error;
 return error;
}
int ssx3_sound_monitor_set_factor(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,int32_t factor)
{int done=0;return monitor_set_factor_continue(o,m,factor,&done);}
static int monitor_volume(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m)
{
 if(m->mode==3){
  if(m->pending_volume==-1){
   int completed=0;int error=ssx3_sound_stream_reset(m->stream,&completed);
   if(completed)m->pending_volume_valid=0;
   if(error)return error;
   return completed?0:EBUSY;
  }
  int error=ssx3_sound_stream_set_base_volume(m->stream,m->pending_volume);
  if(!error)m->pending_volume_valid=0;return error;
 }
 struct ssx3_audio_voice_pool *pool=o->effects.voices;if(!pool||!pool->actor)return EINVAL;
 int error=ssx3_native_audio_actor_lock(pool->actor);if(error)return error;
 int32_t ignored=-8;
 if(m->mode==2){
  if(!m->group.ops)error=ENODEV;
  else if(m->pending_volume==-1)error=m->group.ops->stop_locked(m->group.receiver,m->handle,&ignored);
  else error=m->group.ops->set_volume_locked(m->group.receiver,m->handle,m->pending_volume,&ignored);
 }else if(m->pending_volume==-1){
  struct ssx3_audio_voice_group *group=m->handle>=0?ssx3_audio_voice_pool_lookup(pool,(uint32_t)m->handle):NULL;
  if(group)error=ssx3_audio_voice_pool_release_locked(pool,group);
 }else error=ssx3_audio_voice_pool_set_volume_locked(pool,(uint32_t)m->handle,m->pending_volume,&ignored);
 int unlock=ssx3_native_audio_actor_unlock(pool->actor);
 if(!error)m->pending_volume_valid=0;
 else if(error!=EBUSY)m->retirement_error=error;
 return error?error:unlock;
}
static int inherited_pause_scan(struct ssx3_sound_inherited *o,int pause,int *done)
{
 if(!o||!done||!o->monitors||!o->effects.voices||!o->effects.voices->actor)return EINVAL;*done=0;
 if(o->pause_error)return o->pause_error;
 if(o->monitor_update_executing||o->monitor_update_active||o->spatial_phase)return EBUSY;
 if(!o->pause_active){o->pause_active=1;o->pause_direction=pause!=0;o->pause_scan=o->pause_step=0;if(pause)o->monitors_paused=1;}
 if(o->pause_direction!=(unsigned)(pause!=0))return EBUSY;o->pause_pending=0;
 int e=0,committed=0;
 while(o->pause_scan<64){committed=0;struct ssx3_sound_bank_monitor *m=&o->monitors[o->pause_scan];
  if(!o->pause_step){int vacant=0;e=monitor_vacant(o,m,&vacant);if(e){o->pause_pending=m->retire_pending_io&&!m->retirement_error&&!m->reset_error;goto out;}
   if(vacant||(pause&&m->notification_state)){++o->pause_scan;continue;}o->pause_step=1;}
  if(o->pause_step==1){int consumed=0;e=monitor_set_factor_continue(o,m,pause?0:4096,&consumed);
   if(consumed)o->pause_step=pause?2:3;committed=consumed;if(e)goto out;}
  if(o->pause_step==2){if(m->pending_volume_valid&&m->pending_volume!=0){e=EBUSY;committed=0;goto out;}
   if(!m->pending_volume_valid&& (m->last_volume<0||m->last_volume>=5)){m->last_volume=0;m->pending_volume=0;m->pending_volume_valid=1;}
   if(m->pending_volume_valid){e=monitor_volume(o,m);committed=!m->pending_volume_valid;
    if(committed)o->pause_step=3;if(e)goto out;}
   o->pause_step=3;}
  if(o->pause_step==3){committed=0;
   if(m->mode==2){struct ssx3_audio_channel_actor *actor=o->effects.voices->actor;
    if(!m->group.ops||!m->group.ops->pause_locked){e=ENOTSUP;goto out;}
    e=ssx3_native_audio_actor_lock(actor);if(e)goto out;int32_t result=-8;
    e=m->group.ops->pause_locked(m->group.receiver,m->handle,pause,&result);
    if(!e){o->pause_step=4;committed=1;}
    int unlock=ssx3_native_audio_actor_unlock(actor);if(!e)e=unlock;if(e)goto out;
   }else o->pause_step=4;
  }
  if(o->pause_step==4){committed=0;
   if(!pause&&m->mode==2){struct ssx3_audio_channel_actor *actor=o->effects.voices->actor;
    e=ssx3_native_audio_actor_lock(actor);if(e)goto out;int32_t result=-8;
    e=m->group.ops->set_factor_locked(m->group.receiver,m->handle,4096,&result);
    if(!e){o->pause_step=5;committed=1;}
    int unlock=ssx3_native_audio_actor_unlock(actor);if(!e)e=unlock;if(e)goto out;
   }else o->pause_step=5;
  }
  o->pause_step=0;++o->pause_scan;
 }
 if(!pause)o->monitors_paused=0;
 o->pause_active=o->pause_scan=o->pause_step=0;*done=1;return 0;
out:if(committed||(!o->pause_pending&&e))o->pause_error=e;return e;
}
int ssx3_sound_inherited_pause_scan_continue(struct ssx3_sound_inherited *o,int pause,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(o&&o->pause_active&&o->pause_direction==(unsigned)(pause!=0)&&!o->pause_cancel_step)o->pause_pending=0;int done=0,e=ssx3_sound_inherited_pause_scan(o,pause,&done);
 out->completed=done;if(o&&o->pause_active&&o->pause_direction==(unsigned)(pause!=0)){out->operation_error=o->pause_error;out->pending=o->pause_pending&&!o->pause_error;}
 return e;
}
int ssx3_sound_inherited_pause_scan(struct ssx3_sound_inherited *o,int pause,int *done)
{
 if(!done)return EINVAL;*done=0;
 if(o&&o->pause_cancel_step)return EBUSY;
 return inherited_pause_scan(o,pause,done);
}
static int pause_cancel_cell(struct ssx3_sound_inherited *o,int prior,int *done)
{
 *done=0;o->pause_cancel_pending=0;
 if(o->pause_scan>=64){*done=1;return 0;}
 struct ssx3_sound_bank_monitor *m=&o->monitors[o->pause_scan];
 if(!o->pause_cancel_cell_step){
  int *error=prior?&o->pause_cancel_operation_error:&o->pause_cancel_error;
  if(!*error)*error=m->retirement_error?m->retirement_error:m->reset_error;
  m->retirement_error=m->reset_error=0;o->pause_cancel_cell_step=1;
 }
 if(o->pause_cancel_cell_step==1){
  if(m->mode==2){
   if(!o->effects.voices||!o->effects.voices->actor||!m->group.ops||!m->group.ops->stop_locked)return ENODEV;
   struct ssx3_audio_channel_actor *actor=o->effects.voices->actor;
   int e=ssx3_native_audio_actor_lock(actor);if(e){if(!o->pause_cancel_error)o->pause_cancel_error=e;return e;}int32_t result=-8;
   e=m->group.ops->stop_locked(m->group.receiver,m->handle,&result);
   if(!e)o->pause_cancel_cell_step=2;
   int unlock=ssx3_native_audio_actor_unlock(actor);
   if(e&&!o->pause_cancel_error)o->pause_cancel_error=e;
   if(unlock&&!o->pause_cancel_error)o->pause_cancel_error=unlock;
   if(e||unlock)return e?e:unlock;
  }else o->pause_cancel_cell_step=2;
 }
 struct ssx3_sound_monitor_outcome result={0};int e=ssx3_sound_monitor_reset(o,m,&result);
 if(result.consumed_error&&!o->pause_cancel_error)o->pause_cancel_error=result.consumed_error;
 if(!result.backend_completed){o->pause_cancel_pending=(result.pending_io||result.pending_audio)&&!result.consumed_error;if(!o->pause_cancel_pending&&e&&!o->pause_cancel_error)o->pause_cancel_error=e;return e?e:EBUSY;}
 m->factor_pending=0;m->pending_volume_valid=0;o->pause_cancel_cell_step=0;*done=1;
 return result.consumed_error;
}
int ssx3_sound_inherited_pause_cancel_continue(struct ssx3_sound_inherited *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!o||!o->monitors)return EINVAL;
 if(o->pause_cancel_running)return EBUSY;o->pause_cancel_running=1;o->pause_cancel_pending=0;o->pause_pending=0;
 if(!o->pause_cancel_step)o->pause_cancel_step=1;
 int e=0,complete=0;
 if(o->pause_cancel_step==1){
  if(o->pause_active&&!o->pause_error){e=inherited_pause_scan(o,o->pause_direction,&complete);
   if(!complete&&!o->pause_error)goto pending;}
  if(o->pause_error){
   if(!o->pause_cancel_operation_error)o->pause_cancel_operation_error=o->pause_error;
   e=pause_cancel_cell(o,1,&complete);if(!complete)goto pending;
   o->pause_error=0;o->pause_active=o->pause_scan=o->pause_step=0;
  }
  o->pause_cancel_step=2;
 }
 for(;;){
  if(o->pause_cancel_step==2){
   e=inherited_pause_scan(o,0,&complete);
   if(complete)break;
   if(!o->pause_error)goto pending;
   if(!o->pause_cancel_error)o->pause_cancel_error=o->pause_error;
   o->pause_cancel_step=3;
  }
  e=pause_cancel_cell(o,0,&complete);if(!complete)goto pending;
  o->pause_error=0;o->pause_active=o->pause_scan=o->pause_step=0;o->pause_cancel_step=2;
 }
 out->completed=1;out->operation_error=o->pause_cancel_operation_error;out->cleanup_error=o->pause_cancel_error;
 o->pause_cancel_step=o->pause_cancel_cell_step=o->pause_cancel_running=0;
 o->pause_cancel_error=o->pause_cancel_operation_error=0;return out->cleanup_error;
pending:
 out->operation_error=o->pause_cancel_operation_error;out->cleanup_error=o->pause_cancel_error;out->pending=(o->pause_cancel_pending||o->pause_pending)&&!out->operation_error&&!out->cleanup_error;
 o->pause_cancel_running=0;return e?e:EBUSY;
}
int ssx3_sound_inherited_pause_cancel(struct ssx3_sound_inherited *o,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome result={0};
 int e=ssx3_sound_inherited_pause_cancel_continue(o,&result);*done=result.completed;
 return result.completed?(result.operation_error?result.operation_error:result.cleanup_error):e;
}
/* FE390 and FE9D0 mutate the monitor before calling the lower actor. The
 * spatial phase owns continuations across lock/unlock and partial-voice errors. */
static int spatial_stop(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m)
{
 struct ssx3_audio_voice_pool *pool=o->effects.voices;
 if(!pool||!pool->actor)return ENODEV;
 if(m->mode==2&&(!m->group.ops||!m->group.ops->ramp_volume_locked))return ENODEV;
 int e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
 int32_t ignored;
 if(m->mode==1)e=ssx3_audio_voice_pool_ramp_volume_locked(pool,(uint32_t)m->handle,25,-1,&ignored);
 else e=m->group.ops->ramp_volume_locked(m->group.receiver,m->handle,25,-1,&ignored);
 if(!e){m->previous_distance=o->spatial_distance;o->spatial_volume=0;o->spatial_phase=3;}
 int unlock=ssx3_native_audio_actor_unlock(pool->actor);return e?e:unlock;
}
static int spatial_restart(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m)
{
 struct ssx3_sound_context *context=&o->context;
 if(o->spatial_phase==6){
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_audio_event_retained_abort_continue(o->effects.voices,&o->spatial_partial,&child);
  if(child.cleanup_error&&!m->reset_error)m->reset_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;
  o->spatial_phase=7;return o->spatial_error?o->spatial_error:child.cleanup_error;
 }
 if(o->spatial_phase==7)return o->spatial_error?o->spatial_error:EIO;
 if(!o->spatial_context_active){
  int e=ssx3_sound_context_push(context);if(e)return e;
  o->spatial_context_active=1;int frame=context->depth;
  context->volume_control[frame]=m->volume_control;
  /* 20400(0): set the pushed event's starting volume to zero. */
  context->base_volume[frame]=0;context->current[frame].layer.volume=0;
 }
 int32_t result=-9;int error=0,actor_entered=0;unsigned partial=0;
 if(m->mode==1){
  if(!o->owner||!o->owner->process)return ENODEV;
  struct ssx3_sound_device *device=&o->owner->process->device;
  struct ssx3_audio_event_result r=ssx3_audio_event_start_owned(o->effects.banks,o->effects.voices,o->effects.notifications,
   &device->random,(int16_t)m->bank_slot,(size_t)(uint32_t)m->instrument,&context->current[context->depth],&o->spatial_partial);
  result=r.game_result;error=r.native_error;partial=r.partial;actor_entered=(int)r.actor_entered;
 }else error=ssx3_sound_midi_recipe_start(&m->group,&m->midi_recipe,&context->current[context->depth],&result,&actor_entered);
 if(error&&!actor_entered)return error;
 /* A published replacement is owned by this monitor even if unlock fails. */
 m->handle=result;
 if(result>=0&&o->spatial_partial.handles){free(o->spatial_partial.handles);o->spatial_partial=(struct ssx3_audio_event_retained){0};partial=0;}
 int pop=ssx3_sound_context_pop(context);if(!pop)o->spatial_context_active=0;
 if(!error)error=pop;
 if(partial||o->spatial_partial.count){o->spatial_error=error?error:EIO;o->spatial_phase=6;return o->spatial_error;}
 if(error&&result<0){o->spatial_error=error;o->spatial_phase=7;return error;}
 o->spatial_phase=0;return error;
}
/* FEAB0 consumes an already measured distance. The caller may also use this
 * entry for a real retained monitor when its distance is supplied directly. */
int ssx3_sound_monitor_update_range(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,float distance,int *in_range)
{
 if(!o||!m||!in_range||m->mode<1||m->mode>3)return EINVAL;
 if(o->spatial_monitor&&o->spatial_monitor!=m)return EBUSY;
 if(o->monitor_update_active&&o->monitor_update_cursor<64&&m!=&o->monitors[o->monitor_update_cursor])return EBUSY;
 o->spatial_monitor=m;*in_range=0;
 if(!o->spatial_phase){
  o->spatial_distance=distance;
  float vanish;memcpy(&vanish,&m->vanish,sizeof vanish);
  enum ssx3_numeric_order zero=ssx3_native_original_compare_f32(vanish,0.0f);
  if(!m->external_volume&&zero!=SSX3_NUM_EQUAL){
   enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(distance,vanish);
   if(m->enabled&&cmp==SSX3_NUM_GREATER){
    if(!m->notification_state){m->enabled=0;m->notification_state=1;
     if(m->mode!=3)o->spatial_phase=4;}
    if(!o->spatial_phase)o->spatial_phase=3;
   }else if(!m->enabled&&cmp==SSX3_NUM_LESS){
    if(m->mode==2&&!m->midi_recipe.source){o->spatial_monitor=NULL;return ENOTSUP;}
    m->enabled=1;m->notification_state=0;if(m->mode!=3)o->spatial_phase=5;
   }else if(!m->enabled)o->spatial_phase=3;
  }
 }
 if(o->spatial_phase==4){int error=spatial_stop(o,m);if(error)return error;}
 if(o->spatial_phase>=5){int error=spatial_restart(o,m);if(error)return error;}
 if(o->spatial_phase==3){o->spatial_phase=0;o->spatial_monitor=NULL;return 0;}
 o->spatial_monitor=NULL;*in_range=1;return 0;
}
static int update_spatial(struct ssx3_sound_inherited *o,struct ssx3_sound_bank_monitor *m,float elapsed,int32_t *volume)
{
 if(m->mode<1||m->mode>3)return ENOTSUP;
 if(!o->spatial_phase){
  struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
  if(!p||!p->gameplay||!o->owner)return ENODATA;
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  int error=ssx3_native_gameplay_sound_view(p->gameplay,&views,&state);if(error)return error;
  if(!views||m->viewport<0||(uint32_t)m->viewport>=views->camera_count||
     (uint32_t)m->viewport>=2||!views->cameras[m->viewport]||!m->attachment->vector)return ENODATA;
  error=ssx3_sound_spatial_distance(views->cameras[m->viewport],m->attachment->vector,
   o->owner->constructor_mode,m->two_player_pan,m->two_player_side,&o->spatial_pan,&o->spatial_tilt,&o->spatial_distance);if(error)return error;
 }
 if(!o->spatial_phase||o->spatial_phase>=4){
  int in_range=0;int range_error=ssx3_sound_monitor_update_range(o,m,o->spatial_distance,&in_range);
  if(range_error)return range_error;
  if(!in_range){m->previous_distance=o->spatial_distance;o->spatial_volume=0;o->spatial_phase=3;}
 }
 if(!o->spatial_phase){
   float factor=1.0f;
   if(m->previous_distance!=-1.0f&&o->monitor_flags[0]){
    float delta=ssx3_native_original_sub_f32(m->previous_distance,o->spatial_distance);
    factor=ssx3_sound_spatial_velocity_factor(delta,elapsed);
   }
   uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(factor,4096.0f));
   memcpy(&o->spatial_factor,&bits,sizeof bits);int32_t value=m->volume;
   if(!m->external_volume){
    float radius;memcpy(&radius,&m->radius,sizeof radius);
    if(ssx3_native_original_compare_f32(radius,0.0f)==SSX3_NUM_EQUAL)radius=30.0f;
    value=ssx3_sound_spatial_volume(value,o->spatial_distance,radius);
    if(m->map_to_max_volume!=127){
     if(!m->map_to_max_volume)return EDOM;
     uint32_t product=(uint32_t)value*127u;int32_t signed_product;memcpy(&signed_product,&product,sizeof signed_product);
     if(signed_product==INT32_MIN&&m->map_to_max_volume==-1)return ERANGE;
     value=signed_product/m->map_to_max_volume;
    }
   }
   if(value<0)value=0;else if(value>=127)value=127;
   o->spatial_volume=value;o->spatial_phase=1;
 }
 if(o->spatial_phase==1){
  int16_t tilt;memcpy(&tilt,&o->spatial_tilt,sizeof tilt);
  int error=ssx3_sound_monitor_set_pan(o,m,o->spatial_pan,tilt);if(error)return error;o->spatial_phase=2;
 }
 if(o->spatial_phase==2){
  int error=ssx3_sound_monitor_set_factor(o,m,o->spatial_factor);if(error)return error;
  m->previous_distance=o->spatial_distance;o->spatial_phase=3;
 }
 if(o->spatial_monitor==m&&o->spatial_phase==3)o->spatial_monitor=NULL;
 *volume=o->spatial_volume;return 0;
}
static int update_monitors(struct ssx3_sound_inherited *o,float elapsed)
{
 if(!o||!o->monitors)return EINVAL;
 if(o->monitor_update_aborted)return ECANCELED;
 if(!o->monitor_update_active){o->monitor_update_active=1;o->monitor_update_cursor=0;o->monitor_callback_done=0;o->monitor_callback=(struct ssx3_sound_monitor_callback){0};o->monitor_elapsed=elapsed;}
 elapsed=o->monitor_elapsed;
 for(;o->monitor_update_cursor<64;o->monitor_update_cursor++,o->monitor_callback_done=0,o->spatial_phase=0,o->monitor_callback=(struct ssx3_sound_monitor_callback){0}){
  struct ssx3_sound_bank_monitor *m=&o->monitors[o->monitor_update_cursor];
  int live=0,error=0,vacant;
  if(!o->monitor_callback.invoke){
   if(!m->mode)continue;
   if(m->mode<1||m->mode>3)return ENOTSUP;
   if(m->retirement_error)return m->retirement_error;
   if(o->spatial_phase)vacant=0;else {error=monitor_vacant(o,m,&vacant);if(error)return error;}
   if(vacant)continue;
   if(ssx3_native_original_compare_f32(elapsed,0.0f)!=SSX3_NUM_GREATER)continue;
  }
  if(!o->monitor_callback_done){
   if(!o->monitor_callback.invoke)o->monitor_callback=m->frame_control;
   if(o->monitor_callback.invoke){
    struct ssx3_sound_monitor_callback_result result=o->monitor_callback.invoke(o->monitor_callback.receiver,m,elapsed);
    if(result.completed){o->monitor_callback_done=1;o->monitor_callback=(struct ssx3_sound_monitor_callback){0};}
    else if(!o->owner||!o->owner->rider_monitor.stage||o->owner->rider_monitor.monitor!=m||
            o->owner->rider_monitor.method!=o->monitor_callback.invoke){
     /* Only the self-replacing Rider continuation retains its receiver and
      * Player separately from this cell. Other callbacks keep their existing
      * live-cell retry contract; never retain a dangling generic receiver. */
     o->monitor_callback=(struct ssx3_sound_monitor_callback){0};
    }
    if(result.native_error)return result.native_error;
    if(!result.completed)return EBUSY;
   }else o->monitor_callback_done=1;
  }
  /* FFDC0 invokes the callback before FEB00 reloads mode and attachment. */
  if(!m->mode)continue;
  if(m->mode<1||m->mode>3)return ENOTSUP;
  if(m->mode==3){struct ssx3_audio_track_query_result query;
   error=ssx3_sound_stream_track_query(m->stream,m->handle,&query);if(error)return error;
   if(query.game_result<=0&&query.state!=2)continue;
  }
  int spatial=0;int32_t spatial_volume=0;
  if(m->attachment&&o->monitor_flags[1]){
   error=update_spatial(o,m,elapsed,&spatial_volume);if(error)return error;spatial=1;
  }
  if(m->notification_state){
   if(m->mode==1){error=effect_monitor_live(o,m,&live);if(error)return error;}
   else if(m->mode==2){error=group_monitor_live(o,m,&live);if(error)return error;}
   else {struct ssx3_audio_track_query_result query;error=ssx3_sound_stream_track_query(m->stream,m->handle,&query);
    if(error)return error;live=query.game_result>=0&&query.state!=3;}
   if(!live){m->handle=-1;m->notification_state=0;m->enabled=0;}
   continue;
  }
  if(m->pending_volume_valid){error=monitor_volume(o,m);if(error)return error;continue;}
  int32_t raw=spatial?spatial_volume:m->volume;
  if(m->volume_control){
   float value=ssx3_native_original_i32_f32(raw);
   double product=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(value),*m->volume_control);
   uint32_t bits=ssx3_native_pc24_integer_low_word(product);memcpy(&raw,&bits,sizeof raw);
  }
  int32_t adjusted=raw;
  enum ssx3_numeric_order threshold=ssx3_native_original_compare_f32(m->sentinel_threshold,0.0f);
  if(threshold==SSX3_NUM_GREATER||threshold==SSX3_NUM_EQUAL){
   float value=ssx3_native_original_i32_f32(raw);
   double product=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(value),m->sentinel_threshold);
   uint32_t bits=ssx3_native_pc24_integer_low_word(product);memcpy(&adjusted,&bits,sizeof adjusted);
  }
  if(adjusted<0)adjusted=0;else if(adjusted>=127)adjusted=127;
  if(m->last_volume>=0&&adjusted-m->last_volume>-5&&adjusted-m->last_volume<5)continue;
  m->last_volume=adjusted;m->pending_volume=raw==-1?-1:adjusted;m->pending_volume_valid=1;
  error=monitor_volume(o,m);if(error)return error;
 }
 o->monitor_update_active=0;o->monitor_update_cursor=0;return 0;
}
int ssx3_sound_inherited_update_monitors(struct ssx3_sound_inherited *o,float elapsed)
{
 if(!o)return EINVAL;if(o->monitor_update_executing)return EBUSY;
 o->monitor_update_executing=1;int error=update_monitors(o,elapsed);
 o->monitor_update_executing=0;return error;
}
int ssx3_sound_monitor_open_stream(struct ssx3_sound_inherited *o,struct ssx3_sound_streams *streams,size_t stream_index,int32_t handle,const char *name,int32_t offset,struct ssx3_sound_bank_monitor **out)
{
 if(o&&o->close_active)return EBUSY;
 if(!o||!o->monitors||!streams||!name||!out||o->context.depth<0||o->context.depth>=4)return EINVAL;
 *out=NULL;size_t n=strlen(name);
 size_t notification_offset=sizeof o->monitors[0].sample_name+sizeof offset;
 if(n>notification_offset+sizeof o->monitors[0].notification_state)return ENOTSUP;
 int32_t frame=o->context.depth;
 /* FE980 is reached only for a nonzero frame control; its actual spatial
  * attachment owner is not admitted by this stream operation yet. */
 if(o->context.frame_flag[frame])return ENOTSUP;
 uint32_t ordinal=++o->monitor_depth;int error=0;
 for(size_t i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *m=&o->monitors[i];int vacant;
  error=monitor_vacant(o,m,&vacant);if(error)break;
  if(!vacant||--ordinal)continue;
  struct ssx3_sound_stream *stream=NULL;error=ssx3_sound_stream_retain_slot(streams,stream_index,&stream);if(error)break;
  error=monitor_context(o,m,&o->context,frame);if(error){ssx3_sound_stream_release(stream);break;}
  m->mode=3;m->handle=handle;m->enabled=handle>=0;m->volume=127;
  m->sentinel_threshold=-1.0f;m->stream=stream;
   size_t copied=n+1;if(copied>sizeof m->sample_name)copied=sizeof m->sample_name;
   memcpy(m->sample_name,name,copied);m->sample_offset=offset;
   uint32_t notification;memcpy(&notification,&m->notification_state,sizeof notification);
   for(unsigned byte=0;byte<sizeof notification;byte++)if(notification_offset+byte<=n){
    uint32_t mask=UINT32_C(0xff)<<(byte*8);
    notification=(notification&~mask)|((uint32_t)(uint8_t)name[notification_offset+byte]<<(byte*8));
   }
   memcpy(&m->notification_state,&notification,sizeof notification);
   if(n==notification_offset+sizeof notification)m->enabled=0;
   *out=m;break;
 }
 --o->monitor_depth;return error;
}
static int inherited_close_wait(struct ssx3_sound_inherited *o,struct ssx3_sound_cancel_outcome *out,int error)
{out->operation_error=o->close_operation_error;out->cleanup_error=o->close_error;o->close_running=0;return error;}
int ssx3_sound_inherited_close_continue(struct ssx3_sound_inherited *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!o||!o->publication)return EINVAL;
 if(o->close_running||o->monitor_update_executing||o->pause_active||o->pause_cancel_step||o->monitors_paused||o->monitor_scan_borrowers)return EBUSY;
 o->close_running=1;
 if(!o->close_active){o->close_active=1;o->close_effect=o->effects.count;}
 if(o->close_stage==0){
  if(o->spatial_partial.count){struct ssx3_sound_cancel_outcome child={0};
   int error=ssx3_audio_event_retained_abort_continue(o->effects.voices,&o->spatial_partial,&child);
   if(child.operation_error&&!o->close_operation_error)o->close_operation_error=child.operation_error;
   if(child.cleanup_error&&!o->close_error)o->close_error=child.cleanup_error;
   if(!child.completed)return inherited_close_wait(o,out,error?error:EBUSY);
  }
  if(o->spatial_context_active){int error=ssx3_sound_context_pop(&o->context);if(error)return inherited_close_wait(o,out,error);o->spatial_context_active=0;}
  o->close_stage=1;
 }
 if(o->close_stage==1){
  if(o->clock_published){int error=ssx3_sound_clock_ready_to_retire(&o->clock);if(error)return inherited_close_wait(o,out,error);}
  int ready=ssx3_sound_loader_ready_to_close(&o->loader);if(ready)return inherited_close_wait(o,out,ready);
  if(o->effects_published){o->publication->effects_owner=NULL;o->effects_published=0;}
  o->close_stage=2;
 }
 if(o->close_stage==2){
  if(o->effects.banks){
   while(o->close_effect){size_t index=o->close_effect-1;int consumed=0;
    int error=ssx3_script_sound_effects_destroy_entry_continue(&o->effects,index,&consumed);
    struct ssx3_script_sound_effect *entry=&o->effects.states[index];
    int retained=entry->cleanup_error?entry->cleanup_error:entry->reset_error;
    if(retained&&!o->close_error)o->close_error=retained;
    if(!consumed)return inherited_close_wait(o,out,error?error:EBUSY);
    if(error&&!o->close_error)o->close_error=error;--o->close_effect;
   }
   int error=0;if(!ssx3_script_sound_effects_close(&o->effects,&error))return inherited_close_wait(o,out,error?error:EIO);
  }
  o->close_stage=3;
 }
 if(o->close_stage==3){
  while(o->monitors&&o->close_monitor<64){struct ssx3_sound_bank_monitor *m=&o->monitors[o->close_monitor];
   if(m->reset_error&&!o->close_error)o->close_error=m->reset_error;
   if(m->mode==3&&m->stream){ssx3_sound_stream_release(m->stream);m->stream=NULL;}
   int error=release_monitor_backing(m);
   if(m->midi_recipe.source)return inherited_close_wait(o,out,error?error:EBUSY);
   if(error&&!o->close_error)o->close_error=error;
   ++o->close_monitor;
  }
  free(o->monitors);o->monitors=NULL;o->close_stage=4;
 }
 if(o->close_stage==4){
  if(o->clock_published){int error=ssx3_sound_clock_close(&o->clock);
   if(o->clock.publication)return inherited_close_wait(o,out,error?error:EBUSY);
   if(error&&!o->close_error)o->close_error=error;o->clock_published=0;
  }
  o->close_stage=5;
 }
 if(o->close_stage==5){
  if(o->context_started){ssx3_sound_context_close(&o->context);o->context_started=0;}
  o->close_stage=6;
 }
 if(o->close_stage==6){struct ssx3_sound_cancel_outcome child={0};
  int error=ssx3_sound_loader_retire_continue(&o->loader,&child);
  if(child.operation_error&&!o->close_operation_error)o->close_operation_error=child.operation_error;
  if(o->loader.operation_error&&!o->close_operation_error)o->close_operation_error=o->loader.operation_error;
  if(child.cleanup_error&&!o->close_error)o->close_error=child.cleanup_error;
  if(o->loader.cleanup_error&&!o->close_error)o->close_error=o->loader.cleanup_error;
  if(!child.completed)return inherited_close_wait(o,out,error?error:EBUSY);
  if(error&&!o->close_error)o->close_error=error;o->close_stage=7;
 }
 if(o->close_stage==7){
  int ready=ssx3_sound_loader_ready_to_close(&o->loader);if(ready)return inherited_close_wait(o,out,ready);
  if(o->loader_published){o->publication->loader=NULL;o->loader_published=0;}
  int error=ssx3_sound_loader_close(&o->loader);if(error)return inherited_close_wait(o,out,error);o->close_stage=8;
 }
 int first=o->close_error;o->publication=NULL;o->close_active=o->close_running=o->close_stage=o->close_monitor=0;
 out->operation_error=o->close_operation_error;out->cleanup_error=first;out->completed=1;
 o->close_effect=0;o->close_error=o->close_operation_error=0;return first;
}
int ssx3_sound_inherited_close(struct ssx3_sound_inherited *o)
{
 struct ssx3_sound_cancel_outcome out={0};int error=ssx3_sound_inherited_close_continue(o,&out);
 return out.operation_error?out.operation_error:error;
}
