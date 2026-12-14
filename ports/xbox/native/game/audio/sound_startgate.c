#include "audio/sound_startgate.h"
#include "audio/sound_startgate_speech.h"
#include "audio/sound_process.h"
#include "audio/sound_speech.h"
#include "audio/speech_schedule.h"
#include "audio/speech_selection.h"
#include "audio/sound_player_special.h"
#include "physics/sound_player_queue.h"
#include "services/game_process_context.h"
#include "services/game_services.h"
#include "services/game_configuration.h"
#include "services/renderer_numeric.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_sound_view.h"
#include "player/player_manager.h"
#include "audio/frontend_sequence.h"
#include "audio/sound_sequence.h"
#include "audio/music_song.h"
#include "services/process_callbacks.h"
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
{if(!o||!pending)return EINVAL;*pending=o->startgate.pending&&!o->startgate.error&&!o->startgate.cleanup_error;return 0;}
static int startgate_career_speech_match(struct ssx3_native_sound_context *o,struct ssx3_native_game_process_context *p,int *match)
{
 *match=0;if(!o->process->services)return ENODATA;
 int present=0,e=ssx3_game_services_kind_access(o->process->services,0,&present);if(e)return e;
 if(!present)return ENODATA;
 int32_t course=p->game_mode.selection.course;if(course<0||course>=23)return ERANGE;
 int32_t id=p->game_mode.map_catalog.course_id[course],cat=p->game_mode.selection.category;
 *match=(id>=0&&id<=7)||cat==0||cat==5||cat==1||cat==6;return 0;
}
static int startgate_flag_e_enqueue(struct ssx3_native_sound_context *o,struct ssx3_native_game_process_context *p)
{
 if(ssx3_native_float_equal(o->settings.values[3].requested,0.0f))return 0;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 int e=ssx3_native_gameplay_sound_view(p->gameplay,&views,&state);if(e)return e;
 (void)views;if(state&&*state!=0&&*state<10)return 0;
 if(!o->process->services||!o->settings.actor)return ENODATA;
 int present=0;e=ssx3_game_services_kind_access(o->process->services,0,&present);if(e)return e;
 if(!present)return ENODATA;
 struct ssx3_game_configuration *config=NULL;int native=0;
 if(!ssx3_game_services_configuration(o->process->services,&config,&native))return native?native:EIO;
 if(!config)return ENODATA;
 int32_t ci=p->game_mode.selection.course;if((uint32_t)ci>=23u)return ERANGE;
 int32_t course=p->game_mode.map_catalog.course_id[ci];
 static const uint32_t course_masks[17]={0x1u,0x2u,0x4u,0x8u,0x10u,0x40u,0x80u,0x100u,0x200u,0x400u,0x800u,0x1000u,0x2000u,0x4000u,0x8000u,0x10000u,0x20000u};
 unsigned language=(config->current.flags>>22)&7u;
 struct ssx3_speech_request request={.event_id=UINT32_C(0x010020c3),.parameter_count=2};
 request.parameters[0]=language==1?2:language==2?4:language==3?8:1;
 request.parameters[1]=(uint32_t)course<17u?(int32_t)course_masks[course]:0;
 e=ssx3_native_audio_actor_lock(o->settings.actor);if(e)return e;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&o->speech,0,0x20c3,NULL,11,0,NULL,0,&accepted);
 if(!e&&accepted){int queued=0;e=ssx3_speech_schedule_enqueue(&o->process->speech_schedule,&request,&queued);}
 int unlock=ssx3_native_audio_actor_unlock(o->settings.actor);return e?e:unlock;
}
static int startgate_run(struct ssx3_native_sound_context *o,const void *caller,int *completed)
{
 if(!o||!caller||!completed||!o->process||!o->process->callbacks)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->startgate.caller&&o->startgate.caller!=caller)return EBUSY;
 if(o->startgate.caller==caller)o->startgate.pending=0;
 if(o->process->published!=o||o->source_stopped||o->process->retiring)return EBUSY;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
 if(!p||!p->gameplay||!p->gameplay->players||(p->game_mode.selection.session<0||p->game_mode.selection.session>2))return ENOTSUP;
 if(o->startgate.aborting)return EBUSY;
 if(!o->startgate.stage){if(o->startgate_speech.stage||o->startgate_speech.aborting||o->startgate_speech.reset.stream)return EBUSY;o->startgate.caller=caller;o->startgate.stage=1;}
 if(o->startgate.error||o->startgate.cleanup_error)return o->startgate.error?o->startgate.error:o->startgate.cleanup_error;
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
   if(!ssx3_frontend_sequence_pause(s,0,&native)){o->startgate.error=native?native:EIO;return o->startgate.error;}
   struct ssx3_sound_cancel_outcome released={0};int e=startgate_sequence_release_continue(o,&released);
   if(released.completed)o->startgate.stage=2;if(released.cleanup_error&&!o->startgate.cleanup_error)o->startgate.cleanup_error=released.cleanup_error;if(e||o->startgate.cleanup_error)return e?e:o->startgate.cleanup_error;
  }
  o->startgate.stage=2;
 }
 if(o->startgate.stage==2){o->startgate_marker=-1;o->startgate.stage=3;}
 if(o->startgate.stage==3){uint32_t tick=p->gameplay->players->tick;memcpy(&o->startgate_tick,&tick,4);o->startgate.stage=4;}
 if(o->startgate.stage==4){int consumed=0,prior=o->countdown_cue_failed;e=ssx3_sound_startgate_cue(o,98,&consumed);if(!prior&&o->countdown_cue_failed)o->startgate.cue_owned=1;
  if(consumed)o->startgate.stage=5;if(e){o->startgate.error=e;return e;}if(!consumed)return EBUSY;}
 if(o->startgate.stage==5){const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  e=ssx3_native_gameplay_sound_view(p->gameplay,&views,&state);if(e)return e;(void)views;
  if(state&&*state!=0&&*state<10)o->startgate.stage=7;else o->startgate.stage=6;
 }
 if(o->startgate.stage==6){int consumed=0,prior=o->countdown_cue_failed;e=ssx3_sound_startgate_cue(o,94,&consumed);if(!prior&&o->countdown_cue_failed)o->startgate.cue_owned=1;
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
  if(flag_e){
   e=startgate_flag_e_enqueue(o,p);if(e){o->startgate.error=e;return e;}
   o->startgate.stage=90;
  }else{
   int send=current==1;
   if(current==2){e=startgate_career_speech_match(o,p,&send);if(e)return e;}
   if(send){o->startgate_speech_sent=1;o->startgate.stage=91;}
   else o->startgate.stage=10;
  }
 }
 if(o->startgate.stage==90){
  int32_t count=0;
  e=ssx3_sound_speech_process_group_zero(&o->speech,&o->process->speech_schedule,&o->process->speech_banks,&ssx3_process_speech_selection_flag,&count);
  if(e){o->startgate.error=e;return e;}
  int send=0;e=startgate_career_speech_match(o,p,&send);if(e){o->startgate.error=e;return e;}
  if(send){o->startgate_speech_sent=1;o->startgate.stage=91;}
  else o->startgate.stage=10;
 }
 if(o->startgate.stage==91){int32_t index=o->music.current_song;
  if(index<0||(size_t)index>=o->music.count||!o->music.entries[index].song)return ENODATA;
  o->startgate_music_sed=o->music.entries[index].song->sed_value;o->startgate.stage=10;
 }
 if(o->startgate.stage==9){int done=0;e=ssx3_sound_startgate_session_speech(o,&done);
  if(done)o->startgate.stage=10;if(o->startgate_speech.error&&!o->startgate.error)o->startgate.error=o->startgate_speech.error;if(o->startgate_speech.cleanup_error&&!o->startgate.cleanup_error)o->startgate.cleanup_error=o->startgate_speech.cleanup_error;
  o->startgate.pending=o->startgate_speech.pending&&!o->startgate.error&&!o->startgate.cleanup_error;if(e||!done||o->startgate.error||o->startgate.cleanup_error){if(e&&!o->startgate.pending&&!o->startgate.error&&!o->startgate.cleanup_error)o->startgate.error=e;return e?e:o->startgate.error?o->startgate.error:o->startgate.cleanup_error?o->startgate.cleanup_error:EBUSY;}}
 if(o->startgate.stage==10){
  if(!o->countdown_music_enabled){
   const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
   e=ssx3_native_gameplay_sound_view(p->gameplay,&views,&state);if(e)return e;(void)views;
   if(state&&*state!=0&&*state<10){o->startgate.stage=o->chartune.deferred?101:11;}
   else{o->countdown_music_enabled=1;o->startgate.stage=101;}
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
  o->startgate_previous_mode=current;o->startgate.stage=0;o->startgate.caller=NULL;*completed=1;
 }
 return 0;
}
int ssx3_sound_startgate_owned_continue(struct ssx3_native_sound_context *o,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!retained||!out)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!caller)return EINVAL;
 *retained=o->startgate.caller==caller;if(*retained){out->operation_error=o->startgate.error;out->cleanup_error=o->startgate.cleanup_error;}
 if(o->startgate.caller&&!*retained)return EBUSY;
 if(!o->process||!o->process->callbacks)return EINVAL;if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 int done=0,e=startgate_run(o,caller,&done);*retained=o->startgate.caller==caller;
 if(*retained){out->operation_error=o->startgate.error;out->cleanup_error=o->startgate.cleanup_error;out->pending=o->startgate.pending&&!out->operation_error&&!out->cleanup_error;}out->completed=done;return e;
}
int ssx3_sound_startgate(struct ssx3_native_sound_context *o,int *completed)
{if(!completed)return EINVAL;int retained=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_startgate_owned_continue(o,o,&retained,&out);*completed=out.completed;return e;}
static void startgate_child(struct ssx3_sound_cancel_outcome *parent,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!parent->operation_error)parent->operation_error=child->operation_error;
 if(child->cleanup_error&&!parent->cleanup_error)parent->cleanup_error=child->cleanup_error;
}
int ssx3_sound_startgate_owned_cancel_continue(struct ssx3_native_sound_context *o,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!caller||!o->process||!o->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->startgate.caller!=caller){out->completed=1;return 0;}
 if(!o->startgate.aborting){o->startgate.aborting=1;o->startgate.cancel.operation_error=o->startgate.error;o->startgate.cancel.cleanup_error=o->startgate.cleanup_error;}
 int e=0,pending_child=0;
 if(o->startgate.aborting==1){
  if(o->startgate.sequence&&o->startgate.sequence->pause_operation_stage){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_frontend_sequence_pause_abort_continue(o->startgate.sequence,&child);startgate_child(&o->startgate.cancel,&child);if(!child.completed){pending_child=child.pending;goto pending;}}
  struct ssx3_sound_cancel_outcome child={0};e=startgate_sequence_release_continue(o,&child);
  startgate_child(&o->startgate.cancel,&child);if(!child.completed){pending_child=child.pending;goto pending;}o->startgate.aborting=2;
 }
 if(o->startgate.aborting==2){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_startgate_session_speech_cancel_continue(o,&child);
  startgate_child(&o->startgate.cancel,&child);if(!child.completed){pending_child=child.pending;goto pending;}o->startgate.aborting=3;}
 if(o->startgate.aborting==3){struct ssx3_sound_cancel_outcome child={0};if(o->startgate.cue_owned)e=ssx3_sound_state3_begin_cue_cancel_continue(o,&child);else child.completed=1;
  startgate_child(&o->startgate.cancel,&child);if(!child.completed){pending_child=child.pending;goto pending;}o->startgate.aborting=4;}
 *out=o->startgate.cancel;out->completed=1;memset(&o->startgate,0,sizeof o->startgate);return out->cleanup_error;
pending:
 *out=o->startgate.cancel;out->pending=pending_child&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_sound_startgate_cancel_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{return ssx3_sound_startgate_owned_cancel_continue(o,o,out);}
int ssx3_sound_startgate_cancel(struct ssx3_native_sound_context *o,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_startgate_cancel_continue(o,&out);
 *completed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
