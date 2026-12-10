#include "native_sound_object_records.h"
#include "native_sound_process.h"
#include "native_grid_object.h"
#include "native_grid_actor_binding.h"
#include "native_grid_class4_owner.h"
#include "native_game_process_context.h"
#include "native_process_callbacks.h"
#include "native_wscript_process.h"
#include <limits.h>
#include "native_audio_event.h"
#include "native_audio_voice_pool.h"
#include "native_audio_voice_pool_actor.h"
#include "native_sound_cancel_outcome.h"
#include "native_music_voice.h"
#include "native_game_services.h"
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* The monitor can outlive a physical Source slot. Its native attachment loan
 * keeps this position and object allocation alive even after replacement. */
struct ssx3_sound_object_position {
 struct ssx3_sound_attachment_owner owner;
 struct ssx3_sound_context_attachment attachment;
 struct ssx3_grid_object *object;
 struct ssx3_wscript_process *failure_script;
 struct ssx3_grid_object *failure_scope;
 struct ssx3_audio_event_retained partial;
 struct ssx3_sound_bank_monitor *monitor;
 int32_t handle,frame;
 unsigned frame_active,started,stopped;
 int failure,retire_error,retire_operation_error;unsigned retire_active,retire_cancelling,retire_pending_io,retire_pending_audio;const void *retire_owner;
};
static void destroy_position(void *p)
{
 struct ssx3_sound_object_position *x=p;
 if(x->failure_scope)ssx3_grid_object_query_release(x->failure_scope);
 ssx3_grid_object_property_release(x->object);free(x);
}
static int position(struct ssx3_sound_object_position *x,int32_t bone)
{
 struct ssx3_grid_object *o=x->object;float matrix[16];int e;
 if(!o->actor)return ENODATA;
 /* +60 gets root, +64 chooses between +70 and the object's +40. */
 if(bone==-1){if(!o->actor->object)return ENODATA;
  e=ssx3_grid_actor_object_part_transform(o->actor->object,-1,matrix);}
 else if(o->actor->kind==SSX3_GRID_ACTOR_CLASS4||o->actor->kind==SSX3_GRID_ACTOR_BASIC||
         o->actor->kind==SSX3_GRID_ACTOR_CLASS14){if(!o->actor->object)return ENODATA;
  e=ssx3_grid_actor_object_part_transform(o->actor->object,bone,matrix);}
 else if(o->actor->kind==SSX3_GRID_ACTOR_CLASS0||o->actor->kind==SSX3_GRID_ACTOR_CLASS15||
         o->actor->kind==SSX3_GRID_ACTOR_CLASS5||o->actor->kind==SSX3_GRID_ACTOR_CLASS9||
         o->actor->kind==SSX3_GRID_ACTOR_DISABLED||o->actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS||
         o->actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||o->actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL)
  {memcpy(matrix,o->draw.lighting_subject.transform,sizeof matrix);e=0;}
 else return ENOTSUP;
 if(!e)memcpy(x->attachment.values,matrix+12,sizeof x->attachment.values);
 return e;
}
static int admit(struct ssx3_native_sound_context *s)
{
 if(!s||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->process->published!=s||s->source_stopped||s->process->retiring||s->process->closing)return EBUSY;
 return 0;
}
static int retire_slot(struct ssx3_native_sound_context *s,unsigned i,const void *caller,int cancelling,struct ssx3_sound_cancel_outcome *out)
{
 memset(out,0,sizeof *out);if(!s||i>=30||!caller||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 struct ssx3_sound_object_position *x=s->gameplay_active_sounds[i].position;
 if(s->gameplay_active_sounds[i].active!=1){out->completed=1;return 0;}if(!x)return ENODATA;
 if(x->retire_owner&&x->retire_owner!=caller)return EBUSY;
 if(!cancelling&&x->retire_cancelling)return x->retire_operation_error?x->retire_operation_error:EBUSY;
 if(cancelling&&!x->retire_cancelling)x->retire_cancelling=1;
 x->retire_owner=caller;x->retire_active=1;x->retire_pending_io=x->retire_pending_audio=0;if(x->failure&&!x->retire_operation_error)x->retire_operation_error=x->failure;
 if(caller==&s->object_stop)s->object_stop.retiring_position=x;
 int e=0;
 if(!x->stopped){struct ssx3_sound_monitor_outcome child={0};
  e=ssx3_sound_inherited_stop_monitor(&s->inherited,1,s->gameplay_active_sounds[i].handle,0.0f,&child);
  if(child.consumed_error&&!x->retire_error)x->retire_error=child.consumed_error;
  if(!child.backend_completed){x->retire_pending_io=child.pending_io&&!child.consumed_error;x->retire_pending_audio=child.pending_audio&&!child.consumed_error;goto pending;}
  x->stopped=1;if(e&&!x->retire_error)x->retire_error=e;
 }
 if(x->failure&&x->started&&!x->monitor&&x->handle>=0){struct ssx3_audio_voice_pool *pool=s->process->device.tick.pool;
  if(!pool||!pool->actor){e=ENODEV;goto pending;}e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto pending;
  struct ssx3_audio_voice_group *voice=pool_lookup_locked(pool,(uint32_t)x->handle);int v=voice?ssx3_audio_voice_pool_release_locked(pool,voice):0;
  if(!v)x->handle=-1;int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(unlock){x->retire_pending_audio=0;if(!x->retire_error)x->retire_error=unlock;}
  if(v){e=v;goto pending;}
 }
 if(x->frame_active){if(s->inherited.context.depth!=x->frame){e=EBUSY;goto pending;}
  e=ssx3_sound_context_pop(&s->inherited.context);if(e)goto pending;x->frame_active=0;}
 if(x->partial.count||x->partial.cleanup_error){struct ssx3_sound_cancel_outcome child={0};e=ssx3_audio_event_retained_abort_continue(s->process->device.tick.pool,&x->partial,&child);
  if(child.operation_error&&!x->retire_operation_error)x->retire_operation_error=child.operation_error;
  if(child.cleanup_error&&!x->retire_error)x->retire_error=child.cleanup_error;if(!child.completed){x->retire_pending_audio=child.pending;goto pending;}
 }
 *out=(struct ssx3_sound_cancel_outcome){1,x->retire_operation_error,x->retire_error};
 if(s->object_stop.retiring_position==x)s->object_stop.retiring_position=NULL;
 s->gameplay_active_sounds[i].active=0;s->gameplay_active_sounds[i].position=NULL;ssx3_sound_attachment_owner_release(&x->owner);return out->cleanup_error;
pending:
 out->operation_error=x->retire_operation_error;out->cleanup_error=x->retire_error;
 out->pending=(x->retire_pending_io||x->retire_pending_audio)&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_sound_object_retire_object_continue(struct ssx3_native_sound_context *s,struct ssx3_grid_object *object,const void *owner,int *pending,struct ssx3_sound_cancel_outcome *out)
{
 if(!pending||!out)return EINVAL;*pending=0;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!object||!owner||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;if(!actor)return ENODEV;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;int first=0,complete=1;
 for(unsigned i=0;i<30;i++){struct ssx3_sound_object_position *x=s->gameplay_active_sounds[i].position;
  if(s->gameplay_active_sounds[i].active!=1)continue;if(!x){error=ENODATA;complete=0;break;}if(x->object!=object&&x->failure_scope!=object)continue;
  struct ssx3_sound_cancel_outcome child={0};int e;
  if(x->failure&&x->failure_script&&x->failure_scope){struct ssx3_wscript_process *script=x->failure_script;
   if(script->vm_depth||script->vm_continuation||script->current_contact||script->current_impact){error=EBUSY;complete=0;break;}
   struct ssx3_grid_object *scope=x->failure_scope;
   e=ssx3_sound_object_abort_failed_continue(s,script,scope,&child);
  }else {if(s->object_abort.active){error=EBUSY;complete=0;break;}e=retire_slot(s,i,x->retire_owner==s?s:owner,x->retire_cancelling,&child);}
  if(child.operation_error&&!out->operation_error)out->operation_error=child.operation_error;
  if(child.cleanup_error&&!out->cleanup_error)out->cleanup_error=child.cleanup_error;
  if(!child.completed){
   if(child.pending&&!out->operation_error&&!out->cleanup_error)*pending=1;
   error=e?e:EBUSY;complete=0;break;}
  if(e&&!first)first=e;if(e&&!child.operation_error&&!child.cleanup_error&&!out->cleanup_error)out->cleanup_error=e;
 }
 int unlock=ssx3_native_audio_actor_unlock(actor);if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;
 if(unlock)*pending=0;out->pending=*pending;out->completed=complete;return error?error:first?first:out->cleanup_error;
}
int ssx3_sound_object_retire_slot_continue(struct ssx3_native_sound_context *s,unsigned i,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;return retire_slot(s,i,s,1,out);
}
int ssx3_sound_object_retire_slot(struct ssx3_native_sound_context *s,unsigned i,int *done)
{
 if(!done)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int e=retire_slot(s,i,s,0,&out);
 *done=(int)out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
/* 10FA00 compares object and sound id, not the third (bone) argument. */
int ssx3_sound_object_stop_matching(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *script,
 struct ssx3_grid_object *object,int32_t sound_id,int32_t bone,int *done)
{
 (void)bone;if(!s||!script||!object||!done)return EINVAL;*done=0;if(s->object_abort.active)return EBUSY;
 if(!s->process||!s->process->callbacks||!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->object_stop.aborting)return EBUSY;
 if(!s->object_stop.object){
  if(script->object_stop_borrowers==UINT_MAX)return EOVERFLOW;
  int borrow=ssx3_wscript_actor_acquire(script);if(borrow)return borrow;
  if(!ssx3_grid_object_property_retain(object)){ssx3_wscript_actor_release(script);return EOVERFLOW;}
  ++script->object_stop_borrowers;s->object_stop.script=script;
  s->object_stop.owner=script->vm_native_owner;s->object_stop.generation=script->vm_native_generation;
  s->object_stop.object=object;s->object_stop.sound_id=sound_id;s->object_stop.cursor=0;s->object_stop.first_error=0;
 }else if(s->object_stop.script!=script||s->object_stop.owner!=script->vm_native_owner||
  s->object_stop.generation!=script->vm_native_generation||s->object_stop.object!=object||s->object_stop.sound_id!=sound_id)return EBUSY;
 struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;if(!actor)return ENODEV;
 int e=ssx3_native_audio_actor_lock(actor);if(e)return e;
 while(s->object_stop.cursor<30){unsigned i=s->object_stop.cursor;
  struct ssx3_sound_object_position *x=s->gameplay_active_sounds[i].position;
  if(s->gameplay_active_sounds[i].active==1&&!x){e=ENODATA;break;}
  if(s->gameplay_active_sounds[i].active==1&&x->object==object&&s->gameplay_active_sounds[i].sound_id==sound_id){
   struct ssx3_sound_cancel_outcome child={0};e=retire_slot(s,i,&s->object_stop,0,&child);
   int failure=child.operation_error?child.operation_error:child.cleanup_error;if(failure&&!s->object_stop.first_error)s->object_stop.first_error=failure;
   if(!child.completed)break;
   if(e&&!s->object_stop.first_error)s->object_stop.first_error=e;
  }
  ++s->object_stop.cursor;
 }
 if(s->object_stop.cursor==30){int first=s->object_stop.first_error;
  struct ssx3_wscript_process *script_owner=s->object_stop.script;
  int release=ssx3_wscript_actor_release(script_owner);if(release)e=release;
  else {--script_owner->object_stop_borrowers;ssx3_grid_object_property_release(s->object_stop.object);
   memset(&s->object_stop,0,sizeof s->object_stop);*done=1;e=first;}}
 int unlock=ssx3_native_audio_actor_unlock(actor);return e?e:unlock;
}
int ssx3_sound_object_stop_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);if(!s||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(!s->object_stop.object){out->completed=1;return 0;}
 struct ssx3_wscript_process *p=s->object_stop.script;if(!p||!p->object_stop_borrowers)return EINVAL;
 struct ssx3_sound_object_position *retiring=s->object_stop.retiring_position;
 if(retiring&&(s->object_stop.cursor>=30||s->gameplay_active_sounds[s->object_stop.cursor].active!=1||s->gameplay_active_sounds[s->object_stop.cursor].position!=retiring||retiring->retire_owner!=&s->object_stop))return EINVAL;
 if(!s->object_stop.aborting){s->object_stop.aborting=1;s->object_stop.cancel.operation_error=s->object_stop.first_error;
  struct ssx3_sound_object_position *x=retiring;
  if(x){
   int old=x->retire_operation_error?x->retire_operation_error:x->retire_error;
   if(old&&!s->object_stop.cancel.operation_error)s->object_stop.cancel.operation_error=old;
   if(x->retire_error&&!s->object_stop.cancel.cleanup_error)s->object_stop.cancel.cleanup_error=x->retire_error;
   x->retire_error=0;x->retire_owner=NULL;x->retire_cancelling=1;s->object_stop.retiring_position=NULL;
  }
 }
 *out=s->object_stop.cancel;int e=ssx3_wscript_actor_release(p);if(e)return e;
 --p->object_stop_borrowers;ssx3_grid_object_property_release(s->object_stop.object);
 out->completed=1;memset(&s->object_stop,0,sizeof s->object_stop);return out->cleanup_error;
}
int ssx3_sound_object_stop_abort_owned_continue(struct ssx3_native_sound_context *s,const void *owner,uint64_t generation,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);if(!s||!owner||!generation)return EINVAL;
 if(!s->object_stop.object||s->object_stop.owner!=owner||s->object_stop.generation!=generation){out->completed=1;return 0;}
 return ssx3_sound_object_stop_abort_continue(s,out);
}
int ssx3_sound_object_stop_abort(struct ssx3_native_sound_context *s)
{
 struct ssx3_sound_cancel_outcome out={0};return ssx3_sound_object_stop_abort_continue(s,&out);
}
int ssx3_sound_object_stop_abort_owned(struct ssx3_native_sound_context *s,const void *owner,uint64_t generation)
{
 struct ssx3_sound_cancel_outcome out={0};return ssx3_sound_object_stop_abort_owned_continue(s,owner,generation,&out);
}
int ssx3_sound_object_observe(struct ssx3_native_sound_context *s,const struct ssx3_grid_object *o,size_t *object_count,size_t *scope_count)
{
 if(!s||!o||!object_count||!scope_count||!s->inherited.clock.actor)return EINVAL;
 *object_count=*scope_count=0;int e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 for(unsigned i=0;i<30;i++){struct ssx3_sound_object_position *x=s->gameplay_active_sounds[i].position;
  if(s->gameplay_active_sounds[i].active==1&&x){if(x->object==o)++*object_count;if(x->failure_scope==o)++*scope_count;}
 }
 return ssx3_native_audio_actor_unlock(s->inherited.clock.actor);
}
int ssx3_sound_object_update(struct ssx3_native_sound_context *s)
{
 int e=admit(s);if(e)return e;if(s->object_abort.active||s->object_stop.object)return EBUSY;
 for(unsigned i=0;i<30;i++)if(s->gameplay_active_sounds[i].active==1){
  struct ssx3_sound_object_position *x=s->gameplay_active_sounds[i].position;
  if(!x)return ENODATA;if(x->failure)return x->failure;
  if(!x->object->actor){int done=0;e=ssx3_sound_object_retire_slot(s,i,&done);if(e||!done)return e?e:EBUSY;}
  else {e=position(x,s->gameplay_active_sounds[i].bone);if(e)return e;}
 }
 return 0;
}
static int object_start_locked(struct ssx3_native_sound_context *s,struct ssx3_grid_object *o,int32_t id,int32_t bone,struct ssx3_wscript_process *script,struct ssx3_grid_object *scope)
{
 int e=admit(s);if(e)return e;if(!o)return EINVAL;if(s->object_abort.active||s->object_stop.object)return EBUSY;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();if(!p)return ENODEV;
 if(!id)return 0;
 int32_t course_id=0;
 if(id==102){int present=0,native=0;
  if(!ssx3_game_services_kind0_present(s->process->services,&present,&native))return native?native:EIO;
  int32_t course=p->game_mode.selection.course;if(course<0||course>=23)return ERANGE;
  course_id=p->game_mode.map_catalog.course_id[course];if(!course_id)return 0;
 }
 if(s->game_audio.map_effect_handle>=0||!o->actor)return 0;
 for(unsigned i=0;i<30;i++)if(s->gameplay_active_sounds[i].active==1&&
   s->gameplay_active_sounds[i].position&&s->gameplay_active_sounds[i].position->object==o&&s->gameplay_active_sounds[i].sound_id==id){
  int done=0;e=ssx3_sound_object_retire_slot(s,i,&done);if(e||!done)return e?e:EBUSY;break;}
 unsigned slot=0;while(slot<30&&s->gameplay_active_sounds[slot].active)++slot;if(slot==30)return 0;
 if(!ssx3_grid_object_property_retain(o))return EOVERFLOW;
 struct ssx3_sound_object_position *x=calloc(1,sizeof *x);if(!x){ssx3_grid_object_property_release(o);return ENOMEM;}
 atomic_init(&x->owner.references,1);x->owner.destroy=destroy_position;x->owner.receiver=x;
 x->object=o;
 if(scope&&!ssx3_grid_object_query_retain(scope)){ssx3_sound_attachment_owner_release(&x->owner);return EBUSY;}
 x->failure_script=script;x->failure_scope=scope;x->handle=-1;x->attachment.owner=&x->owner;x->attachment.vector=x->attachment.values;
 e=position(x,bone);if(e){fprintf(stderr,"NATIVE31_SOUND_DIAG leaf=position error=%d bone=%d actor=%d class=%d\n",e,bone,o->actor?(int)o->actor->kind:-1,o->actor?o->actor->source_class:-1);ssx3_sound_attachment_owner_release(&x->owner);return e;}
 s->gameplay_active_sounds[slot].active=1;s->gameplay_active_sounds[slot].position=x;
 s->gameplay_active_sounds[slot].handle=-1;s->gameplay_active_sounds[slot].sound_id=id;s->gameplay_active_sounds[slot].bone=bone;
 if(id==201){int present=0,native=0;
  if(!ssx3_game_services_kind0_present(s->process->services,&present,&native)){x->failure=native?native:EIO;return x->failure;}
  int32_t course=p->game_mode.selection.course;if(course<0||course>=23){x->failure=ERANGE;return x->failure;}
  course_id=p->game_mode.map_catalog.course_id[course];
 }
 int32_t bank,instrument;if(id<100){bank=2;instrument=id;}else if(id<150){bank=8;instrument=id-100;}
 else if(id<200){bank=9;instrument=id-150;}else {bank=4;instrument=id-200;}
 if(instrument<0||(size_t)bank>=s->inherited.effects.count){x->failure=ERANGE;return x->failure;}
 struct ssx3_sound_context *c=&s->inherited.context;e=ssx3_sound_context_push(c);if(e){x->failure=e;return e;}
 x->frame=c->depth;x->frame_active=1;int frame=c->depth,volume=c->base_volume[frame];
 c->volume_control[frame]=&s->settings.values[5].effective;c->attachment[frame]=&x->attachment;
 float range=(id==201&&course_id==8)?400.0f:300.0f;memcpy(&c->radius[frame],&range,4);memcpy(&c->vanish[frame],&range,4);
 c->map_to_max_volume[frame]=(id==201&&course_id==8)?50:80;
 c->base_volume[frame]=0;c->current[frame].layer.volume=0;
 struct ssx3_script_sound_effect *effect=&s->inherited.effects.states[bank];
 int32_t bank_slot=effect->state==1?effect->bank_slot:-1;
 struct ssx3_audio_event_result r=ssx3_audio_event_start_owned(&s->process->device.banks,s->process->device.tick.pool,
  &s->process->device.notifications,&s->process->device.random,(int16_t)bank_slot,(size_t)instrument,&c->current[frame],&x->partial);
 x->started=1;x->handle=r.game_result;s->gameplay_active_sounds[slot].handle=r.game_result;
 e=r.native_error?r.native_error:r.partial?EIO:0;
 if(e)fprintf(stderr,"NATIVE31_SOUND_DIAG leaf=audio_event error=%d bank=%d slot=%d instrument=%d result=%d partial=%d retained=%zu\n",e,bank,bank_slot,instrument,r.game_result,r.partial,x->partial.count);
 if(!e&&(r.game_result>=0||!c->close_on_end[frame])){
  e=ssx3_sound_monitor_open_effect(&s->inherited,r.game_result,-1,instrument,volume,&x->monitor);
  if(x->monitor)x->monitor->bank_slot=bank_slot;
 }
 if(!e){e=ssx3_sound_context_pop(c);if(!e)x->frame_active=0;}
 if(e)x->failure=e;
 else {if(x->failure_scope)ssx3_grid_object_query_release(x->failure_scope);x->failure_scope=NULL;x->failure_script=NULL;}
 return e;
}
int ssx3_sound_object_start(struct ssx3_native_sound_context *s,struct ssx3_grid_object *o,int32_t id,int32_t bone,struct ssx3_wscript_process *script,struct ssx3_grid_object *scope)
{
 int e=admit(s);if(e)return e;if(!o)return EINVAL;if(!id)return 0;
 e=ssx3_sound_source_context_enter(s);if(e)return e;
 e=object_start_locked(s,o,id,bone,script,scope);
 int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);return e?e:unlock;
}

int ssx3_sound_object_abort_failed_continue(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *script,struct ssx3_grid_object *scope,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);if(!s||!script||!scope||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;int e=0,waiting=0;
 if(s->object_abort.active&&(s->object_abort.script!=script||s->object_abort.scope!=scope))return EBUSY;
 if(!s->object_abort.active){s->object_abort.active=1;s->object_abort.script=script;s->object_abort.scope=scope;}
 struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;if(!actor)return ENODEV;
 e=ssx3_native_audio_actor_lock(actor);if(e)goto pending;
 while(s->object_abort.cursor<30){unsigned i=s->object_abort.cursor;struct ssx3_sound_object_position *x=s->gameplay_active_sounds[i].position;
  if(s->gameplay_active_sounds[i].active==1&&x&&x->failure&&x->failure_script==script&&x->failure_scope==scope){struct ssx3_sound_cancel_outcome child={0};
   e=retire_slot(s,i,s,1,&child);
   if(child.operation_error&&!s->object_abort.cancel.operation_error)s->object_abort.cancel.operation_error=child.operation_error;
   if(child.cleanup_error&&!s->object_abort.cancel.cleanup_error)s->object_abort.cancel.cleanup_error=child.cleanup_error;
   if(!child.completed){waiting=child.pending;break;}
  }
  ++s->object_abort.cursor;
 }
 {int unlock=ssx3_native_audio_actor_unlock(actor);if(unlock&&!s->object_abort.cancel.cleanup_error)s->object_abort.cancel.cleanup_error=unlock;if(!e)e=unlock;}
 if(s->object_abort.cursor==30){*out=s->object_abort.cancel;out->completed=1;memset(&s->object_abort,0,sizeof s->object_abort);return out->cleanup_error;}
pending:*out=s->object_abort.cancel;out->pending=waiting&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_sound_object_abort_failed(struct ssx3_native_sound_context *s,struct ssx3_wscript_process *script,struct ssx3_grid_object *scope,int *done)
{
 if(!done)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_object_abort_failed_continue(s,script,scope,&out);
 *done=(int)out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
