#include "audio/music/script_music.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_scene_consumers.h"
#include "services/game/game_services.h"
#include "services/process/game_process_context.h"
#include "audio/sequence/sound_sequence.h"
#include "audio/sequence/frontend_sequence.h"
#include "audio/music/voice.h"
#include "services/process/process_callbacks.h"
#include "services/modes/game_mode.h"
#include "replay/replay_owner.h"
#include "gameplay/session/owner.h"
#include <errno.h>
#include <string.h>

static int admit(struct ssx3_native_sound_context *s)
{
 if(!s||!s->process||!s->process->callbacks||!s->inherited.clock.actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->process->published!=s||s->source_stopped||s->process->retiring||s->process->closing)return EBUSY;
 return 0;
}
static int mode_allows(const struct ssx3_native_sound_context *s)
{return s->settings.output_mode==0||s->settings.output_mode==1||s->settings.output_mode==3;}
int ssx3_sound_source_context_enter(struct ssx3_native_sound_context *s)
{
 int e=admit(s);if(e)return e;e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 if(s->contact_monitor.launch_active||s->surface.launch_active||s->delayed_special.launch_active||s->delayed_reservation_active||s->game_audio.music_loop_launch.launch_active){int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);return unlock?unlock:ENOTSUP;}
 return 0;
}

/* 10DFD0 executes under the clock's real audio actor. Sequence publication
 * and removal use that same lock; this callback never borrows the sequence. */
static struct ssx3_sound_clock_callback_result publish_music(void *target,struct ssx3_sound_clock_entry *entry)
{
 struct ssx3_native_sound_context *s=target;
 if(!s||!entry||!s->process)return (struct ssx3_sound_clock_callback_result){.native_error=EINVAL};
 if(s->music.current_sequence){int32_t sample=-1;
  int e=ssx3_native_sound_sequence_primary_sample(s->process->sequence_players,&sample);
  if(e)return (struct ssx3_sound_clock_callback_result){.native_error=e};
  if(sample!=-1&&entry->payload[1]!=1)return (struct ssx3_sound_clock_callback_result){0};
 }
 s->spatial_music_flag_5e2d=1;s->script_music.pending_code=entry->payload[0];
 return (struct ssx3_sound_clock_callback_result){.game_result=1};
}
int ssx3_sound_script_music_scene11_timer(const struct ssx3_native_sound_context *s,const struct ssx3_sound_clock_entry *e)
{return s&&e&&e->active&&e->callback==publish_music&&e->target==s&&e->selector==2000&&e->payload[0]==4;}
int ssx3_sound_script_music_scene18_timer(const struct ssx3_native_sound_context *s,const struct ssx3_sound_clock_entry *e)
{return s&&e&&e->active&&e->callback==publish_music&&e->target==s&&e->selector==2000&&e->payload[0]==1&&e->payload[1]==1;}
int ssx3_sound_script_music_schedule(struct ssx3_native_sound_context *s,int32_t milliseconds,int32_t code,int force,int *committed)
{
 if(!committed)return EINVAL;*committed=0;int e=admit(s);if(e)return e;
 int32_t payload[4]={code,force,0,0},slot=-1;
 e=ssx3_sound_clock_schedule(&s->inherited.clock,milliseconds,publish_music,s,s,payload,&slot);
 if(slot>=0)*committed=1;return e;
}
int ssx3_sound_script_music_pulse(struct ssx3_native_sound_context *s,int32_t pulse)
{
 int e=admit(s);if(e)return e;if(pulse==20)return 0;
 if(pulse<21||pulse>25){
  if(!s->music.playlist_enabled||s->music.active_playlist==(uint32_t)pulse)return 0;
  if(s->music.current_sequence){int native=0,child=0;int32_t result=0;
   int ok=ssx3_frontend_sequence_select_attempt(s->music.current_sequence,pulse,0,&result,&child,&native);
   if(child)s->music.active_playlist=(uint32_t)pulse;
   return ok?0:(native?native:EIO);
  }
  s->music.active_playlist=(uint32_t)pulse;return 0;
 }
 if(s->script_music.cleanup_stage||s->script_music.consuming||s->countdown_one.stage)return EBUSY;
 if(s->script_music.error)return s->script_music.error;
 if(!s->script_music.phase){if(!mode_allows(s))return 0;s->script_music.phase=1;}
 if(s->script_music.phase==1){int done=0;e=ssx3_sound_gameplay_choose_song(s,&s->script_music.choice,&done);
  if(e)return s->script_music.error=e;if(!done)return EBUSY;s->script_music.phase=2;}
 if(s->script_music.phase==2){int native=0;
  if(s->music.playlist_enabled&&s->music.current_sequence&&
     !ssx3_frontend_sequence_fade(s->music.current_sequence,1.0f,&native))return s->script_music.error=native?native:EIO;
  s->script_music.phase=3;
 }
 if(s->script_music.phase==3){
  const int32_t payload[4]={3,1,0,0};int32_t slot=-1;
  e=ssx3_sound_clock_schedule(&s->inherited.clock,3000,publish_music,s,s,payload,&slot);
  /* Allocation failure (-1) is a real Source result, not a timer completion. */
  if(slot>=0||!e)s->script_music.phase=0;
  if(e)return s->script_music.error=e;
 }
 return 0;
}
int ssx3_sound_gameplay_pending_music_update(struct ssx3_native_sound_context *s,int *done)
{
 if(!done)return EINVAL;*done=0;if(s&&s->process&&s->process->callbacks&&ssx3_process_callbacks_is_actor(s->process->callbacks)&&s->script_music.consuming)s->script_music.music_pending=0;int e=admit(s);if(e)return e;
 struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;
 if(s->script_music.cleanup_stage)return EBUSY;
 if(!s->script_music.consuming){
  e=ssx3_native_audio_actor_lock(actor);if(e)return e;
  if(!s->spatial_music_flag_5e2d){*done=1;return ssx3_native_audio_actor_unlock(actor);}
  int32_t code=s->script_music.pending_code;
  if(code!=4&&!mode_allows(s)){s->spatial_music_flag_5e2d=0;*done=1;return ssx3_native_audio_actor_unlock(actor);}
  if(s->surface.launch_active||s->delayed_special.launch_active||s->delayed_reservation_active){int unlock=ssx3_native_audio_actor_unlock(actor);return unlock?unlock:ENOTSUP;}
  if(s->countdown_one.stage||s->script_music.phase){int unlock=ssx3_native_audio_actor_unlock(actor);return unlock?unlock:EBUSY;}
  s->script_music.consuming=1;s->script_music.consuming_code=code;s->script_music.consuming_stage=1;
  e=ssx3_native_audio_actor_unlock(actor);if(e)return e;
 }
 struct ssx3_sound_script_music *op=&s->script_music;
 if(op->cleanup_stage)return EBUSY;if(op->consuming_error)return op->consuming_error;
 if(op->consuming_stage==1){
  int32_t target=s->gameplay_events.course_5e38;
  if(op->consuming_code==2&&target==23)op->consuming_stage=4;
  else if(op->consuming_code==0||op->consuming_code==2){
   if(op->consuming_code==0&&target==23){
    struct ssx3_native_game_process_context *g=ssx3_native_game_process_current();if(!g)return ENODATA;
    int present=0;e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)return e;
    int32_t ci=g->game_mode.selection.course;if((uint32_t)ci>=23)return ERANGE;
    target=g->game_mode.map_catalog.course_id[ci];
   }else if(op->consuming_code==0){s->gameplay_events.course_5e38=23;}
   if(op->consuming_code==2){op->reset_requested=1;
    if(target>=14&&target<=16){op->consuming_stage=2;goto choose;}}
   static const uint8_t group[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
   unsigned value=(uint32_t)target<22?group[target]:0;
   op->consuming_program=value==1?1u:value==2?2u:3u;op->consuming_stage=3;
  }else op->consuming_stage=3;
 }
choose:
 if(op->consuming_stage==2){int selected=0;e=ssx3_sound_gameplay_choose_song(s,&op->choice,&selected);
  if(selected){op->consuming_stage=3;if(e)return op->consuming_error=e;}else return e?e:EBUSY;}
 if(op->consuming_stage==3){int retained=0;struct ssx3_sound_cancel_outcome child={0};unsigned startup=op->consuming_program?(op->consuming_program==4?3u:5u):2u;
  int32_t selection=op->consuming_program?12:(op->consuming_code==2||op->consuming_code==3?36:0);
  e=ssx3_sound_countdown_music_owned_continue(s,startup,selection,op->consuming_program,op,&retained,&child);op->music_owned=retained;op->music_pending=child.pending;
  if(child.operation_error&&!op->consuming_error)op->consuming_error=child.operation_error;if(child.cleanup_error&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=child.cleanup_error;
  if(!child.completed||e||op->consuming_error||op->cleanup.cleanup_error){if(e&&!child.pending&&!op->consuming_error&&!op->cleanup.cleanup_error)op->consuming_error=e;return e?e:op->consuming_error?op->consuming_error:op->cleanup.cleanup_error?op->cleanup.cleanup_error:EBUSY;}op->consuming_stage=4;
 }
 int lock=ssx3_native_audio_actor_lock(actor);if(lock)return e?e:lock;
 if(op->reset_requested)s->gameplay_events.course_5e38=23;
 s->spatial_music_flag_5e2d=0;op->consuming=op->consuming_stage=op->consuming_program=op->reset_requested=0;*done=1;
 int unlock=ssx3_native_audio_actor_unlock(actor);return e?e:unlock;
}
int ssx3_sound_gameplay_pending_music_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 struct ssx3_sound_script_music *op=&s->script_music;
 if(!s->inherited.clock.actor){
  if(op->phase||op->consuming||op->choice.stage||s->spatial_music_flag_5e2d)return EINVAL;
  out->completed=1;return 0;
 }
 if(!op->cleanup_stage){op->cleanup_stage=1;op->cleanup.operation_error=op->consuming_error?op->consuming_error:(op->error?op->error:op->choice.error);}
 *out=op->cleanup;int e=0,done=0;
 if(op->cleanup_stage==1){e=ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,publish_music,s,&done);
  if(done){if(e&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=e;op->cleanup_stage=2;}
  if(!done){*out=op->cleanup;return e?e:EBUSY;}}
 if(op->cleanup_stage==2){
  if(op->music_owned){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_sound_countdown_music_one_owned_abort_continue(s,op,&child);
   if(child.operation_error&&!op->cleanup.operation_error)op->cleanup.operation_error=child.operation_error;
   if(child.cleanup_error&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=child.cleanup_error;
   if(!child.completed){*out=op->cleanup;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}op->music_owned=op->music_pending=0;
   if(e&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=e;
  }op->cleanup_stage=3;
 }
 e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e){*out=op->cleanup;return e;}
 s->spatial_music_flag_5e2d=0;*out=op->cleanup;memset(op,0,sizeof *op);out->completed=1;
 e=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(e&&!out->cleanup_error)out->cleanup_error=e;
 return out->cleanup_error;
}
int ssx3_sound_gameplay_pending_music_abort(struct ssx3_native_sound_context *s,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_gameplay_pending_music_abort_continue(s,&out);*done=(int)out.completed;
 return out.operation_error?out.operation_error:e;
}

/* 102A50 at 114BA0: cancel the actual 10DFD0 clock owner only. */
int ssx3_sound_challenge_cancel_music_clock(struct ssx3_native_sound_context *s,int *done)
{return ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,publish_music,s,done);}

int ssx3_sound_chartune_start(struct ssx3_native_sound_context *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;if(s&&s->process&&s->process->callbacks&&ssx3_process_callbacks_is_actor(s->process->callbacks)&&s->chartune.method==1)s->chartune.music_pending=0;int e=admit(s);if(e)return e;
 if(s->chartune.cleanup_stage)return EBUSY;if(s->chartune.error)return s->chartune.error;if(s->chartune.cleanup.cleanup_error)return s->chartune.cleanup.cleanup_error;
 struct ssx3_native_game_process_context *g=ssx3_native_game_process_current();
 if(!g||!g->gameplay||!g->gameplay->replay)return ENODATA;
 if(!s->chartune.stage){
  int replay=g->gameplay->replay->state;if((replay!=0&&replay<10)||s->settings.output_mode==2){*completed=1;return 0;}
  int32_t current,round,elapsed;uint8_t a,b;e=ssx3_game_mode_hud_state(&g->game_mode,&current,&round,&a,&elapsed,&b);if(e)return e;
  if(current!=3||g->game_mode.ranks[0]>=3){*completed=1;return 0;}
  int32_t slot=g->game_mode.slots[0],character,variant;if((uint32_t)slot>=10)return ERANGE;
  e=ssx3_game_mode_transition_assignment(&g->game_mode,(unsigned)slot,&character,&variant);if(e)return e;
  if((uint32_t)character>=10){*completed=1;return 0;}
  static const int8_t selection[10]={10,2,8,1,5,9,3,7,4,6};
  s->chartune.saved=s->music.current_song;s->chartune.valid=1;s->chartune.method=1;s->chartune.stage=1;
  s->chartune.selection=selection[character];
 }
 if(s->chartune.method!=1)return EBUSY;
 int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_countdown_music_owned_continue(s,7,s->chartune.selection,0,&s->chartune,&retained,&child);
 s->chartune.music_owned=retained;s->chartune.music_pending=child.pending;
 if(child.operation_error&&!s->chartune.error)s->chartune.error=child.operation_error;if(child.cleanup_error&&!s->chartune.cleanup.cleanup_error)s->chartune.cleanup.cleanup_error=child.cleanup_error;
 if(e||!child.completed||s->chartune.error||s->chartune.cleanup.cleanup_error){if(e&&!child.pending&&!s->chartune.error&&!s->chartune.cleanup.cleanup_error)s->chartune.error=e;return e?e:s->chartune.error?s->chartune.error:s->chartune.cleanup.cleanup_error?s->chartune.cleanup.cleanup_error:EBUSY;}s->chartune.stage=0;s->chartune.method=0;*completed=1;return 0;
}
int ssx3_sound_chartune_enter(struct ssx3_native_sound_context *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;int e=admit(s);if(e)return e;
 if(s->chartune.cleanup_stage)return EBUSY;if(s->chartune.error)return s->chartune.error;if(s->chartune.cleanup.cleanup_error)return s->chartune.cleanup.cleanup_error;
 if(!s->chartune.stage){int32_t value=s->music.playlist_enabled&&s->music.current_sequence?s->music.current_sequence->last_value:-1;
  if(s->music.playlist_enabled&&value==201&&!s->chartune.valid)return ENODATA;
  s->chartune.method=2;s->chartune.active=s->chartune.deferred=0;
  if(s->music.playlist_enabled&&value!=201){s->chartune.deferred=1;s->chartune.method=0;*completed=1;return 0;}
  if(s->settings.output_mode!=0&&s->settings.output_mode!=1&&s->settings.output_mode!=3){s->chartune.active=1;s->chartune.method=0;*completed=1;return 0;}
  if(value==201)s->music.current_song=s->chartune.saved;s->chartune.stage=1;
 }
 if(s->chartune.method!=2)return EBUSY;
 if(s->chartune.stage==1){int committed=0;e=ssx3_sound_script_music_schedule(s,10,3,1,&committed);
  if(committed||!e)s->chartune.stage=2;if(e)return s->chartune.error=e;}
 s->chartune.active=1;s->chartune.stage=0;s->chartune.method=0;*completed=1;return 0;
}
int ssx3_sound_chartune_leave_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(s&&s->chartune.method==3&&s->process&&s->process->callbacks&&ssx3_process_callbacks_is_actor(s->process->callbacks))s->chartune.leave_pending=0;int e=admit(s);if(e)return e;
 struct ssx3_sound_chartune *op=&s->chartune;*out=op->leave_out;
 if(op->cleanup_stage)return EBUSY;
 if(op->error){out->operation_error=op->error;return op->error;}
 if(op->cleanup.cleanup_error){out->cleanup_error=op->cleanup.cleanup_error;return out->cleanup_error;}
 if(!op->stage){op->method=3;op->stage=1;op->leave_out=(struct ssx3_sound_cancel_outcome){0};}
 if(op->method!=3)return EBUSY;
 op->leave_pending=0;
 if(op->stage==1){
  if(op->active){int admitted=0;struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_native_game_audio_stop_music_owned_outcome_continue(&s->game_audio,op,&admitted,&child);
   if(admitted&&!child.completed){op->stop_started=1;if(!child.operation_error&&!child.cleanup_error)op->leave_pending=child.pending;}
   if(child.operation_error&&!op->leave_out.operation_error)op->leave_out.operation_error=child.operation_error;
   if(child.cleanup_error&&!op->leave_out.cleanup_error)op->leave_out.cleanup_error=child.cleanup_error;
   if(child.cleanup_error&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=child.cleanup_error;
   if(child.operation_error&&!op->error)op->error=child.operation_error;
   *out=op->leave_out;if(!child.completed)return e?e:EBUSY;op->stop_started=0;op->stage=2;
  }else if(op->deferred&&s->music.playlist_enabled&&s->music.active_playlist!=36){
   if(s->music.current_sequence){int done=0,native=0;int32_t result=0;
    int ok=ssx3_frontend_sequence_select_attempt(s->music.current_sequence,36,0,&result,&done,&native);
    if(!ok){if(!op->leave_out.operation_error)op->leave_out.operation_error=native?native:EIO;op->error=op->leave_out.operation_error;}
    *out=op->leave_out;if(!done)return native?native:EBUSY;
   }s->music.active_playlist=36;op->stage=2;
  }else op->stage=2;
 }
 *out=op->leave_out;out->completed=1;op->active=op->deferred=0;op->stage=op->method=0;op->leave_out=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;
}
int ssx3_sound_chartune_leave_pending(const struct ssx3_native_sound_context *s)
{return s&&s->chartune.method==3&&s->chartune.stage==1&&s->chartune.stop_started&&!s->chartune.error&&!s->chartune.cleanup_stage&&!s->chartune.cleanup.cleanup_error&&s->game_audio.stop_owner==&s->chartune&&!s->game_audio.stop_abort_active&&s->chartune.leave_pending;}
int ssx3_sound_chartune_leave(struct ssx3_native_sound_context *s,int *completed)
{if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_chartune_leave_continue(s,&out);*completed=out.completed;return out.operation_error?out.operation_error:e;}

int ssx3_sound_chartune_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 struct ssx3_sound_chartune *op=&s->chartune;
 if(!op->cleanup_stage){op->cleanup_stage=1;op->cleanup.operation_error=op->error;}
 *out=op->cleanup;int e=0;
 if(op->cleanup_stage==1){
  if(op->music_owned){
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_countdown_music_one_owned_abort_continue(s,op,&child);
   if(child.operation_error&&!op->cleanup.operation_error)op->cleanup.operation_error=child.operation_error;
   if(child.cleanup_error&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=child.cleanup_error;
   if(!child.completed){*out=op->cleanup;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}op->music_owned=op->music_pending=0;if(e&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=e;
  }op->cleanup_stage=2;
 }
 if(op->cleanup_stage==2){
  if(op->stage&&op->method==2){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_gameplay_pending_music_abort_continue(s,&child);
   if(child.operation_error&&!op->cleanup.operation_error)op->cleanup.operation_error=child.operation_error;
   if(child.cleanup_error&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=child.cleanup_error;
   if(!child.completed){*out=op->cleanup;return e?e:EBUSY;}if(e&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=e;
  }op->cleanup_stage=3;
 }
 if(op->cleanup_stage==3){
  if(op->stop_started){
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_game_audio_stop_music_owned_abort_continue(&s->game_audio,op,&child);
   if(child.operation_error&&!op->cleanup.operation_error)op->cleanup.operation_error=child.operation_error;
   if(child.cleanup_error&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=child.cleanup_error;
   if(!child.completed){*out=op->cleanup;return e?e:EBUSY;}if(e&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=e;
   op->stop_started=0;
  }op->cleanup_stage=4;
 }
 *out=op->cleanup;memset(op,0,sizeof *op);out->completed=1;return out->cleanup_error;
}
int ssx3_sound_chartune_abort(struct ssx3_native_sound_context *s,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_chartune_abort_continue(s,&out);*done=(int)out.completed;return out.operation_error?out.operation_error:e;
}

static int transition_music_step(struct ssx3_native_sound_context *s,int *completed)
{
 struct ssx3_sound_transition_music *op=&s->transition_music;
 if(op->cleanup_stage)return EBUSY;if(op->error)return op->error;if(op->cleanup.cleanup_error)return op->cleanup.cleanup_error;
 int e=0,child=0;
 if(!op->stage){
  if(!mode_allows(s)){*completed=1;return 0;}
  if(s->sound_pause.stage||s->countdown_one.stage||s->chartune.stage||s->script_music.phase||s->script_music.consuming||s->challenge_sound.stage)return EBUSY;
  int ready=0;e=ssx3_sound_gameplay_events_challenge_ready(s,&ready);if(e)return e;if(!ready)return EBUSY;
  op->stage=1;
 }
 if(op->stage==1){e=ssx3_sound_challenge_cancel_music_clock(s,&child);if(child){op->stage=2;if(e){if(!op->cleanup.cleanup_error)op->cleanup.cleanup_error=e;op->error=e;return e;}}if(e||!child)goto out;}
 if(op->stage==2){child=0;e=ssx3_sound_gameplay_transition_clock_cancel(s,&child);if(child){op->stage=3;if(e){if(!op->cleanup.cleanup_error)op->cleanup.cleanup_error=e;op->error=e;return e;}}if(e||!child)goto out;}
 if(op->stage==3){child=0;e=ssx3_sound_scene18_cancel(s,&child);if(child){op->stage=4;if(e){if(!op->cleanup.cleanup_error)op->cleanup.cleanup_error=e;op->error=e;return e;}}if(e||!child)goto out;}
 if(op->stage==4){
  int32_t value=s->music.playlist_enabled&&s->music.current_sequence?s->music.current_sequence->last_value:-1;
  if(value!=1&&value!=2&&value!=3&&value!=401&&s->music.playlist_enabled){memset(op,0,sizeof *op);*completed=1;return 0;}
  s->gameplay_marker_5e4c=18;s->sound_pause_speech_pending=1;op->stage=5;
 }
 if(op->stage==5){int admitted=0;struct ssx3_sound_cancel_outcome out={0};
  e=ssx3_native_game_audio_stop_music_owned_outcome_continue(&s->game_audio,op,&admitted,&out);
  if(admitted&&!out.completed){op->stop_started=1;op->pending=out.pending&&!out.operation_error&&!out.cleanup_error;}
  if(out.cleanup_error&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=out.cleanup_error;
  if(out.operation_error&&!op->error)op->error=out.operation_error;
  if(out.cleanup_error&&!op->error)op->error=out.cleanup_error;
  if(out.completed){op->stop_started=0;op->stage=6;}
  if(op->error)return op->error;if(op->cleanup.cleanup_error)return op->cleanup.cleanup_error;
  if(e){if(e!=EBUSY&&e!=EAGAIN)op->error=e;return e;}
  if(!out.completed)return EBUSY;}
 if(op->stage==6){child=0;e=ssx3_sound_gameplay_choose_song(s,&op->choice,&child);if(child){op->stage=7;if(e){op->error=e;return e;}}if(e||!child)goto out;}
 if(op->stage==7){int retained=0;struct ssx3_sound_cancel_outcome result={0};e=ssx3_sound_countdown_music_owned_continue(s,2,0,0,op,&retained,&result);op->music_owned=retained;op->music_pending=op->pending=result.pending;
  if(result.operation_error&&!op->error)op->error=result.operation_error;if(result.cleanup_error&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=result.cleanup_error;
  if(result.completed)op->stage=8;if(e||!result.completed||op->error||op->cleanup.cleanup_error){if(e&&!result.pending&&!op->error&&!op->cleanup.cleanup_error)op->error=e;return e?e:op->error?op->error:op->cleanup.cleanup_error?op->cleanup.cleanup_error:EBUSY;}}
 if(op->stage==8){int32_t i=s->music.current_song;
  if(i<0||(size_t)i>=s->music.count||!s->music.entries[i].song){e=ENODATA;goto out;}
  int committed=0;e=ssx3_sound_gameplay_transition_announcement(s,s->music.entries[i].song->sed_value,&committed);
  if(committed||!e)op->stage=9;if(e){if(committed){op->error=e;return e;}goto out;}
 }
 if(op->stage==9){memset(op,0,sizeof *op);*completed=1;return 0;}
out:
 if(e&&e!=EBUSY&&e!=EAGAIN)op->error=e;return e?e:EBUSY;
}
int ssx3_sound_gameplay_transition_music(struct ssx3_native_sound_context *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;if(s&&s->process&&s->process->callbacks&&ssx3_process_callbacks_is_actor(s->process->callbacks))s->transition_music.music_pending=s->transition_music.pending=0;int e=admit(s);if(e)return e;
 e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 e=transition_music_step(s,completed);
 int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);
 if(unlock&&!e){e=unlock;if(!*completed&&!s->transition_music.error)s->transition_music.error=e;}return e;
}
int ssx3_sound_gameplay_transition_music_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 struct ssx3_sound_transition_music *op=&s->transition_music;
 if(!op->stage&&!op->cleanup_stage){out->completed=1;return 0;}
 if(!op->cleanup_stage){op->cleanup_stage=1;op->cleanup.operation_error=op->error?op->error:op->choice.error;}
 *out=op->cleanup;int e=0,child=0;
 if(op->cleanup_stage==1){e=ssx3_sound_gameplay_transition_clock_cancel(s,&child);
  if(child){if(e&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=e;op->cleanup_stage=2;}
  if(!child){*out=op->cleanup;return e?e:EBUSY;}}
 if(op->cleanup_stage==2){
  if(op->music_owned){struct ssx3_sound_cancel_outcome result={0};e=ssx3_sound_countdown_music_one_owned_abort_continue(s,op,&result);
   if(result.operation_error&&!op->cleanup.operation_error)op->cleanup.operation_error=result.operation_error;
   if(result.cleanup_error&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=result.cleanup_error;
   if(!result.completed){*out=op->cleanup;out->pending=result.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}op->music_owned=op->music_pending=0;if(e&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=e;
  }op->cleanup_stage=3;
 }
 if(op->cleanup_stage==3){
  if(op->stop_started){struct ssx3_sound_cancel_outcome result={0};e=ssx3_native_game_audio_stop_music_owned_abort_continue(&s->game_audio,op,&result);
   if(result.operation_error&&!op->cleanup.operation_error)op->cleanup.operation_error=result.operation_error;
   if(result.cleanup_error&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=result.cleanup_error;
   if(!result.completed){*out=op->cleanup;return e?e:EBUSY;}if(e&&!op->cleanup.cleanup_error)op->cleanup.cleanup_error=e;
   op->stop_started=0;
  }op->cleanup_stage=4;
 }
 *out=op->cleanup;memset(op,0,sizeof *op);out->completed=1;return out->cleanup_error;
}
int ssx3_sound_gameplay_transition_music_abort(struct ssx3_native_sound_context *s,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_gameplay_transition_music_abort_continue(s,&out);*done=(int)out.completed;return out.operation_error?out.operation_error:e;
}
