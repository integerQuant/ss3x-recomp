#include "native_sound_player_queue.h"
#include "native_sound_process.h"
#include "native_grid_object.h"
#include "native_process_callbacks.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static uint32_t count(const struct ssx3_native_sound_context *o)
{return (o->sound_handle_ring.write+o->sound_handle_ring.capacity-o->sound_handle_ring.read)%o->sound_handle_ring.capacity;}
static struct ssx3_sound_queue_word peek(const struct ssx3_native_sound_context *o,uint32_t index)
{return index<count(o)?o->sound_handle_ring.entries[(o->sound_handle_ring.read+index)%o->sound_handle_ring.capacity]:(struct ssx3_sound_queue_word){.value=-1};}
static void release(struct ssx3_sound_queue_word w)
{if(w.object){if(w.life)ssx3_scene_spatial_lifetime_release(w.life);else ssx3_grid_object_property_release(w.object);}}
static struct ssx3_sound_queue_word take(struct ssx3_native_sound_context *o)
{
 struct ssx3_sound_queue_word w={.value=-1};
 if(o->sound_handle_ring.read!=o->sound_handle_ring.write){w=o->sound_handle_ring.entries[o->sound_handle_ring.read];
  memset(&o->sound_handle_ring.entries[o->sound_handle_ring.read],0,sizeof w);
  o->sound_handle_ring.read=(o->sound_handle_ring.read+1)%o->sound_handle_ring.capacity;}
 return w;
}
static void skip(struct ssx3_native_sound_context *o){release(take(o));}
static void put(struct ssx3_native_sound_context *o,struct ssx3_sound_queue_word w)
{
 uint32_t next=(o->sound_handle_ring.write+1)%o->sound_handle_ring.capacity;
 if(next!=o->sound_handle_ring.read){o->sound_handle_ring.entries[o->sound_handle_ring.write]=w;o->sound_handle_ring.write=next;}
 else release(w);
}
static void put_int(struct ssx3_native_sound_context *o,int32_t n){put(o,(struct ssx3_sound_queue_word){.value=n});}
static int valid(struct ssx3_native_sound_context *o)
{return o&&o->sound_handle_ring.capacity&&o->sound_handle_ring.entries;}
static int contains(struct ssx3_native_sound_context *o,int32_t kind,struct ssx3_grid_object *object,int32_t subject,int *found)
{
 if(!valid(o)||!found)return EINVAL;if(o->player_queue_failure)return o->player_queue_failure;
 *found=0;uint32_t size=count(o);
 for(uint32_t i=0;i<size;i+=5){struct ssx3_sound_queue_word w=peek(o,i),s=peek(o,i+4);
  if(object?w.object!=object:(w.object||w.value!=kind))continue;
  if(s.object)return ENOTSUP;if(s.value!=subject)continue;
  struct ssx3_sound_queue_word h=peek(o,i+1);if(h.object)return ENOTSUP;
  int32_t handle=h.value;if(!handle){*found=1;return 0;}
  struct ssx3_sound_bank_monitor *m=NULL;int e=ssx3_sound_inherited_find_monitor(&o->inherited,1,handle,&m);if(e)return e;
  if(m){*found=1;return 0;}
 }
 return 0;
}
int ssx3_sound_player_queue_contains(struct ssx3_native_sound_context *o,int32_t kind,int32_t subject,int *found)
{return contains(o,kind,NULL,subject,found);}
int ssx3_sound_player_queue_contains_object(struct ssx3_native_sound_context *o,struct ssx3_grid_object *object,int32_t subject,int *found)
{if(!object)return EINVAL;return contains(o,0,object,subject,found);}
static int add(struct ssx3_native_sound_context *o,struct ssx3_sound_queue_word first,int32_t handle,int32_t ticks,int32_t parameter,int32_t subject)
{
 if(!valid(o)){release(first);return EINVAL;}if(o->player_queue_failure){release(first);return o->player_queue_failure;}
 if((o->sound_handle_ring.write+1)%o->sound_handle_ring.capacity==o->sound_handle_ring.read){
  if(peek(o,1).object){release(first);return ENOTSUP;}
  skip(o);struct ssx3_sound_queue_word old=take(o);struct ssx3_sound_monitor_outcome outcome={0};
  int e=ssx3_sound_inherited_stop_monitor(&o->inherited,1,old.value,0.0f,&outcome);release(old);
  if(e||!outcome.backend_completed){if(!e)e=EBUSY;o->player_queue_evict.active=1;o->player_queue_evict.stop_done=outcome.backend_completed;
   o->player_queue_evict.error=e;o->player_queue_evict.old_handle=old.value;
   o->player_queue_evict.first=first;o->player_queue_evict.handle=handle;o->player_queue_evict.ticks=ticks;
   o->player_queue_evict.parameter=parameter;o->player_queue_evict.subject=subject;o->player_queue_failure=e;return e;}skip(o);skip(o);skip(o);
 }
 put(o,first);put_int(o,handle);put_int(o,ticks);put_int(o,parameter);put_int(o,subject);return 0;
}
int ssx3_sound_player_queue_abort_eviction_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!valid(o)||!o->process||!o->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(!o->player_queue_evict.active){out->completed=1;return 0;}
 out->operation_error=o->player_queue_evict.error;out->cleanup_error=o->player_queue_evict.cleanup_error;
 if(!o->player_queue_evict.cancel_active){int diagnostic=0;
  int e=ssx3_sound_inherited_handoff_stop_error(&o->inherited,1,o->player_queue_evict.old_handle,&diagnostic);if(e)return e;
  if(diagnostic&&!o->player_queue_evict.error)o->player_queue_evict.error=diagnostic;
  o->player_queue_evict.cancel_active=1;
 }
 if(!o->player_queue_evict.stop_done){struct ssx3_sound_monitor_outcome child={0};
  int e=ssx3_sound_inherited_stop_monitor(&o->inherited,1,o->player_queue_evict.old_handle,0.0f,&child);
  if(child.consumed_error&&!o->player_queue_evict.cleanup_error)o->player_queue_evict.cleanup_error=child.consumed_error;
  if(child.backend_completed){o->player_queue_evict.stop_done=1;if(e&&!o->player_queue_evict.cleanup_error)o->player_queue_evict.cleanup_error=e;}
  if(!o->player_queue_evict.stop_done){out->operation_error=o->player_queue_evict.error;out->cleanup_error=o->player_queue_evict.cleanup_error;return e?e:EBUSY;}
 }
 skip(o);skip(o);skip(o);
 put(o,o->player_queue_evict.first);put_int(o,o->player_queue_evict.handle);put_int(o,o->player_queue_evict.ticks);
 put_int(o,o->player_queue_evict.parameter);put_int(o,o->player_queue_evict.subject);
 out->operation_error=o->player_queue_evict.error;out->cleanup_error=o->player_queue_evict.cleanup_error;
 memset(&o->player_queue_evict,0,sizeof o->player_queue_evict);o->player_queue_failure=0;out->completed=1;return out->cleanup_error;
}
int ssx3_sound_player_queue_abort_eviction(struct ssx3_native_sound_context *o,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_player_queue_abort_eviction_continue(o,&out);*completed=(int)out.completed;
 return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_sound_player_queue_add(struct ssx3_native_sound_context *o,int32_t kind,int32_t handle,int32_t ticks,int32_t parameter,int32_t subject)
{return add(o,(struct ssx3_sound_queue_word){.value=kind},handle,ticks,parameter,subject);}
int ssx3_sound_player_queue_add_object(struct ssx3_native_sound_context *o,struct ssx3_grid_object *object,int32_t handle,int32_t ticks,int32_t parameter,int32_t subject)
{
 if(!object)return EINVAL;struct ssx3_sound_queue_word w={.object=object,.life=object->spatial.lifetime};
 if(w.life){if(!ssx3_scene_spatial_lifetime_retain(w.life))return EBUSY;}
 else if(!ssx3_grid_object_property_retain(object))return EBUSY;
 return add(o,w,handle,ticks,parameter,subject);
}
int ssx3_sound_player_queue_update(struct ssx3_native_sound_context *o)
{
 if(!valid(o)||!o->inherited.clock.actor)return EINVAL;if(o->player_queue_failure)return o->player_queue_failure;
 int e=ssx3_native_audio_actor_lock(o->inherited.clock.actor);if(e)return e;uint32_t size=count(o)/5u;
 while(size--){
  if(peek(o,1).object||peek(o,2).object||peek(o,3).object||peek(o,4).object){e=ENOTSUP;break;}
  struct ssx3_sound_queue_word kind=take(o),handle=take(o),deadline=take(o),stop=take(o),subject=take(o);
  int keep=handle.value>=0;
  if(keep&&handle.value){struct ssx3_sound_bank_monitor *m=NULL;e=ssx3_sound_inherited_find_monitor(&o->inherited,1,handle.value,&m);if(e){release(kind);release(handle);release(deadline);release(stop);release(subject);break;}if(!m)keep=0;}
  int32_t now;memcpy(&now,&o->inherited.clock.ticks,4);
  if(keep&&(now<deadline.value||deadline.value==-1)){put(o,kind);put(o,handle);put(o,deadline);put(o,stop);put(o,subject);continue;}
  if(keep&&stop.value){struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_inherited_stop_monitor(&o->inherited,1,handle.value,0.0f,&outcome);}
  release(kind);release(handle);release(deadline);release(stop);release(subject);if(e)break;
 }
 if(e)o->player_queue_failure=e;int unlock=ssx3_native_audio_actor_unlock(o->inherited.clock.actor);return e?e:unlock;
}
int ssx3_sound_player_queue_deadline(struct ssx3_native_sound_context *o,int32_t kind,int32_t deadline,int32_t subject)
{
 if(!valid(o))return EINVAL;if(o->player_queue_failure)return o->player_queue_failure;uint32_t size=count(o);
 while(size--){
  if(peek(o,1).object||peek(o,2).object||peek(o,3).object||peek(o,4).object)return ENOTSUP;
  struct ssx3_sound_queue_word a=take(o),b=take(o),c=take(o),d=take(o),e=take(o);
  if(!a.object&&a.value==kind&&!e.object&&e.value==subject)c.value=deadline;
  put(o,a);put(o,b);put(o,c);put(o,d);put(o,e);
 }return 0;
}
void ssx3_sound_player_queue_dispose(struct ssx3_native_sound_context *o)
{if(!o)return;if(o->sound_handle_ring.entries){while(count(o))skip(o);free(o->sound_handle_ring.entries);}memset(&o->sound_handle_ring,0,sizeof o->sound_handle_ring);}
