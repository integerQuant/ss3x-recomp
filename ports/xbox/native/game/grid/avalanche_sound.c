#include "grid/avalanche_sound.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "audio/sound_inherited.h"
#include "audio/sound_process.h"
#include "audio/sound_spatial.h"
#include "gameplay/gameplay_sound_view.h"
#include "services/process_callbacks.h"
#include "audio/audio_event.h"
#include "audio/sound_cancel_outcome.h"
#include "audio/audio_voice_pool.h"
#include "rendering/renderer_owner.h"
#include <errno.h>
#include <string.h>
/* 114EF0: a stale player index is an original no-op; an admitted live index
 * rereads the actual Player, current active nodes and real monitor volume. */
struct ssx3_sound_monitor_callback_result ssx3_avalanche_sound_update(void *receiver,
 struct ssx3_sound_bank_monitor *monitor,float elapsed)
{
 (void)elapsed;struct ssx3_avalanche_sound *s=receiver;
 if(!s||!monitor||!s->avalanche||!s->sound||!s->sound->process||!s->sound->process->world)return (struct ssx3_sound_monitor_callback_result){EINVAL,0};
 /* FD440 resolves the current published GameModule on every callback. */
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process||!process->gameplay)return (struct ssx3_sound_monitor_callback_result){ENODATA,0};
 struct ssx3_player_manager *m=process->gameplay->players;
 if(!m||!m->constructed)return (struct ssx3_sound_monitor_callback_result){ENODATA,0};
 if(m->player_count<0||m->player_count>6||s->selected_player<0)return (struct ssx3_sound_monitor_callback_result){ERANGE,0};
 if(s->selected_player>=m->player_count)return (struct ssx3_sound_monitor_callback_result){0,1};
 struct ssx3_player *p=m->players[s->selected_player];
 if(!p||p->manager_owner!=m)return (struct ssx3_sound_monitor_callback_result){ENODATA,0};
 struct ssx3_avalanche_sound_aggregate next;
 int e=ssx3_avalanche_sound_aggregate(s->avalanche,p->motion.position,s->sound->process->world->particle_zero_37e0a0,&next);
 if(e)return (struct ssx3_sound_monitor_callback_result){e,0};
 s->aggregate=next;memcpy(s->attachment.values,next.position,sizeof next.position);
 monitor->volume=ssx3_avalanche_sound_volume(&next);
 return (struct ssx3_sound_monitor_callback_result){0,1};
}

/* 115680: this state is embedded in the real Sound allocation. The callback
 * and position storage remain there until FF1C0 resets every matching cell. */
int ssx3_avalanche_sound_begin(struct ssx3_avalanche_sound *s,
 struct ssx3_native_sound_context *sound,struct ssx3_avalanche_owner *avalanche)
{
 if(!s||!sound||!avalanche||!sound->process||!sound->process->callbacks||!sound->process->world)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(avalanche->clear_active||avalanche->install)return EBUSY;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(s->launch_active||s->end_phase)return EBUSY;
 if(s->sound&&s->sound!=sound)return EBUSY;
 uint32_t bits=(uint32_t)s->count+1u;memcpy(&s->count,&bits,4);
 if(s->count!=1)return 0;
 s->sound=sound;s->avalanche=avalanche;s->launch_active=1;s->launch_handle=-1;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 int error=0;if(!process||!process->gameplay||!process->gameplay->players){error=ENODATA;goto failed;}
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
 error=ssx3_native_gameplay_sound_view(process->gameplay,&views,&replay);if(error)goto failed;
 int32_t state=replay?*replay:15;
 int32_t selector=replay&&*replay!=0&&*replay<10?0:-1;
 struct ssx3_player *player=NULL;error=ssx3_sound_select_player(process->gameplay->players,state,selector,&player);
 if(error)goto failed;if(!player){error=ENODATA;goto failed;}
 s->selected_player=player->selection_index;
 error=ssx3_avalanche_sound_aggregate(avalanche,player->motion.position,sound->process->world->particle_zero_37e0a0,&s->aggregate);if(error)goto failed;
 memcpy(s->attachment.values,s->aggregate.position,sizeof s->attachment.values);
 s->attachment.vector=s->attachment.values;s->attachment.owner=NULL;
 if(sound->inherited.effects.count<=8||!sound->inherited.monitors){error=ENODATA;goto failed;}
 struct ssx3_sound_context *context=&sound->inherited.context;
 error=ssx3_sound_context_push(context);if(error)goto failed;
 int32_t frame=context->depth;s->frame=frame;s->frame_active=1;
 int32_t volume=ssx3_avalanche_sound_volume(&s->aggregate);
 context->base_volume[frame]=volume;context->current[frame].layer.volume=0;
 context->volume_control[frame]=&sound->settings.values[5].effective;
 context->attachment[frame]=&s->attachment;context->external_volume[frame]=1;
 float radius=100.0f,vanish=-1.0f;memcpy(&context->radius[frame],&radius,4);memcpy(&context->vanish[frame],&vanish,4);
 context->frame_control[frame]=(struct ssx3_sound_monitor_callback){ssx3_avalanche_sound_update,s};
 error=ssx3_sound_player_viewport(process->gameplay,views,player,&context->viewport[frame]);if(error)goto failed;
 /* 20550 stores argument 8 as the effect selector and 2 as instrument. */
 struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[8];
 int32_t bank=effect->state==1?effect->bank_slot:-1;
 struct ssx3_audio_event_result result=ssx3_audio_event_start_owned(&sound->process->device.banks,
  sound->process->device.tick.pool,&sound->process->device.notifications,&sound->process->device.random,
  (int16_t)bank,2,&context->current[frame],&s->launch_retained);
 s->launch_started=1;s->launch_handle=result.game_result;
 error=result.native_error?result.native_error:result.partial?EIO:0;if(error)goto failed;
 if(result.game_result>=0||!context->close_on_end[frame]){
  error=ssx3_sound_monitor_open_effect(&sound->inherited,result.game_result,-1,2,volume,&s->launch_monitor);
  if(s->launch_monitor)s->launch_monitor->bank_slot=bank;if(error)goto failed;
 }
 error=ssx3_sound_context_pop(context);if(error)goto failed;
 s->frame_active=0;s->handle=s->launch_handle;s->launch_monitor=NULL;s->launch_started=0;s->launch_active=0;s->start_committed=1;return 0;
failed:s->launch_error=error;return error;
}

/* Retire native partial ownership when the admitted Source launch could not
 * return normally. The actual event handle, monitor, context and any retained
 * effect layers stay owned until their corresponding operations complete. */
static int avalanche_abort_launch(struct ssx3_avalanche_sound *s,int *done)
{
 *done=0;if(!s->launch_active){*done=1;return 0;}
 struct ssx3_native_sound_context *sound=s->sound;if(!sound)return EINVAL;
 if(s->launch_monitor&&s->launch_monitor->mode==1&&s->launch_monitor->handle==s->launch_handle){
  struct ssx3_sound_monitor_outcome out={0};int error=ssx3_sound_monitor_reset(&sound->inherited,s->launch_monitor,&out);
  if(out.consumed_error&&!s->launch_cleanup_error)s->launch_cleanup_error=out.consumed_error;
  if(!out.backend_completed)return error?error:EBUSY;if(error&&!s->launch_cleanup_error)s->launch_cleanup_error=error;
 }
 s->launch_monitor=NULL;
 if(s->launch_started&&s->launch_handle>=0){
  struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;if(!pool||!pool->actor)return EINVAL;
  int error=ssx3_native_audio_actor_lock(pool->actor);if(error)return error;
  struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)s->launch_handle);
  if(voice)error=ssx3_audio_voice_pool_release_locked(pool,voice);if(!error)s->launch_handle=-1;
  int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(!error&&unlock&&!s->launch_cleanup_error)s->launch_cleanup_error=unlock;
  if(error||unlock)return error?error:unlock;
 }
 if(s->frame_active){
  if(sound->inherited.context.depth!=s->frame)return EBUSY;
  int error=ssx3_sound_context_pop(&sound->inherited.context);if(error)return error;s->frame_active=0;
 }
 if(s->launch_retained.count){struct ssx3_sound_cancel_outcome child={0};
  int error=ssx3_audio_event_retained_abort_continue(sound->process->device.tick.pool,&s->launch_retained,&child);
  if(child.cleanup_error&&!s->launch_cleanup_error)s->launch_cleanup_error=child.cleanup_error;if(!child.completed)return error?error:EBUSY;
 }
 int error=s->launch_cleanup_error;s->launch_cleanup_error=0;s->launch_error=0;s->launch_started=0;s->launch_active=0;*done=1;return error;
}
/* Last 137970 -> 115680(false): Source requests its two-second stop, then
 * FF1C0 removes every actual 114EF0 monitor and clears the three Sound cells. */
int ssx3_avalanche_sound_end_continue(struct ssx3_avalanche_sound *s,int *done)
{
 if(!done)return EINVAL;*done=0;
 if(!s||!s->sound)return EINVAL;s->pending_io=0;
 struct ssx3_native_sound_context *sound=s->sound;
 if(!sound->process||!sound->process->callbacks||!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(s->launch_active){int done=0;if(s->launch_error&&!s->retire_operation_error)s->retire_operation_error=s->launch_error;if(s->launch_error&&!s->retirement_error)s->retirement_error=s->launch_error;int error=avalanche_abort_launch(s,&done);
  if(s->launch_cleanup_error&&!s->retire_cleanup_error)s->retire_cleanup_error=s->launch_cleanup_error;
  if(s->launch_cleanup_error&&!s->retirement_error)s->retirement_error=s->launch_cleanup_error;
  if(!done)return error?error:EBUSY;if(error&&!s->retirement_error)s->retirement_error=error;}
 if(!s->end_phase){
  uint32_t bits=(uint32_t)s->count-1u;memcpy(&s->count,&bits,4);
  if(s->count!=0){*done=1;return 0;}s->end_phase=1;
 }
 /* A failed native launch never published Source's retained handle. Its
  * partial operation was retired above; never stop an unrelated old handle. */
 if(!s->start_committed){
  s->end_phase=0;s->sound=NULL;s->avalanche=NULL;s->attachment.vector=NULL;
  int error=s->retirement_error;s->retirement_error=0;*done=1;return error;
 }
 if(s->end_phase==1){struct ssx3_sound_monitor_outcome out={0};
  int error=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,s->handle,2.0f,&out);
  if(out.consumed_error&&!s->retirement_error)s->retirement_error=out.consumed_error;
  if(error&&!out.backend_completed){s->pending_io=(out.pending_io||out.pending_audio)&&!out.consumed_error;return error;}if(error&&!s->retirement_error)s->retirement_error=error;s->end_phase=2;
 }
 if(s->end_phase==2){struct ssx3_sound_monitor_outcome out={0};
  int error=ssx3_sound_inherited_reset_callback_continue(&sound->inherited,ssx3_avalanche_sound_update,&s->callback_reset,&out);
  if(out.consumed_error&&!s->retirement_error)s->retirement_error=out.consumed_error;
  if(s->callback_reset.first_error&&!s->retirement_error)s->retirement_error=s->callback_reset.first_error;
  if(!out.backend_completed){s->pending_io=(out.pending_io||out.pending_audio)&&!out.consumed_error;return error?error:EBUSY;}
  if(error&&!s->retirement_error)s->retirement_error=error;
  s->last_slots[0]=s->last_slots[1]=s->last_slots[2]=-1;s->end_phase=0;
  s->sound=NULL;s->avalanche=NULL;s->attachment.vector=NULL;s->start_committed=0;
 }
 int error=s->retirement_error;s->retirement_error=0;*done=1;return error;
}

int ssx3_avalanche_sound_end(struct ssx3_avalanche_sound *s)
{int done=0;return ssx3_avalanche_sound_end_continue(s,&done);}
