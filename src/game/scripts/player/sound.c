#include "scripts/player/player_script.h"
#include "audio/process/sound_process.h"
#include "audio/process/sound_inherited.h"
#include "services/process/process_callbacks.h"
#include "scripts/runtime/script_event_value.h"
#include <errno.h>

/* 23FC0's initial four FF260 lookups. A monitor is a synchronous borrow;
 * neither its handle nor the real native error is replaced with a synthetic
 * completion. The caller keeps cursor with its actual pending update. */
int ssx3_player_script_sound_reap(struct ssx3_player_script *o,
 struct ssx3_native_sound_context *sound,unsigned *cursor)
{
 if(!o||!sound||!sound->process||!sound->process->callbacks||!cursor||*cursor>4)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 while(*cursor<4){
  int32_t *handle=&o->sound_handles[*cursor];
  if(*handle>=0){
   struct ssx3_sound_bank_monitor *monitor=NULL;
   int error=ssx3_sound_inherited_find_monitor(&sound->inherited,1,*handle,&monitor);
   if(error)return error;
   if(!monitor)*handle=-1;
  }
  ++*cursor;
 }
 return 0;
}

/* 24196..241F9: retire slots absent from the actual local-one active list.
 * `cursor` and `pending_error` belong to the admitted script update, so a
 * late unlock error cannot stop a completed monitor twice. */
int ssx3_player_script_sound_retire_inactive(struct ssx3_player_script *o,
 struct ssx3_native_sound_context *sound,const struct ssx3_native_script_event_item *events,
 unsigned *cursor,int *pending_error)
{
 if(!o||!sound||!sound->process||!sound->process->callbacks||!cursor||!pending_error||*cursor>4)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 unsigned active=0;
 for(const struct ssx3_native_script_event_item *e=events;e;e=e->next){
  if(e->slot>=4)return ERANGE;
  active|=1u<<e->slot;
 }
 while(*cursor<4){
  int32_t *handle=&o->sound_handles[*cursor];
  if(!(active&(1u<<*cursor))&&*handle>=0){
   struct ssx3_sound_monitor_outcome outcome={0};
   int error=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,*handle,0.0f,&outcome);
   if(outcome.consumed_error&&!*pending_error)*pending_error=outcome.consumed_error;
   if(!outcome.backend_completed)return error?error:EBUSY;
   *handle=-1;
   if(error&&!*pending_error)*pending_error=error;
  }
  ++*cursor;
 }
 return *pending_error;
}

/* 268C6..26907: actual four-slot leave cleanup. Source obtains its live
 * Sound owner for each nonnegative handle and stops the real monitor. */
int ssx3_player_script_sound_stop_all(struct ssx3_player_script *o,
 struct ssx3_native_sound_context *sound,unsigned *cursor,int *pending_error)
{
 if(!o||!sound||!sound->process||!sound->process->callbacks||!cursor||!pending_error||*cursor>4)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 while(*cursor<4){
  int32_t *handle=&o->sound_handles[*cursor];
  if(*handle>=0){
   struct ssx3_sound_monitor_outcome outcome={0};
   int error=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,*handle,0.0f,&outcome);
   if(outcome.consumed_error&&!*pending_error)*pending_error=outcome.consumed_error;
   if(!outcome.backend_completed)return error?error:EBUSY;
   if(error&&!*pending_error)*pending_error=error;
  }
  *handle=-1;++*cursor;
 }
 return *pending_error;
}
