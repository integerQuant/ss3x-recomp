#include "native_audio_output_owner.h"
#include "native_audio_output_ring.h"
#include "native_audio_voice_pool.h"
#include "native_music_chunks.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>

struct ssx3_audio_output_owner {
 struct ssx3_audio_channel_actor *actor;
 struct ssx3_audio_voice_pool pool;
 struct ssx3_native_music_chunk_events events;
 struct ssx3_audio_output_ring *ring;
 int dispatch_pending,ready,closing;unsigned thread_refs;
};
int ssx3_audio_output_owner_prepare(struct ssx3_audio_output_owner **out,struct ssx3_audio_voice_process_state *process)
{
 if(!out||*out||!process)return EINVAL;
 struct ssx3_audio_output_owner *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 *out=o;
 int e=ssx3_native_audio_actor_open_storage(&o->actor);if(e)return e;
 e=ssx3_audio_voice_pool_open(&o->pool,o->actor,process);if(e)return e;
 /* 191E00 configures the software mixer for six interleaved output lanes. */
 o->pool.mixer_channels=6;
 /* 375BBC..375EBB holds 96 eight-byte deferred callbacks. */
 e=ssx3_native_music_chunk_events_open(&o->events,96);if(e)return e;
 return 0;
}
int ssx3_audio_output_owner_attach(struct ssx3_audio_output_owner *o,struct ssx3_native_audio_engine *engine,struct ssx3_audio_buffers *buffers)
{
 if(!o||!o->actor||!o->events.items||o->ring||o->ready||!engine||!buffers)return EINVAL;
 int error=ssx3_audio_output_ring_open(&o->ring,engine,buffers,o->actor);if(error)return error;
 o->ready=1;return 0;
}
struct ssx3_audio_channel_actor *ssx3_audio_output_owner_prepared_actor(struct ssx3_audio_output_owner *o)
{return o&&!o->closing?o->actor:NULL;}
int ssx3_audio_output_owner_open(struct ssx3_audio_output_owner **out,struct ssx3_native_audio_engine *engine,struct ssx3_audio_buffers *buffers,struct ssx3_audio_voice_process_state *process)
{
 if(!engine||!buffers)return EINVAL;int error=ssx3_audio_output_owner_prepare(out,process);
 if(!error)error=ssx3_audio_output_owner_attach(*out,engine,buffers);
 if(!error)error=ssx3_native_audio_actor_finish_default((*out)->actor);
 return error;
}
int ssx3_audio_output_owner_service(struct ssx3_audio_output_owner *o,uint32_t cursor)
{
 if(!o||!o->ready||o->closing||!o->actor||!o->ring||!o->events.items)return EINVAL;
 int e=ssx3_native_audio_actor_lock(o->actor);if(e)return e;
 /* 1921D0 invokes the real ring producer, then dispatches queued callbacks. */
 if(!o->dispatch_pending){
  e=ssx3_audio_output_ring_update(o->ring,cursor);
  if(!e)o->dispatch_pending=1;
 }
 if(!e){e=ssx3_native_music_chunk_events_dispatch(&o->events);if(!e)o->dispatch_pending=0;}
 int unlock=ssx3_native_audio_actor_unlock(o->actor);return e?e:unlock;
}
int ssx3_audio_output_owner_service_voice_position(struct ssx3_audio_output_owner *o,uint32_t position)
{
 enum { frame_bytes=12,ring_bytes=2400*frame_bytes,write_lead=32*frame_bytes };
 if(position>=ring_bytes||position%frame_bytes)return EINVAL;
 uint32_t cursor=position+write_lead;
 if(cursor>=ring_bytes)cursor-=ring_bytes;
 return ssx3_audio_output_owner_service(o,cursor);
}
struct ssx3_audio_channel_actor *ssx3_audio_output_owner_actor(struct ssx3_audio_output_owner *o)
{return o&&o->ready&&!o->closing?o->actor:NULL;}
struct ssx3_audio_voice_pool *ssx3_audio_output_owner_voice_pool(struct ssx3_audio_output_owner *o)
{return o&&o->ready&&!o->closing?&o->pool:NULL;}
struct ssx3_native_music_chunk_events *ssx3_audio_output_owner_events(struct ssx3_audio_output_owner *o)
{return o&&o->ready&&!o->closing?&o->events:NULL;}
struct ssx3_native_audio_voice *ssx3_audio_output_owner_voice(struct ssx3_audio_output_owner *o)
{return o&&o->ready&&!o->closing?ssx3_audio_output_ring_voice(o->ring):NULL;}
int ssx3_audio_output_owner_retain_thread(struct ssx3_audio_output_owner *o)
{
 if(!o||!o->actor)return EINVAL;
 if(!o->ready||o->closing)return EINVAL;if(o->thread_refs==UINT_MAX)return EOVERFLOW;
 o->thread_refs++;return 0;
}
int ssx3_audio_output_owner_release_thread(struct ssx3_audio_output_owner *o)
{
 if(!o||!o->actor)return EINVAL;
 if(!o->thread_refs)return EINVAL;o->thread_refs--;return 0;
}
int ssx3_audio_output_owner_retire_components(struct ssx3_audio_output_owner *o)
{
 if(!o)return EINVAL;
 /* Music streams borrow the callback owner even when its queue is empty.
  * Do not destroy that owner while any channel can still reference it. */
 if(o->actor){
  int e=ssx3_native_audio_actor_lock(o->actor);if(e)return e;
  int busy=o->thread_refs||o->dispatch_pending||o->actor->mix_pending||o->actor->render_pending||o->pool.groups!=NULL;
  for(size_t i=0;i<o->actor->slot_count;i++)
   if(o->actor->slots[i].kind!=SSX3_AUDIO_CHANNEL_FREE)busy=1;
  if(!busy)o->closing=1;
  e=ssx3_native_audio_actor_unlock(o->actor);if(e)return e;if(busy)return EBUSY;
 }
 if(o->ring){int e=ssx3_audio_output_ring_close(&o->ring);if(e)return e;}
 if(o->pool.actor){int e=ssx3_audio_voice_pool_close(&o->pool);if(e)return e;}
 if(o->events.items){int e=ssx3_native_music_chunk_events_close(&o->events);if(e)return e;}
 return 0;
}
int ssx3_audio_output_owner_close(struct ssx3_audio_output_owner **owner)
{
 if(!owner||!*owner)return EINVAL;struct ssx3_audio_output_owner *o=*owner;
 int error=ssx3_audio_output_owner_retire_components(o);if(error)return error;
 if(o->actor){int e=ssx3_native_audio_actor_close(&o->actor);if(e)return e;}
 free(o);*owner=NULL;return 0;
}
