#include "native_sound_player_stop.h"
#include "native_sound_process.h"
#include "native_sound_gameplay_begin_tail.h"
#include "native_process_callbacks.h"
#include <errno.h>

void ssx3_sound_player_attach(struct ssx3_native_sound_context *sound,struct ssx3_player *player)
{(void)sound;(void)player;}

/* Actual 10FAC0 callback and identity used by 110350's 102A50 scan. */
struct ssx3_sound_clock_callback_result ssx3_sound_player_clock_callback(void *target,struct ssx3_sound_clock_entry *entry)
{(void)target;(void)entry;return (struct ssx3_sound_clock_callback_result){.game_result=1};}
int ssx3_sound_player_stop(struct ssx3_native_sound_context *sound,struct ssx3_player *player,
 struct ssx3_sound_player_stop *op,int *completed)
{
 if(!sound||!sound->process||!sound->process->callbacks||!player||!op||!completed)return EINVAL;
 *completed=0;if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 {int done=0,e=ssx3_sound_gameplay_abort_monitor(sound,player,&done);
  if(!done)return e?e:EBUSY;if(e&&!op->first_error)op->first_error=e;}
 if(op->phase==0){
  int error=ssx3_sound_inherited_stop_player_subject(&sound->inherited,player,&op->cursor,&op->first_error);
  if(op->cursor<64)return error?error:EBUSY;
  if(error&&!op->first_error)op->first_error=error;op->phase=1;
 }
 if(op->phase==1){
  int done=0,error=ssx3_sound_clock_cancel_callback_attempt(&sound->inherited.clock,
    ssx3_sound_player_clock_callback,sound,&done);
  if(!done)return error?error:EBUSY;
  if(error&&!op->first_error)op->first_error=error;op->phase=2;
 }
 if(op->phase!=2)return EINVAL;
 *completed=1;return op->first_error;
}
