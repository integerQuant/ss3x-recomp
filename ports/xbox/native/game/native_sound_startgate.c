#include "native_sound_startgate.h"
#include "native_sound_startgate_speech.h"
#include "native_sound_process.h"
#include "native_sound_player_special.h"
#include "native_sound_player_queue.h"
#include "native_game_process_context.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_sound_view.h"
#include "native_player_manager.h"
#include "native_frontend_sequence.h"
#include "native_sound_sequence.h"
#include "native_music_song.h"
#include "native_process_callbacks.h"
#include <errno.h>
#include <stdint.h>
#include <limits.h>
#include <string.h>

static int startgate_sequence_release_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};struct ssx3_sound_sequence *s=o->startgate.sequence;
 if(!s){out->completed=1;return 0;}int e=ssx3_native_audio_actor_lock(s->actor);if(e)return e;
 if(!s->music_loop_loans)e=EINVAL;
 else {--s->music_loop_loans;o->startgate.sequence=NULL;out->completed=1;}
 int unlock=ssx3_native_audio_actor_unlock(s->actor);out->cleanup_error=unlock;return e?e:unlock;
}

int ssx3_sound_startgate_pending(struct ssx3_native_sound_context *o,int *pending)
{
 if(!o||!pending)return EINVAL;*pending=0;
 if(o->startgate.error||o->startgate_speech.error)return 0;
 if(o->startgate.stage==1&&o->startgate.sequence&&o->startgate.sequence->pause_operation_stage==2&&!o->startgate.sequence->pause_operation_error)
  return ssx3_native_sound_sequence_pause_mask_pending(o->startgate.sequence->players,o->startgate.sequence,pending);
 if(o->startgate.stage==9&&o->startgate_speech.stage==2&&o->startgate_speech.reset.stream&&!o->startgate_speech.reset.error){*pending=1;return 0;}
 return 0;
}
int ssx3_sound_startgate(struct ssx3_native_sound_context *o,int *completed)
{
 if(!o||!completed||!o->process||!o->process->callbacks)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->process->published!=o||o->source_stopped||o->process->retiring)return EBUSY;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
 if(!p||!p->gameplay||!p->gameplay->players||(p->game_mode.selection.session<0||p->game_mode.selection.session>2))return ENOTSUP;
 if(o->startgate.aborting)return EBUSY;
 if(!o->startgate.stage)o->startgate.stage=1;
 if(o->startgate.error)return o->startgate.error;
 int e=0;
 if(o->startgate.stage==1){
  if(!o->startgate.sequence&&o->music.current_sequence){struct ssx3_sound_sequence *s=o->music.current_sequence;
   int lock=ssx3_native_audio_actor_lock(s->actor);if(lock)return lock;
   if(s->pause_operation_stage)lock=EBUSY;else if(s->music_loop_loans==UINT_MAX)lock=EOVERFLOW;
   else {++s->music_loop_loans;o->startgate.sequence=s;}
   int unlock=ssx3_native_audio_actor_unlock(s->actor);if(lock||unlock)return lock?lock:unlock;
  }
  if(o->startgate.sequence){int native=0;struct ssx3_sound_sequence *s=o->startgate.sequence;
   if(o->music.current_sequence!=s)return EBUSY;
   if(!ssx3_frontend_sequence_pause(s,0,&native)){int pending=0,e=ssx3_sound_startgate_pending(o,&pending);
    if(e)return e;if(pending&&(native==0||native==EBUSY||native==EAGAIN))return native?native:EBUSY;
    o->startgate.error=native?native:EIO;return o->startgate.error;}
   struct ssx3_sound_cancel_outcome released={0};int e=startgate_sequence_release_continue(o,&released);
   if(released.completed)o->startgate.stage=2;if(e){if(released.cleanup_error&&!o->startgate.error)o->startgate.error=released.cleanup_error;return e;}
  }
  o->startgate.stage=2;
 }
 if(o->startgate.stage==2){o->startgate_marker=-1;o->startgate.stage=3;}
 if(o->startgate.stage==3){uint32_t tick=p->gameplay->players->tick;memcpy(&o->startgate_tick,&tick,4);o->startgate.stage=4;}
 if(o->startgate.stage==4){int consumed=0;e=ssx3_sound_startgate_cue(o,98,&consumed);
  if(consumed)o->startgate.stage=5;if(e){o->startgate.error=e;return e;}if(!consumed)return EBUSY;}
 if(o->startgate.stage==5){const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  e=ssx3_native_gameplay_sound_view(p->gameplay,&views,&state);if(e)return e;(void)views;
  if(state&&*state!=0&&*state<10)o->startgate.stage=7;else o->startgate.stage=6;
 }
 if(o->startgate.stage==6){int consumed=0;e=ssx3_sound_startgate_cue(o,94,&consumed);
  if(consumed)o->startgate.stage=7;if(e){o->startgate.error=e;return e;}if(!consumed)return EBUSY;}
 if(o->startgate.stage==7){ /* 10E470(0) -> 103010 -> 10E420(0) */
  if(o->countdown_music_enabled&&o->music.playlist_enabled&&o->music.active_playlist!=0){
   if(o->music.current_sequence){int native=0,done=0;int32_t result=0;
    int ok=ssx3_frontend_sequence_select_attempt(o->music.current_sequence,0,0,&result,&done,&native);
    if(done)o->music.active_playlist=0;
    if(!ok){o->startgate.error=native?native:EIO;return o->startgate.error;}
    if(!done)return EBUSY;
   }else o->music.active_playlist=0;
  }
  o->startgate.stage=8;
 }
 if(o->startgate.stage==8){int found=0;e=ssx3_sound_player_queue_contains(o,0,0,&found);if(e)return e;
  o->startgate.stage=found?10:9;
 }
 if(o->startgate.stage==9&&p->game_mode.selection.session==0){
  int32_t current=0,round=0,elapsed=0;uint8_t flag_a=0,flag_b=0,flag_e=0,rank_dirty=0;
  e=ssx3_game_mode_hud_state(&p->game_mode,&current,&round,&flag_b,&elapsed,&flag_a);if(e)return e;
  e=ssx3_game_mode_script_gates(&p->game_mode,&flag_e,&rank_dirty);if(e)return e;
  if(flag_e||(current!=1&&current!=2))return ENOTSUP;
  o->startgate_speech_sent=1;o->startgate.stage=91;
 }
 if(o->startgate.stage==91){int32_t index=o->music.current_song;
  if(index<0||(size_t)index>=o->music.count||!o->music.entries[index].song)return ENODATA;
  o->startgate_music_sed=o->music.entries[index].song->sed_value;o->startgate.stage=10;
 }
 if(o->startgate.stage==9){int done=0;e=ssx3_sound_startgate_session_speech(o,&done);
  if(done)o->startgate.stage=10;if(e){int pending=0,x=ssx3_sound_startgate_pending(o,&pending);if(x)return x;
   if((e==EBUSY||e==EAGAIN)&&pending)return e;o->startgate.error=e;return e;}if(!done)return EBUSY;}
 if(o->startgate.stage==10){
  if(!o->countdown_music_enabled){
   const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
   e=ssx3_native_gameplay_sound_view(p->gameplay,&views,&state);if(e)return e;(void)views;
   if(state&&*state!=0&&*state<10)return ENOTSUP; /* Source +5E49 Replay branch. */
   o->countdown_music_enabled=1;o->startgate.stage=101;
  }else o->startgate.stage=11;
 }
 if(o->startgate.stage==101){ /* 10E470(37), after Source enables +5E34. */
  if(o->music.playlist_enabled&&o->music.active_playlist!=37){
   if(o->music.current_sequence){int native=0,done=0;int32_t result=0;
    int ok=ssx3_frontend_sequence_select_attempt(o->music.current_sequence,37,0,&result,&done,&native);
    if(done)o->music.active_playlist=37;
    if(!ok){o->startgate.error=native?native:EIO;return o->startgate.error;}
    if(!done)return EBUSY;
   }else o->music.active_playlist=37;
  }
  o->startgate.stage=11;
 }
 if(o->startgate.stage==11){uint32_t bits=o->inherited.clock.ticks+UINT32_C(50);int32_t deadline;memcpy(&deadline,&bits,4);
  e=ssx3_sound_player_queue_deadline(o,0,deadline,0);if(e){o->startgate.error=e;return e;}o->startgate.stage=12;
 }
 if(o->startgate.stage==12){int32_t current=0,round=0,elapsed=0;uint8_t flag_a=0,flag_b=0;
  e=ssx3_game_mode_hud_state(&p->game_mode,&current,&round,&flag_b,&elapsed,&flag_a);if(e)return e;
  o->startgate_previous_mode=current;o->startgate.stage=0;*completed=1;
 }
 return 0;
}
static void startgate_child(struct ssx3_sound_cancel_outcome *parent,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!parent->operation_error)parent->operation_error=child->operation_error;
 if(child->cleanup_error&&!parent->cleanup_error)parent->cleanup_error=child->cleanup_error;
}
int ssx3_sound_startgate_cancel_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!o->process||!o->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(!o->startgate.stage&&!o->startgate.sequence&&!o->startgate_speech.stage&&!o->startgate.aborting){out->completed=1;return 0;}
 if(!o->startgate.aborting){o->startgate.aborting=1;o->startgate.cancel.operation_error=o->startgate.error;}
 int e=0;
 if(o->startgate.aborting==1){
  if(o->startgate.sequence&&o->startgate.sequence->pause_operation_stage){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_frontend_sequence_pause_abort_continue(o->startgate.sequence,&child);startgate_child(&o->startgate.cancel,&child);if(!child.completed)goto pending;}
  struct ssx3_sound_cancel_outcome child={0};e=startgate_sequence_release_continue(o,&child);
  startgate_child(&o->startgate.cancel,&child);if(!child.completed)goto pending;o->startgate.aborting=2;
 }
 if(o->startgate.aborting==2){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_startgate_session_speech_cancel_continue(o,&child);
  startgate_child(&o->startgate.cancel,&child);if(!child.completed)goto pending;o->startgate.aborting=3;}
 if(o->startgate.aborting==3){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_state3_begin_cue_cancel_continue(o,&child);
  startgate_child(&o->startgate.cancel,&child);if(!child.completed)goto pending;o->startgate.aborting=4;}
 *out=o->startgate.cancel;out->completed=1;memset(&o->startgate,0,sizeof o->startgate);return out->cleanup_error;
pending:
 *out=o->startgate.cancel;return e?e:EBUSY;
}
int ssx3_sound_startgate_cancel(struct ssx3_native_sound_context *o,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_startgate_cancel_continue(o,&out);
 *completed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
