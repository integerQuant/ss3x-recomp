#include "native_sound_script_music.h"
#include "native_sound_process.h"
#include "native_sound_scene_consumers.h"
#include "native_game_services.h"
#include "native_game_process_context.h"
#include "native_sound_sequence.h"
#include "native_frontend_sequence.h"
#include "native_music_voice.h"
#include "native_process_callbacks.h"
#include "native_game_mode.h"
#include "native_replay_owner.h"
#include "native_gameplay_owner.h"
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
 int e=admit(s);if(e)return e;if(pulse==20)return 0;if(pulse<21||pulse>25)return ENOTSUP;
 if(s->script_music.consuming||s->countdown_one.stage)return EBUSY;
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
 if(!done)return EINVAL;*done=0;int e=admit(s);if(e)return e;
 struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;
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
  if(e||!selected)return e?e:EBUSY;op->consuming_stage=3;}
 if(op->consuming_stage==3){int loaded=0;
  if(op->consuming_program)e=ssx3_sound_gameplay_load_program(s,op->consuming_program,12,&loaded);
  else e=ssx3_sound_gameplay_load_current_music(s,op->consuming_code==2||op->consuming_code==3?36:0,&loaded);
  if(!loaded)return e?e:EBUSY;op->consuming_stage=4;
 }
 int lock=ssx3_native_audio_actor_lock(actor);if(lock)return e?e:lock;
 if(op->reset_requested)s->gameplay_events.course_5e38=23;
 s->spatial_music_flag_5e2d=0;op->consuming=op->consuming_stage=op->consuming_program=op->reset_requested=0;*done=1;
 int unlock=ssx3_native_audio_actor_unlock(actor);return e?e:unlock;
}
int ssx3_sound_gameplay_pending_music_abort(struct ssx3_native_sound_context *s,int *done)
{
 if(!s||!done||!s->process||!s->process->callbacks)return EINVAL;*done=0;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(!s->inherited.clock.actor){
  /* No producer can pass admission before this constructor binds its
   * actor. Early parent cancellation therefore has no music child to join. */
  if(s->script_music.phase||s->script_music.consuming||s->script_music.choice.stage||s->spatial_music_flag_5e2d)return EINVAL;
  *done=1;return 0;
 }
 int canceled=0,e=ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,publish_music,s,&canceled);
 if(!canceled)return e?e:EBUSY;int first=e;
 if(s->script_music.consuming&&s->countdown_one.stage){int retired=0;
  e=ssx3_sound_countdown_music_one_abort(s,&retired);if(!retired)return e?e:EBUSY;if(!first)first=e;
 }
 e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 s->spatial_music_flag_5e2d=0;memset(&s->script_music,0,sizeof s->script_music);*done=1;
 e=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);return first?first:e;
}

/* 102A50 at 114BA0: cancel the actual 10DFD0 clock owner only. */
int ssx3_sound_challenge_cancel_music_clock(struct ssx3_native_sound_context *s,int *done)
{return ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,publish_music,s,done);}

int ssx3_sound_chartune_start(struct ssx3_native_sound_context *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;int e=admit(s);if(e)return e;
 if(s->chartune.error)return s->chartune.error;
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
 int done=0;e=ssx3_sound_gameplay_load_chartune(s,s->chartune.selection,&done);
 if(e){if(e==EBUSY&&!s->countdown_one.error)return e;return s->chartune.error=e;}
 if(!done)return EBUSY;s->chartune.stage=0;s->chartune.method=0;*completed=1;return 0;
}
int ssx3_sound_chartune_enter(struct ssx3_native_sound_context *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;int e=admit(s);if(e)return e;
 if(s->chartune.error)return s->chartune.error;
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
int ssx3_sound_chartune_leave(struct ssx3_native_sound_context *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;int e=admit(s);if(e)return e;
 if(s->chartune.error)return s->chartune.error;
 if(!s->chartune.stage){s->chartune.method=3;s->chartune.stage=1;}
 if(s->chartune.method!=3)return EBUSY;
 if(s->chartune.stage==1){int native=0;
  if(s->chartune.active){if(!ssx3_native_game_audio_stop_music(&s->game_audio,&native)){if(native==EBUSY||native==EAGAIN)return native;return s->chartune.error=native?native:EIO;}}
  else if(s->chartune.deferred&&s->music.playlist_enabled&&s->music.active_playlist!=36){int done=0;int32_t result=0;
   if(s->music.current_sequence){int ok=ssx3_frontend_sequence_select_attempt(s->music.current_sequence,36,0,&result,&done,&native);
    if(done)s->music.active_playlist=36;if(!ok)return s->chartune.error=native?native:EIO;if(!done)return EBUSY;}
   else s->music.active_playlist=36;
  }
  s->chartune.stage=2;
 }
 s->chartune.active=s->chartune.deferred=0;s->chartune.stage=s->chartune.method=0;*completed=1;return 0;
}

int ssx3_sound_chartune_abort(struct ssx3_native_sound_context *s,int *completed)
{
 if(!s||!completed||!s->process||!s->process->callbacks)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;int e=0,first=s->chartune.error,done=0;
 if(s->countdown_one.stage&&s->chartune.method==1&&s->countdown_one.startup==7&&s->countdown_one.selection==s->chartune.selection){e=ssx3_sound_countdown_music_one_abort(s,&done);if(!done)return first?first:(e?e:EBUSY);if(e&&!first)first=e;}
 if(s->chartune.stage&&s->chartune.method==2){done=0;e=ssx3_sound_gameplay_pending_music_abort(s,&done);if(!done)return first?first:(e?e:EBUSY);if(e&&!first)first=e;}
 memset(&s->chartune,0,sizeof s->chartune);*completed=1;return first;
}

static int transition_music_step(struct ssx3_native_sound_context *s,int *completed)
{
 struct ssx3_sound_transition_music *op=&s->transition_music;
 if(op->cleanup_stage)return EBUSY;if(op->error)return op->error;
 int e=0,child=0,native=0;
 if(!op->stage){
  if(!mode_allows(s)){*completed=1;return 0;}
  if(s->sound_pause.stage||s->countdown_one.stage||s->chartune.stage||s->script_music.phase||s->script_music.consuming||s->challenge_sound.stage)return EBUSY;
  int ready=0;e=ssx3_sound_gameplay_events_challenge_ready(s,&ready);if(e)return e;if(!ready)return EBUSY;
  op->stage=1;
 }
 if(op->stage==1){e=ssx3_sound_challenge_cancel_music_clock(s,&child);if(child)op->stage=2;if(e||!child)goto out;}
 if(op->stage==2){child=0;e=ssx3_sound_gameplay_transition_clock_cancel(s,&child);if(child)op->stage=3;if(e||!child)goto out;}
 if(op->stage==3){child=0;e=ssx3_sound_scene18_cancel(s,&child);if(child)op->stage=4;if(e||!child)goto out;}
 if(op->stage==4){
  int32_t value=s->music.playlist_enabled&&s->music.current_sequence?s->music.current_sequence->last_value:-1;
  if(value!=1&&value!=2&&value!=3&&value!=401&&s->music.playlist_enabled){memset(op,0,sizeof *op);*completed=1;return 0;}
  s->gameplay_marker_5e4c=18;s->sound_pause_speech_pending=1;op->stage=5;
 }
 if(op->stage==5){if(!ssx3_native_game_audio_stop_music(&s->game_audio,&native)){e=native?native:EIO;goto out;}op->stage=6;}
 if(op->stage==6){child=0;e=ssx3_sound_gameplay_choose_song(s,&op->choice,&child);if(child)op->stage=7;if(e||!child)goto out;}
 if(op->stage==7){child=0;e=ssx3_sound_gameplay_load_current_music(s,0,&child);if(child)op->stage=8;
  if(e&&s->countdown_one.error){op->error=e;return e;}if(e||!child)goto out;}
 if(op->stage==8){int32_t i=s->music.current_song;
  if(i<0||(size_t)i>=s->music.count||!s->music.entries[i].song){e=ENODATA;goto out;}
  int committed=0;e=ssx3_sound_gameplay_transition_announcement(s,s->music.entries[i].song->sed_value,&committed);
  if(committed||!e)op->stage=9;if(e)goto out;
 }
 if(op->stage==9){memset(op,0,sizeof *op);*completed=1;return 0;}
out:
 if(e&&e!=EBUSY&&e!=EAGAIN)op->error=e;return e?e:EBUSY;
}
int ssx3_sound_gameplay_transition_music(struct ssx3_native_sound_context *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;int e=admit(s);if(e)return e;
 e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 e=transition_music_step(s,completed);
 int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);
 if(unlock&&!e){e=unlock;if(!*completed&&!s->transition_music.error)s->transition_music.error=e;}return e;
}
int ssx3_sound_gameplay_transition_music_abort(struct ssx3_native_sound_context *s,int *completed)
{
 if(!s||!completed||!s->process||!s->process->callbacks)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 struct ssx3_sound_transition_music *op=&s->transition_music;
 if(!op->stage){*completed=1;return 0;}
 if(!op->cleanup_stage){op->cleanup_stage=1;op->cleanup_error=op->error;}
 int e=0,child=0;
 if(op->cleanup_stage==1){e=ssx3_sound_gameplay_transition_clock_cancel(s,&child);
  if(!child)return e?e:EBUSY;if(e&&!op->cleanup_error)op->cleanup_error=e;op->cleanup_stage=2;}
 if(op->cleanup_stage==2){
  if(op->stage==7&&s->countdown_one.stage){child=0;e=ssx3_sound_countdown_music_one_abort(s,&child);
   if(!child)return e?e:EBUSY;if(e&&!op->cleanup_error)op->cleanup_error=e;}
  op->cleanup_stage=3;
 }
 if(op->cleanup_stage==3){if(op->stage>=5){child=0;e=ssx3_native_game_audio_stop_music_abort(&s->game_audio,&child);
   if(!child)return e?e:EBUSY;if(e&&!op->cleanup_error)op->cleanup_error=e;}
  op->cleanup_stage=4;
 }
 int first=op->cleanup_error;memset(op,0,sizeof *op);*completed=1;return first;
}
