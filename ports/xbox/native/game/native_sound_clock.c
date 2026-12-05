#include "native_sound_clock.h"
#include "native_audio_tick_owner.h"
#include "native_music_voice.h"
#include <errno.h>
#include <stddef.h>
#include <limits.h>
#include <string.h>
static void release_payload(struct ssx3_sound_clock_entry *entry);
static int dispatch_locked(struct ssx3_sound_clock *clock);
static int enter_clock(struct ssx3_sound_clock *clock)
{return !clock?EINVAL:clock->actor?ssx3_native_audio_actor_lock(clock->actor):clock->registered?EINVAL:0;}
static int leave_clock(struct ssx3_sound_clock *clock,int error)
{int unlock=clock->actor?ssx3_native_audio_actor_unlock(clock->actor):0;return error?error:unlock;}
int ssx3_sound_clock_bind_actor(struct ssx3_sound_clock *clock,struct ssx3_audio_channel_actor *actor)
{
 if(!clock||!clock->publication||!actor)return EINVAL;
 if(clock->actor&&clock->actor!=actor)return EBUSY;
 clock->actor=actor;return 0;
}
static void sound_clock_tick(void *context)
{struct ssx3_sound_clock_publication *publication=context;
 struct ssx3_sound_clock *clock=publication->current;
 if(!clock){if(publication->tick_owner){int expected=0;atomic_compare_exchange_strong(&publication->tick_owner->error,&expected,EFAULT);}return;}
 if(!clock->pause_selector){
  ++clock->ticks;
  int error=clock->source_stopped?0:dispatch_locked(clock);
  if(error&&publication->tick_owner){int expected=0;atomic_compare_exchange_strong(&publication->tick_owner->error,&expected,error);}
 }}
int ssx3_sound_clock_advance(struct ssx3_sound_clock *clock,int *committed)
{
 if(!clock||!committed||!clock->publication||!clock->tick_owner||!clock->tick_owner->actor)return EINVAL;
 *committed=0;int error=ssx3_native_audio_actor_lock(clock->tick_owner->actor);if(error)return error;
 if(!clock->pause_selector)++clock->ticks;
 *committed=1;
 return ssx3_native_audio_actor_unlock(clock->tick_owner->actor);
}
int ssx3_sound_clock_initialize(struct ssx3_sound_clock *clock,struct ssx3_sound_clock_publication *publication)
{
 if(!clock||!publication||clock->registered)return EINVAL;
 /* An earlier getter may have installed additional process callbacks.
  * Publish/reuse under the same real actor gate that dispatches them. */
 struct ssx3_audio_tick_owner *tick=publication->tick_owner;
 int error=tick?ssx3_native_audio_actor_lock(tick->actor):0;
 if(error)return error;
 /* 102900 writes these three values and constructs the 48 vacant entries;
  * pause_selector retains the enclosing source-zeroed allocation's value. */
 clock->ticks=clock->previous=clock->delta=clock->allocation_depth=clock->dispatch_depth=0;
 clock->resume_index=clock->resume_pending=clock->resume_faulted=0;
 clock->source_stopped=0;
 for(size_t i=0;i<48;i++){clock->entries[i].active=0;clock->entries[i].selector=-1;clock->entries[i].callback_pending=0;clock->entries[i].payload_owner=NULL;clock->entries[i].payload_release=NULL;}
 clock->tick_owner=NULL;clock->actor=tick?tick->actor:NULL;clock->publication=publication;publication->current=clock;
 return tick?ssx3_native_audio_actor_unlock(tick->actor):0;
}
int ssx3_sound_clock_register(struct ssx3_sound_clock *clock,struct ssx3_audio_tick_owner *tick)
{
 if(!clock||!tick||!tick->actor||!clock->publication)return EINVAL;
 if(clock->publication->tick_owner&&clock->publication->tick_owner!=tick)return EBUSY;
 if(clock->publication->registrations==UINT_MAX)return EOVERFLOW;
 if(clock->actor&&clock->actor!=tick->actor)return EINVAL;
 int error=ssx3_native_audio_actor_lock(tick->actor);if(error)return error;
 /* 10C8F0 calls 102860 on every getter, including an already-published
  * owner. 18F440 appends; do not deduplicate that real callback effect. */
 struct ssx3_audio_tick_hook hook={sound_clock_tick,clock->publication};int committed=0;
 error=ssx3_audio_tick_register(tick,hook,&committed);
 if(committed){clock->actor=tick->actor;clock->tick_owner=tick;clock->publication->tick_owner=tick;++clock->publication->registrations;clock->registered=1;}
 int unlock=ssx3_native_audio_actor_unlock(tick->actor);return error?error:unlock;
}
int ssx3_sound_clock_close(struct ssx3_sound_clock *clock)
{
 if(!clock)return EINVAL;
 struct ssx3_audio_tick_owner *tick=clock->tick_owner?clock->tick_owner:
  clock->publication?clock->publication->tick_owner:NULL;
 int error=enter_clock(clock);if(error)return error;
 if(clock->dispatch_depth)return leave_clock(clock,EBUSY);
 if(!clock->source_stopped)for(unsigned i=0;i<48;i++)if(clock->entries[i].active)return leave_clock(clock,EBUSY);
 if(clock->registered){struct ssx3_audio_tick_hook hook={sound_clock_tick,clock->publication};int committed=0;
  error=ssx3_audio_tick_unregister(clock->tick_owner,hook,&committed);
  if(committed){clock->registered=0;clock->tick_owner=NULL;
   if(clock->publication->registrations&&!--clock->publication->registrations)clock->publication->tick_owner=NULL;}
  if(!committed)return leave_clock(clock,error?error:EBUSY);}
 /* 102990 removes one matching callback, then clears the live global.
  * Remaining duplicate registrations still resolve the process publication;
  * a tick without a new current owner reports the real unavailable state. */
 for(unsigned i=0;i<48;i++)release_payload(&clock->entries[i]);
 if(clock->publication)clock->publication->current=NULL;clock->publication=NULL;
 (void)tick;return leave_clock(clock,error);
}

static void release_payload(struct ssx3_sound_clock_entry *entry)
{
 void *payload=entry->payload_owner;void (*release)(void *)=entry->payload_release;
 entry->payload_owner=NULL;entry->payload_release=NULL;
 if(release)release(payload);
}
static int schedule_owned_attempt(struct ssx3_sound_clock *clock,int32_t interval,
 ssx3_sound_clock_callback callback,void *target,void *payload_owner,void (*release)(void *),
 const int32_t payload[4],int32_t *game_index,int *attempted)
{
 if(!clock||!clock->publication||!callback||!payload||!game_index)return EINVAL;
 *game_index=-1;if(attempted)*attempted=0;int error=enter_clock(clock);if(error)return error;
 if(clock->source_stopped)return leave_clock(clock,EBUSY);
 uint32_t ordinal=++clock->allocation_depth;int32_t index=-1;
 for(unsigned i=0;i<48;i++)if(clock->entries[i].selector==-1&&!--ordinal){index=(int32_t)i;break;}
 if(index>=0){struct ssx3_sound_clock_entry *entry=&clock->entries[index];
  release_payload(entry);entry->active=0;entry->selector=-1;entry->callback_pending=0;
  entry->selector=entry->remaining=interval;entry->callback=callback;
  entry->target=target;entry->payload_owner=payload_owner;entry->payload_release=release;
  memcpy(entry->payload,payload,sizeof entry->payload);entry->active=1;
 }
 --clock->allocation_depth;*game_index=index;if(attempted)*attempted=1;return leave_clock(clock,0);
}
int ssx3_sound_clock_schedule_owned(struct ssx3_sound_clock *clock,int32_t interval,
 ssx3_sound_clock_callback callback,void *target,void *payload_owner,void (*release)(void *),
 const int32_t payload[4],int32_t *game_index)
{return schedule_owned_attempt(clock,interval,callback,target,payload_owner,release,payload,game_index,NULL);}
int ssx3_sound_clock_schedule_attempt(struct ssx3_sound_clock *clock,int32_t interval,
 ssx3_sound_clock_callback callback,void *target,void *payload_owner,
 const int32_t payload[4],int32_t *game_index,int *attempted)
{if(!attempted)return EINVAL;return schedule_owned_attempt(clock,interval,callback,target,payload_owner,NULL,payload,game_index,attempted);}
int ssx3_sound_clock_schedule(struct ssx3_sound_clock *clock,int32_t interval,
 ssx3_sound_clock_callback callback,void *target,void *payload_owner,
 const int32_t payload[4],int32_t *game_index)
{return ssx3_sound_clock_schedule_owned(clock,interval,callback,target,payload_owner,NULL,payload,game_index);}
int ssx3_sound_clock_cancel_all_attempt(struct ssx3_sound_clock *clock,int *committed)
{
 if(!committed)return EINVAL;*committed=0;
 int error=enter_clock(clock);if(error)return error;
 for(unsigned i=0;i<48;i++){clock->entries[i].active=0;clock->entries[i].selector=-1;clock->entries[i].callback_pending=0;release_payload(&clock->entries[i]);}
 if(!clock->dispatch_depth)clock->resume_index=clock->resume_pending=clock->resume_faulted=0;
 *committed=1;return leave_clock(clock,0);
}
int ssx3_sound_clock_cancel_all(struct ssx3_sound_clock *clock)
{int committed=0;return ssx3_sound_clock_cancel_all_attempt(clock,&committed);}
int ssx3_sound_clock_cancel_callback_attempt(struct ssx3_sound_clock *clock,ssx3_sound_clock_callback callback,void *target,int *completed)
{
 if(!callback||!completed)return EINVAL;*completed=0;int error=enter_clock(clock);if(error)return error;
 for(unsigned i=0;i<48;i++){
  struct ssx3_sound_clock_entry *entry=&clock->entries[i];
  if(entry->callback==callback&&entry->target==target){entry->active=0;entry->selector=-1;entry->callback_pending=0;release_payload(entry);}
 }
 *completed=1;return leave_clock(clock,0);
}
int ssx3_sound_clock_cancel_callback(struct ssx3_sound_clock *clock,ssx3_sound_clock_callback callback,void *target)
{int completed=0;return ssx3_sound_clock_cancel_callback_attempt(clock,callback,target,&completed);}
int ssx3_sound_clock_has_payload(const struct ssx3_sound_clock *clock,const void *payload)
{
 if(!clock||!payload)return 0;
 for(unsigned i=0;i<48;i++)if(clock->entries[i].active&&clock->entries[i].payload_owner==payload)return 1;
 return 0;
}
int ssx3_sound_clock_retire_source(struct ssx3_sound_clock *clock)
{
 if(!clock||!clock->publication)return EINVAL;
 int error=enter_clock(clock);if(error)return error;
 if(clock->dispatch_depth)return leave_clock(clock,EBUSY);
 clock->source_stopped=1;
 /* This is the actual Source-owner retirement, not local language reload.
  * Periodic callbacks may continue ticking until their real unregister, but
  * no retired target or payload remains callable after this transfer. */
 for(unsigned i=0;i<48;i++){clock->entries[i].target=NULL;release_payload(&clock->entries[i]);}
 clock->resume_pending=clock->resume_faulted=0;return leave_clock(clock,0);
}
int ssx3_sound_clock_ready_to_retire(struct ssx3_sound_clock *clock)
{
 int error=enter_clock(clock);if(error)return error;
 if(clock->dispatch_depth)error=EBUSY;
 if(!error&&!clock->source_stopped)for(unsigned i=0;i<48;i++)if(clock->entries[i].active){error=EBUSY;break;}
 return leave_clock(clock,error);
}
static int dispatch_locked(struct ssx3_sound_clock *clock)
{
 if(!clock||!clock->publication)return EINVAL;
 if(clock->source_stopped)return EBUSY;
 if(!clock->dispatch_depth&&clock->resume_faulted)return EBUSY;
 if(clock->dispatch_depth==UINT32_MAX)return EOVERFLOW;
 unsigned start=clock->dispatch_depth==0&&clock->resume_pending?clock->resume_index:0;
 ++clock->dispatch_depth;int error=0,pending=0;unsigned i;
 for(i=start;i<48;i++){
  struct ssx3_sound_clock_entry *entry=&clock->entries[i];if(!entry->active)continue;
  uint32_t bits;
  if(entry->callback_pending)entry->callback_pending=0;
  else {bits=(uint32_t)entry->remaining-10u;memcpy(&entry->remaining,&bits,sizeof bits);
   if(entry->remaining>=5)continue;}
  if(!entry->callback){error=EINVAL;break;}
  struct ssx3_sound_clock_callback_result result=entry->callback(entry->target,entry);
  if(clock->dispatch_depth==1&&clock->resume_faulted){entry->callback_pending=1;error=ENOTSUP;break;}
  /* FFE50 reloads the live entry after the callback, which may reenter. */
  if(result.native_pending&&!result.native_error&&!result.game_result){
   entry->callback_pending=1;
   if(clock->dispatch_depth>1){error=ENOTSUP;clock->resume_faulted=1;}else pending=1;
   break;
  }
  if(result.game_result){entry->active=0;entry->selector=-1;entry->callback_pending=0;release_payload(entry);}
  else if(!result.native_error){bits=(uint32_t)entry->remaining+(uint32_t)entry->selector;memcpy(&entry->remaining,&bits,sizeof bits);entry->callback_pending=0;}
  else entry->callback_pending=1;
  if(result.native_error){error=result.native_error;break;}
 }
 if(clock->dispatch_depth==1){clock->resume_pending=error!=0||pending;clock->resume_index=(error||pending)?i:0;}
 else if(error||pending){clock->resume_faulted=1;if(!error)error=EBUSY;}
 --clock->dispatch_depth;return error;
}

int ssx3_sound_clock_dispatch(struct ssx3_sound_clock *clock)
{
 int error=enter_clock(clock);if(error)return error;
 return leave_clock(clock,dispatch_locked(clock));
}
