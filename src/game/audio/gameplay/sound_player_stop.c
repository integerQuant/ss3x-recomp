#include "audio/gameplay/sound_player_stop.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_gameplay_begin_tail.h"
#include "services/process/process_callbacks.h"
#include <errno.h>

void ssx3_sound_player_attach(struct ssx3_native_sound_context *sound,struct ssx3_player *player)
{(void)sound;(void)player;}

/* Actual 10FAC0 callback and identity used by 110350's 102A50 scan. */
struct ssx3_sound_clock_callback_result ssx3_sound_player_clock_callback(void *target,struct ssx3_sound_clock_entry *entry)
{(void)target;(void)entry;return (struct ssx3_sound_clock_callback_result){.game_result=1};}
int ssx3_sound_player_stop_continue(struct ssx3_native_sound_context *sound,struct ssx3_player *player,struct ssx3_sound_player_stop *op,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!sound||!sound->process||!sound->process->callbacks||!player||!op)return EINVAL;
 *out=op->outcome;if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(op->phase==0){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_gameplay_abort_monitor_continue(sound,player,&child);
  if(child.operation_error&&!op->outcome.operation_error)op->outcome.operation_error=child.operation_error;
  if(child.cleanup_error&&!op->outcome.cleanup_error)op->outcome.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=op->outcome;return e?e:EBUSY;}
  op->phase=1;
 }
 if(op->phase==1){int error=ssx3_sound_inherited_stop_player_subject(&sound->inherited,player,&op->cursor,&op->first_error);
  if(op->first_error&&!op->outcome.cleanup_error)op->outcome.cleanup_error=op->first_error;
  if(op->cursor<64){*out=op->outcome;return error?error:EBUSY;}
  if(error&&!op->outcome.cleanup_error)op->outcome.cleanup_error=error;op->phase=2;
 }
 if(op->phase==2){int done=0,error=ssx3_sound_clock_cancel_callback_attempt(&sound->inherited.clock,ssx3_sound_player_clock_callback,sound,&done);
  if(error&&!op->outcome.cleanup_error)op->outcome.cleanup_error=error;
  if(!done){*out=op->outcome;return error?error:EBUSY;}op->phase=3;
 }
 if(op->phase!=3)return EINVAL;*out=op->outcome;out->completed=1;return out->cleanup_error;
}
int ssx3_sound_player_stop(struct ssx3_native_sound_context *sound,struct ssx3_player *player,struct ssx3_sound_player_stop *op,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_player_stop_continue(sound,player,op,&out);
 *completed=out.completed;return out.operation_error?out.operation_error:e;
}
