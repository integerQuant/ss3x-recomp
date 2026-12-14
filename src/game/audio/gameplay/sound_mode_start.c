#include "audio/gameplay/sound_mode_start.h"
#include "audio/process/sound_process.h"
#include "physics/sound/player_queue.h"
#include "physics/sound/player_finish.h"
#include "audio/music/countdown_music.h"
#include "audio/speech/speech.h"
#include "audio/speech/selection.h"
#include "audio/sequence/frontend_sequence.h"
#include "audio/music/song.h"
#include "services/game/game_services.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "player/manager/manager.h"
#include "services/process/process_callbacks.h"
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
 op->music_pending=op->pending=0;
 if(s->process->published!=s||s->source_stopped||s->process->retiring||s->process->closing)return EBUSY;
 if(op->cancel.active)return EBUSY;
 if(op->error||op->cleanup_error)return op->error?op->error:op->cleanup_error;
 op->pending=0;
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
 if(op->stage==5){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_countdown_music_owned_continue(s,1,0,0,op,&retained,&child);
  op->music_owned=retained;op->music_pending=op->pending=child.pending;if(child.operation_error&&!op->error)op->error=child.operation_error;
  if(child.cleanup_error&&!op->cleanup_error)op->cleanup_error=child.cleanup_error;
  if(e||!child.completed||op->error||op->cleanup_error){if(e&&!child.pending&&!op->error&&!op->cleanup_error)op->error=e;return e?e:op->error?op->error:op->cleanup_error?op->cleanup_error:EBUSY;}op->stage=6;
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
  if(!child.completed&&!child.operation_error&&!child.cleanup_error&&child.pending){op->pending=1;return e?e:EBUSY;}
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
 struct ssx3_runtime_cancel *c=&op->cancel;ssx3_runtime_cancel_begin(c,op->error);ssx3_runtime_cancel_cleanup(c,op->cleanup_error);
 if(c->cursor==0){struct ssx3_sound_cancel_outcome reset={0};int stopped=ssx3_sound_finish_cue_abort_continue(s,&op->cue,&reset);
  ssx3_runtime_cancel_join(c,&reset);if(!reset.completed){int r=ssx3_runtime_cancel_pending(c,out,stopped);out->pending=reset.pending&&!out->operation_error&&!out->cleanup_error;return r;}
  if(op->speech_error){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_speech_abort_dispatch_continue(&s->speech,&s->process->speech_schedule,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed){int r=ssx3_runtime_cancel_pending(c,out,e);out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return r;}}c->cursor=1;}
 if(c->cursor==1){if(op->music_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_countdown_music_one_owned_abort_continue(s,op,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed){int r=ssx3_runtime_cancel_pending(c,out,e);out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return r;}op->music_owned=op->music_pending=op->pending=0;}c->cursor=2;}
 int e=release(s,op);if(e)return ssx3_runtime_cancel_pending(c,out,e);
 *out=c->outcome;out->completed=1;memset(op,0,sizeof *op);return out->cleanup_error;
}
int ssx3_sound_mode_start_abort(struct ssx3_native_sound_context *s,struct ssx3_sound_mode_start *op,int *completed)
{if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_mode_start_abort_continue(s,op,&out);*completed=out.completed;return out.operation_error?out.operation_error:e;}
