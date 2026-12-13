#include "native_input_engine.h"
#include "native_input_owner.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
static void capture(struct ssx3_native_engine_tick *base)
{
 struct ssx3_native_input_engine *owner=(struct ssx3_native_input_engine *)base;
 if(!atomic_load_explicit(&owner->capture_admitted,memory_order_acquire))return;
 int lock_error=pthread_mutex_lock(owner->replay_lock);if(lock_error){base->native_error=lock_error;return;}
 struct ssx3_native_replay_input *replay=atomic_load_explicit(&owner->capture_admitted,memory_order_acquire)?*owner->current_replay:NULL;
 int capture_error=0,okay=1;
 /* The original timer service is serialized. One MAIN round trip gathers
  * the four real device samples without letting host message latency keep
  * the engine's catch-up loop ahead of every other timer indefinitely.
  * Conversion and release publication stay on this original timer thread. */
 if(replay){struct ssx3_native_replay_batch batch;
  memset(&owner->input_failure,0,sizeof owner->input_failure);
  if(!ssx3_native_input_owner_capture(replay->input_owner,replay,&batch,&capture_error)){
   owner->input_failure.native_error=capture_error?capture_error:EIO;okay=0;
  }else {batch.deadline_ns=base->deadline_ns;
   okay=ssx3_native_replay_input_capture_finish(replay,&batch,&owner->input_failure);
   if(capture_error){if(!owner->input_failure.native_error)owner->input_failure.native_error=capture_error;okay=0;}
  }
 }
 if(replay&&!okay){
  int error=owner->input_failure.native_error;
  if(!error)error=EIO;base->native_error=error;
  fprintf(stderr,"native input sample stopped: tick=%u host=%u map=%u rumble=%u absent=%u cleanup=%u error=%d count=%u\n",
   base->count,(unsigned)owner->input_failure.host,(unsigned)owner->input_failure.map,
   (unsigned)owner->input_failure.rumble,(unsigned)owner->input_failure.absent_reason,(unsigned)owner->input_failure.cleanup,error,owner->input_failure.sample_count);
 }
 int unlock_error=pthread_mutex_unlock(owner->replay_lock);if(unlock_error&&!base->native_error)base->native_error=unlock_error;
}
static const struct ssx3_native_engine_tick_ops ops={capture};
void ssx3_native_input_engine_init(struct ssx3_native_input_engine *owner,struct ssx3_native_replay_input **current,pthread_mutex_t *lock)
{memset(owner,0,sizeof *owner);atomic_init(&owner->capture_admitted,1);owner->engine.ops=&ops;owner->engine.step=1.0f;owner->current_replay=current;owner->replay_lock=lock;}
void ssx3_native_input_engine_retire_capture(struct ssx3_native_input_engine *owner)
{atomic_store_explicit(&owner->capture_admitted,0,memory_order_release);}
