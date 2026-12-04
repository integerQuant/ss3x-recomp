#include "native_sound_mode_start.h"
#include "native_sound_process.h"
#include "native_sound_player_queue.h"
#include "native_sound_player_finish.h"
#include "native_sound_countdown_music.h"
#include "native_sound_speech.h"
#include "native_speech_selection.h"
#include "native_frontend_sequence.h"
#include "native_music_song.h"
#include "native_game_services.h"
#include "native_game_process_context.h"
#include "native_gameplay_owner.h"
#include "native_player_manager.h"
#include "native_process_callbacks.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

static int release(struct ssx3_native_sound_context *s,struct ssx3_sound_mode_start *op)
{
 if(!op->loan)return 0;
 if(!op->manager||!op->manager->sound_start_borrowers)return EINVAL;
 int e=ssx3_native_sound_context_release_player(s);if(e)return e;
 --op->manager->sound_start_borrowers;op->loan=0;op->manager=NULL;return 0;
}
static int fail(struct ssx3_sound_mode_start *op,int error)
{if(!op->error)op->error=error?error:EIO;return op->error;}
int ssx3_sound_mode_start(struct ssx3_native_sound_context *s,struct ssx3_sound_mode_start *op,int *completed)
{
 if(!s||!op||!completed||!s->process||!s->process->callbacks||!s->process->services||!s->settings.actor)return EINVAL;
 *completed=0;if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->process->published!=s||s->source_stopped||s->process->retiring||s->process->closing)return EBUSY;
 if(op->cancel.active)return EBUSY;
 if(op->error)return op->error;
 struct ssx3_native_game_process_context *g=ssx3_native_game_process_current();
 if(!g||!g->gameplay||!g->gameplay->players)return ENODATA;
 struct ssx3_player_manager *m=g->gameplay->players;int e=0;
 if(!op->stage){
  if(!m->constructed)return ENODATA;if(m->sound_start_borrowers==UINT_MAX)return EOVERFLOW;
  e=ssx3_native_sound_context_acquire_player(s);if(e)return e;
  ++m->sound_start_borrowers;op->manager=m;op->loan=1;op->stage=1;
 }else if(op->manager!=m)return EBUSY;
 if(op->stage==1){s->gameplay_start_tick_5404=ssx3_player_manager_tick(m);op->stage=2;}
 if(op->stage==2){int present=0;e=ssx3_game_services_kind_access(s->process->services,0,&present);
  if(e)return fail(op,e);op->stage=3;}
 if(op->stage==3){int32_t category=g->game_mode.selection.category;
  if(category!=5&&category!=6)op->stage=10;
  else op->stage=s->music.playlist_enabled?4:5;
 }
 if(op->stage==4){
  if(s->music.active_playlist!=0){
   if(s->music.current_sequence){int native=0,done=0;int32_t ignored=0;
    int ok=ssx3_frontend_sequence_select_attempt(s->music.current_sequence,0,0,&ignored,&done,&native);
    if(done){s->music.active_playlist=0;op->stage=6;}
    if(!ok)return fail(op,native?native:EIO);if(!done)return EBUSY;
   }else{s->music.active_playlist=0;op->stage=6;}
  }else op->stage=6;
 }
 if(op->stage==5){int done=0;e=ssx3_sound_gameplay_start_music(s,0,&done);
  if(e==EBUSY&&s->countdown_one.stage&&!s->countdown_one.error)return e;
  if(e)return fail(op,e);if(!done)return EBUSY;op->stage=6;
 }
 if(op->stage==6){int found=0;e=ssx3_sound_player_queue_contains(s,0,0,&found);
  if(e)return fail(op,e);op->stage=found?10:7;}
 if(op->stage==7){int32_t event=g->game_mode.selection.event,session=g->game_mode.selection.session;
  if(event==4||event==5){if(session==2)op->stage=8;
   else {e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return fail(op,e);
    s->speech.pending_actions[12]=1;op->stage=9;
    e=ssx3_native_audio_actor_unlock(s->settings.actor);if(e)return fail(op,e);}}
  else op->stage=9;
 }
 if(op->stage==8){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_finish_cue_20e5(s,&op->cue,0,0,&child);
  if(!child.completed&&!child.operation_error&&!child.cleanup_error&&(e==EBUSY||e==EAGAIN))return e;
  if(e||child.operation_error||child.cleanup_error){op->speech_error=1;return fail(op,child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e);}
  if(!child.completed)return EBUSY;op->stage=81;}
 if(op->stage==81){int32_t count=0;e=ssx3_sound_speech_process_group_zero(&s->speech,&s->process->speech_schedule,
   &s->process->speech_banks,&ssx3_process_speech_selection_flag,&count);
  if(e){op->speech_error=1;return fail(op,e);}op->stage=9;}
 if(op->stage==9){
  int32_t index=s->music.current_song;
  e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return fail(op,e);
  s->startgate_speech_sent=1;op->stage=91;
  int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);if(unlock)return fail(op,unlock);
  if(index<0||(size_t)index>=s->music.count||!s->music.entries[index].song)return fail(op,ENODATA);
 }
 if(op->stage==91){int32_t index=s->music.current_song;
  if(index<0||(size_t)index>=s->music.count||!s->music.entries[index].song)return fail(op,ENODATA);
  s->startgate_music_sed=s->music.entries[index].song->sed_value;op->stage=10;
 }
 if(op->stage==10){e=release(s,op);if(e)return fail(op,e);memset(op,0,sizeof *op);*completed=1;return 0;}
 return EBUSY;
}
int ssx3_sound_mode_start_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_mode_start *op,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s||!op||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 struct ssx3_runtime_cancel *c=&op->cancel;ssx3_runtime_cancel_begin(c,op->error);
 if(c->cursor==0){struct ssx3_sound_cancel_outcome reset={0};int stopped=ssx3_sound_finish_cue_abort_continue(s,&op->cue,&reset);
  ssx3_runtime_cancel_join(c,&reset);if(!reset.completed)return ssx3_runtime_cancel_pending(c,out,stopped);
  if(op->speech_error){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_speech_abort_dispatch_continue(&s->speech,&s->process->speech_schedule,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}c->cursor=1;}
 if(c->cursor==1){if(op->stage==5&&s->countdown_one.stage){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_countdown_music_one_abort_continue(s,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}c->cursor=2;}
 int e=release(s,op);if(e)return ssx3_runtime_cancel_pending(c,out,e);
 *out=c->outcome;out->completed=1;memset(op,0,sizeof *op);return out->cleanup_error;
}
int ssx3_sound_mode_start_abort(struct ssx3_native_sound_context *s,struct ssx3_sound_mode_start *op,int *completed)
{if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_mode_start_abort_continue(s,op,&out);*completed=out.completed;return out.operation_error?out.operation_error:e;}
