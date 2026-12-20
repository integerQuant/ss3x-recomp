#include "services/errors/diagnostics.h"
#include "gameplay/course/course_phase.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "frontend/riders/character_process.h"
#include "player/manager/manager.h"
#include "replay/replay_owner.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_archive_slots.h"
#include "gameplay/awards/career.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "scripts/world/process.h"
#include "audio/process/sound_process.h"
#include "audio/sequence/frontend_sequence.h"
#include "gameplay/world/world.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/view.h"
#include "player/state/owner.h"
#include "rendering/frames/source.h"
#include "audio/music/countdown_music.h"
#include "audio/movie/owner.h"
#include <stdatomic.h>
#include <errno.h>
#include <string.h>

static int state10_script_special(struct ssx3_native_script_runtime *r,int *special)
{
 if(!r||!special||!r->course.channels_constructed)return EINVAL;
 *special=0;if(atomic_load(&r->execution_phase)!=1)return 0;
 struct ssx3_script_channel *ch=&r->course.channels[1];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 int32_t group=(ch->queue_read==ch->queue_write&&!ch->queue_full)?28:ch->queue[ch->queue_read].filter_group;
 *special=(group>=12&&group<=14)||(group>=18&&group<=20);return 0;
}
static int state10_script_play(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p,unsigned index,int fade,int dispatch)
{
 if(!g->world||!g->world->render||!g->process->frontend->services)return ENODATA;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(g->process->frontend->services,&characters,&data);if(e)return e;
 struct ssx3_native_game_audio *audio=g->process->frontend->audio;
 struct ssx3_script_selection_services selection={.players=g->players,.characters=characters,.service_data=data,.render=g->world->render,.sound=audio?audio->owner:NULL};
 struct ssx3_script_channel *ch=&p->script->course.channels[index];
 int idle=ch->state!=3;int32_t phase=atomic_load(&p->script->execution_phase);
 int pending=0;e=ssx3_script_course_play_attempt(p->script,index,fade,dispatch,&selection,&pending);
 if(phase!=(int32_t)index&&atomic_load(&p->script->execution_phase)==(int32_t)index)p->state10_script_phase_owned=index+1;
 if(idle&&ch->state==3)p->state10_script_touched|=1u<<index;
 if(e){if(pending&&!ch->start_error)p->state10_script_play_pending=index+1;else {p->state10_script_play_pending=0;p->state10_entry_error=e;}return e;}
 p->state10_script_play_pending=0;return 0;
}
struct state10_speech_call {
 struct ssx3_native_gameplay_state *game;struct ssx3_gameplay_course_phase *phase;
 struct ssx3_sound_cancel_outcome out;int abort,error;
};
static void state10_speech_source(void *value)
{
 struct state10_speech_call *call=value;struct ssx3_gameplay_course_phase *p=call->phase;
 struct ssx3_native_game_audio *audio=call->game->process->frontend->audio;
 if(!audio||!audio->owner){call->error=ENODATA;return;}
 struct ssx3_native_sound_context *sound=audio->owner;
 if(!p->state10_speech_pending){
  struct ssx3_sound_sequence *sequence=sound->music.current_sequence;
  if(call->abort||!sound->music.playlist_enabled||!sequence||sequence->last_value!=401){call->out.completed=1;return;}
  p->state10_speech_pending=1;
 }
 call->error=ssx3_sound_speech_reset_voice_zero_owned_continue(&sound->speech,&p->state10_speech,call->abort,&call->out);
 if(call->out.completed)p->state10_speech_pending=0;
}
static int state10_speech_continue(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p,
 int abort,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!p||!g->process||!g->process->frontend||!g->process->frontend->renderer)return EINVAL;
 if(abort&&!p->state10_speech_pending&&!p->state10_speech.stream){out->completed=1;return 0;}
 struct state10_speech_call call={.game=g,.phase=p,.abort=abort};int native=0;
 int dispatched=ssx3_renderer_source_call(g->process->frontend->renderer,state10_speech_source,&call,&native);
 *out=call.out;
 if(!dispatched){if(out->completed&&!out->cleanup_error)out->cleanup_error=native?native:EIO;return native?native:EIO;}
 return call.error;
}
int ssx3_gameplay_course_state10_sound_abort_continue(struct ssx3_native_gameplay_state *g,
 struct ssx3_gameplay_course_phase *p,struct ssx3_sound_cancel_outcome *out)
{return state10_speech_continue(g,p,1,out);}
struct career_source_call {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_gameplay_course_phase *phase;
 int error,pending,abort;
};
static void career_entry_source(void *value)
{
 struct career_source_call *call=value;struct ssx3_native_gameplay_state *g=call->game;
 struct ssx3_gameplay_course_phase *p=call->phase;
 if(!g->players||!g->players->player_count||!g->players->players[0]||!g->process||!g->process->frontend||!g->course){call->error=ENODATA;return;}
 int32_t selection=g->players->players[0]->selection_index,course=g->course->mapping.selection;
 if(selection<0||selection>=19||course<14||course>16){call->error=ERANGE;return;}
 int present=0;call->error=ssx3_game_services_kind_access(g->process->frontend->services,1,&present);
 if(call->error)return;if(!present){call->error=ENODATA;return;}
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 call->error=ssx3_game_services_player_state_borrow(g->process->frontend->services,&characters,&data);if(call->error)return;
 int32_t profile=-1;
 if(!characters||!data||!ssx3_character_selected_category(characters,(unsigned)selection,&profile)||profile<0||profile>=3){call->error=ERANGE;return;}
 int32_t character=data->current_selections[characters->active_selections[selection]].character;
 if(character<0||character>=10){call->error=ERANGE;return;}
 if(!(characters->profiles[profile][character].progress[2]&(UINT32_C(1)<<((uint32_t)course&31u)))){
  struct ssx3_native_game_audio *audio=g->process->frontend->audio;
  if(!audio||!audio->owner){call->error=ENODATA;return;}
  audio->owner->finish_dj.initial_pending=1;audio->owner->finish_dj.initialized=0;
  audio->owner->script_sound_active_5e14=1;p->special=1;
 }
}
static void career_music_source(void *value)
{
 struct career_source_call *call=value;struct ssx3_gameplay_course_phase *p=call->phase;
 struct ssx3_native_game_audio *audio=call->game->process->frontend->audio;
 if(!audio||!audio->owner){call->error=ENODATA;return;}
 struct ssx3_native_sound_context *sound=audio->owner;struct ssx3_sound_cancel_outcome child={0};
 if(call->abort){
  call->error=ssx3_sound_countdown_music_one_owned_abort_continue(sound,p,&child);
  if(child.operation_error&&!p->retirement_operation_error)p->retirement_operation_error=child.operation_error;
  if(child.cleanup_error&&!p->retirement_error)p->retirement_error=child.cleanup_error;
  if(child.completed)p->career_music_owned=0;else call->pending=child.pending&&!child.operation_error&&!child.cleanup_error;return;
 }
 int retained=0;call->error=ssx3_sound_gameplay_load_program_owned_continue(sound,4,1,p,&retained,&child);
 p->career_music_owned=retained;
 if(child.operation_error&&!p->retirement_operation_error)p->retirement_operation_error=child.operation_error;
 if(child.cleanup_error&&!p->retirement_error)p->retirement_error=child.cleanup_error;
 call->pending=retained&&child.pending&&!child.operation_error&&!child.cleanup_error;
 if(!call->error)call->error=child.operation_error?child.operation_error:child.cleanup_error;
 if(!child.completed&&!call->pending&&!call->error)call->error=EIO;
}
static int career_music(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p,int abort,int *pending)
{
 *pending=0;if(!g||!g->world||!g->world->render||!g->world->render->renderer)return ENODATA;
 struct career_source_call call={.game=g,.phase=p,.abort=abort};int native=0;
 if(!ssx3_renderer_source_call(g->world->render->renderer,career_music_source,&call,&native)){
  if(abort&&!p->retirement_operation_error)p->retirement_operation_error=native?native:EIO;return native?native:EIO;}
 *pending=call.pending;return call.error;
}
static int career_retire(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p)
{
 int e=0,pending=0;
 if(p->state10_entry_error&&!p->retirement_operation_error)p->retirement_operation_error=p->state10_entry_error;
 if(p->mode_start_owned){struct ssx3_sound_cancel_outcome child={0};e=ssx3_game_mode_start_selected_owned_abort_continue(&g->process->game_mode,p,&child);
  if(child.operation_error&&!p->retirement_operation_error)p->retirement_operation_error=child.operation_error;if(child.cleanup_error&&!p->retirement_error)p->retirement_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;p->mode_start_owned=0;}
 if(p->state10_speech_pending||p->state10_speech.stream){
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_course_state10_sound_abort_continue(g,p,&child);
  if(child.operation_error&&!p->retirement_operation_error)p->retirement_operation_error=child.operation_error;
  if(child.cleanup_error&&!p->retirement_error)p->retirement_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;
 }
 if(p->career_music_owned){
  e=career_music(g,p,1,&pending);
  if(pending||p->career_music_owned)return e?e:EBUSY;
 }
 if(p->career_queue.stage){
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_script_course_transition_abort_continue(&p->career_queue,&child);
  if(child.operation_error&&!p->retirement_operation_error)p->retirement_operation_error=child.operation_error;
  if(child.cleanup_error&&!p->retirement_error)p->retirement_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;
 }
 return 0;
}
void ssx3_gameplay_course_phase_construct(struct ssx3_gameplay_course_phase *p)
{memset(p,0,sizeof *p);p->state=5;p->state10_mode=4;}
int ssx3_gameplay_course_phase_acquire(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p)
{
 if(!g||!g->process||!p||p->script)return EINVAL;
 if(p->state10_speech_pending||p->state10_speech.stream)return EBUSY;
 struct ssx3_native_game_process_context *process=g->process;
 int e=pthread_mutex_lock(&process->script_lock);if(e)return e;
 if(process->script_retiring)e=EBUSY;
 else if(!process->script_runtime)e=ENODATA;
 else if(!process->script_runtime->course.channels_constructed||!process->script_runtime->archives||!process->script_runtime->archives->channel)e=ENODATA;
 else if(process->script_runtime->phase_borrowers==UINT32_MAX)e=EOVERFLOW;
 else {p->script=process->script_runtime;++p->script->phase_borrowers;}
 int unlock=pthread_mutex_unlock(&process->script_lock);return e?e:unlock;
}
static void phase_retire_result(struct ssx3_gameplay_course_phase *p,const struct ssx3_sound_cancel_outcome *out)
{
 if(out->operation_error&&!p->retirement_operation_error)p->retirement_operation_error=out->operation_error;
 if(out->cleanup_error&&!p->retirement_error)p->retirement_error=out->cleanup_error;
}
int ssx3_gameplay_course_phase_ready(const struct ssx3_gameplay_course_phase *p,int *out)
{if(!p||!out)return EINVAL;*out=p->state==5;return 0;}
int ssx3_gameplay_course_phase_update(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p)
{
 if(!g||!p||!p->script||!g->course||p->entry_stage!=6||p->leaving)return EINVAL;
 if(p->state<0||p->state>5)return ENOTSUP;
 if(!p->update_stage){++p->ticks;p->update_stage=1;}
 int e=0,native=0;struct ssx3_native_file_result result={0};
 if(p->state==0){
  if(p->update_stage==1){
   int ready=0;if(!ssx3_script_course_ready(p->script,&ready,&result,&native))return native?native:EIO;
   if(!ready){p->update_stage=0;return 0;}
   struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
   if(!g->world||!g->world->render||!g->process||!g->process->frontend)return ENODATA;
   e=ssx3_game_services_player_state_borrow_marshaled(g->process->frontend->services,&characters,&data);if(e)return e;
   struct ssx3_script_selection_services selection={.players=g->players,.characters=characters,
    .service_data=data,.render=g->world->render};
   e=ssx3_script_course_activate(p->script,0,&selection);if(e)return e;
   p->update_stage=2;
  }
  int32_t course=g->course->mapping.selection;
  if(p->update_stage==2){
   if(p->special){if(course<14||course>16)return ERANGE;p->update_stage=16;}
   else if((course==14||course==15||course==16)&&g->course->requests.transition_caller_active)p->update_stage=20;
   else p->update_stage=22;
  }
  if(p->update_stage==16){
   int complete=0;e=ssx3_script_course_career_queue(g,p->script,&p->career_queue,course,SSX3_SCRIPT_CAREER_MOVIE,&complete);
   if(e){if(p->career_queue.pending&&!p->career_queue.error&&!p->career_queue.cleanup_error)return 0;return e;}
   if(!complete)return 0;p->update_stage=course==14?17:18;
  }
  if(p->update_stage==17){
   int pending=0;e=career_music(g,p,0,&pending);if(pending)return 0;if(e)return e;p->update_stage=18;
  }
  if(p->update_stage==18||p->update_stage==20){
   int complete=0;e=ssx3_script_course_career_queue(g,p->script,&p->career_queue,course,
    p->update_stage==20?SSX3_SCRIPT_CAREER_TRANSPORT:SSX3_SCRIPT_CAREER_INTRO,&complete);
   if(e){if(p->career_queue.pending&&!p->career_queue.error&&!p->career_queue.cleanup_error)return 0;return e;}
   if(!complete)return 0;p->update_stage=p->update_stage==20?22:21;
  }
  if(p->update_stage==21){
   struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
   e=ssx3_game_services_player_state_borrow_marshaled(g->process->frontend->services,&characters,&data);if(e)return e;
   struct ssx3_script_selection_services selection={.players=g->players,.characters=characters,.service_data=data,
    .render=g->world->render,.sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
   e=ssx3_script_course_activate(p->script,1,&selection);
   if(e)return e;
   p->update_stage=22;
  }
  if(p->update_stage!=22)return EINVAL;
  p->state=1;p->update_stage=0;return 0;
 }
 if(p->state==1&&p->update_stage==1){
  int32_t state;if(!ssx3_script_course_channel_state(p->script,0,&state,&result,&native))return native?native:EIO;
  if(state==1){p->update_stage=0;return 0;}
  p->update_stage=3;
 }
 if(p->state==1&&p->update_stage==3){
  int32_t state;if(!ssx3_script_course_channel_state(p->script,1,&state,&result,&native))return native?native:EIO;
  if(state==1){p->update_stage=0;return 0;}
  p->state=2;p->update_stage=0;return 0;
 }
 if(p->state==2){
  struct ssx3_game_services_owner *services=g->process->frontend->services;
  struct ssx3_game_mode_process *mode=&g->process->game_mode;
  if(p->update_stage==1){
   int ready=0;e=ssx3_player_manager_frame_gate_ready(g->players,0,&ready);if(e)return e;
   if(!ready){p->update_stage=0;return 0;}
   e=ssx3_player_manager_frame_gate_ready(g->players,1,&ready);if(e)return e;
   if(!ready){p->update_stage=0;return 0;}
   p->update_stage=4;
  }
  if(p->update_stage==4){int present=0;e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;p->update_stage=5;}
  if(p->update_stage==5){int present=0;e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;if(!present)return ENODATA;p->update_stage=6;}
  if(p->update_stage==6){
   int32_t event=mode->selection.event;
   /* D501A skips CD870 for events 6 through 11, retaining the
    * selected owner and its participant limits. */
   if(event<6||event>11){
    struct ssx3_character_process *characters;struct ssx3_game_services_data *data;
    e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
    int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_game_mode_select_event_owned_continue(mode,event,g->players,services,characters,data,p,&retained,&child);p->mode_start_owned=retained;
    if(child.operation_error&&!p->retirement_operation_error)p->retirement_operation_error=child.operation_error;if(child.cleanup_error&&!p->retirement_error)p->retirement_error=child.cleanup_error;
    if(e||!child.completed||child.operation_error||child.cleanup_error)return e?e:child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:EBUSY;
   }
   e=ssx3_game_mode_transition_delta(mode,&p->participant_delta);if(e)return e;
   p->participant_index=g->players->human_count;p->assignment_remaining=p->participant_delta; /* actual +7C */
   p->update_stage=7;
  }
  if(p->update_stage==7){
   int game_result=0;
   if(!ssx3_game_services_mode_variant(services,p->participant_delta,&game_result,&native))return native?native:EIO;
   /* Source ignores 4FE80's original range result, retaining its writes. */
   p->update_stage=8;
  }
  if(p->update_stage==8){if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;p->update_stage=9;}
  if(p->update_stage==9){
   while(p->assignment_remaining>0){
    int32_t character,variant;e=ssx3_game_mode_transition_assignment(mode,(unsigned)p->participant_index,&character,&variant);if(e)return e;
    e=ssx3_game_services_transition_selection(services,(unsigned)p->participant_index,character,variant);if(e)return e;
    ++p->participant_index;--p->assignment_remaining;
   }
   p->update_stage=10;
  }
  if(p->update_stage==10){if(!ssx3_game_services_commit_current_selection(services,&native))return native?native:EIO;p->update_stage=11;}
  while(p->update_stage==11||p->update_stage==12){
   struct ssx3_sound_cancel_outcome child={0};int retained=0;
   e=ssx3_player_manager_retire_computers_for_phase_owned_continue(g->players,p->update_stage==12,p,&retained,&child);
   phase_retire_result(p,&child);
   p->rebuild_pending=!child.completed&&child.pending&&!p->retirement_operation_error&&!p->retirement_error;
   if(!child.completed||e||child.operation_error||child.cleanup_error)
    return child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e?e:EBUSY;
   ++p->update_stage;
  }
  if(p->update_stage==13){p->append_after_rebuild=!mode->selection.category&&!mode->selection.session;p->update_stage=14;}
  if(p->update_stage==14){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_rebuild_computers_owned_continue(g->players,services,p,&retained,&child);
   p->rebuild_pending=child.pending;if(child.operation_error&&!p->retirement_operation_error)p->retirement_operation_error=child.operation_error;if(child.cleanup_error&&!p->retirement_error)p->retirement_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;if(e)return e;p->update_stage=15;}
  if(p->update_stage==15){
   if(!p->participant_delta&&p->append_after_rebuild){
    e=ssx3_player_manager_append_actors(g->players,services,mode->selection.category?2:0);if(e)return e;
   }
   p->state=3;p->update_stage=0;return 0;
  }
 }
 if(p->state==3){
  if(p->update_stage==1){
   int ready=0;e=ssx3_player_manager_players_loaded(g->players,&ready);if(e)return e;
   if(!ready){e=ssx3_player_manager_load_first_pending(g->players);if(e)return e;p->update_stage=0;return 0;}
   int present=0;e=ssx3_game_services_kind_access(g->process->frontend->services,0,&present);if(e)return e;
   struct ssx3_game_mode_selection *mode=&g->process->game_mode.selection;
   p->course_reset_kind=!mode->category?1u:(mode->category==5&&!mode->session)?2u:0u;
   p->update_stage=2;
  }
  if(p->course_reset_kind){
   e=ssx3_player_manager_reset_for_course(g->players,g->process->frontend->services,p->course_reset_kind==2);if(e)return e;
   if(p->course_reset_kind==1){
    if(g->players->computer_count>0)g->players->state_flag_15=1;
    if(g->players->computer_actor_count>0)g->players->state_flag_8c=1;
   }
  }
  p->state=4;p->update_stage=p->course_reset_kind=0;return 0;
 }
 if(p->state==4){
  int32_t ticks;memcpy(&ticks,&p->ticks,sizeof ticks);
  if(!p->special||ticks>=180)p->state=5;
  p->update_stage=0;return 0;
 }
 if(p->state==5){p->update_stage=0;return 0;}
 return EINVAL;
}
int ssx3_gameplay_course_phase_enter(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p)
{
 if(!g||!p||!g->process||!g->process->frontend||!g->replay||!g->players||!g->course||!p->script)return EINVAL;
 struct ssx3_native_game_process_context *process=g->process;
 struct ssx3_native_first_state_process *frontend=process->frontend;
 if(!frontend->services)return ENODATA;
 if(p->leaving||p->entry_stage>=7)return EBUSY;
 int e=0,present=0,native=0;struct ssx3_native_file_result result={0};
 if(!p->entry_stage){
  if(p->state10_exit_stage==7){p->state10_select_stage=p->state10_entry_stage=p->state10_exit_stage=0;p->state10_entry_error=0;}
  /* D4CF0 stores +18 before EE890. Idle Replay branches are bare returns. */
  p->ticks=0;
  e=ssx3_native_replay_reset_recording(g->replay,g->players->human_count);if(e)return e;
  p->entry_stage=1;
 }
 if(p->entry_stage==1){
  int32_t course=process->game_mode.selection.course;
  if(course<0||course>=22)return ERANGE;
  const char *section=process->game_mode.map_catalog.course_section[course];
  /* The selected phase loan prevents retirement. Do not hold script_lock
   * across real file/Source callbacks, which may query the Script phase. */
  if(!ssx3_script_course_entry(p->script,section,&result,&native))return native?native:EIO;
  p->entry_stage=2;
 }
 if(p->entry_stage==2){
  e=ssx3_game_services_kind_access(frontend->services,0,&present);if(e)return e;
  p->special=0;p->entry_session=process->game_mode.selection.session;p->entry_stage=3;
 }
 if(p->entry_stage==3){e=ssx3_player_manager_clear_frame_gate(g->players,0);if(e)return e;p->entry_stage=4;}
 if(p->entry_stage==4){e=ssx3_player_manager_clear_frame_gate(g->players,1);if(e)return e;p->entry_stage=5;}
 if(p->entry_stage==5){
  if(p->entry_session==0){
   int32_t course=g->course->mapping.selection;
   if(course==14||course==15||course==16){
    struct career_source_call call={.game=g,.phase=p};
    if(!g->world||!g->world->render||!g->world->render->renderer)return ENODATA;
    if(!ssx3_renderer_source_call(g->world->render->renderer,career_entry_source,&call,&native))return native?native:EIO;
    if(call.error)return call.error;
   }
  }else{
   if(p->entry_session!=1&&p->entry_session!=2)return ENOTSUP;
   e=ssx3_script_course_enqueue_session(p->script,p->entry_session);if(e)return e;
  }
  p->state=0;p->entry_stage=6;
 }
 return 0;
}

/* CC684 -> FB0B0 -> FACD0/FAD10 cancels the four real channels.
 * This is shutdown, not D4090: F8C30 runs later at CC96D/FB530.
 * Drop the scheduler's native phase loan only after cancellation; the
 * GameModule's script_channels owner retains the archive through World. */
static int phase_retire_players(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p)
{
 p->retire_pending=0;struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_cancel_course_reset_continue(g->players,&child);
 phase_retire_result(p,&child);if(!child.completed){p->retire_pending=child.pending&&!p->retirement_operation_error&&!p->retirement_error;return e?e:EBUSY;}
 /* Shutdown can interrupt a heat change while a departing rider still
  * owns speech. Join only this phase's close before releasing the field. */
 if(g->players->phase_retire_owner==p){
  e=ssx3_player_manager_retire_computers_for_phase_join_owned_continue(g->players,p,&child);
  phase_retire_result(p,&child);
  if(!child.completed){p->retire_pending=child.pending&&!p->retirement_operation_error&&!p->retirement_error;return e?e:EBUSY;}
 }
 e=g->players->phase_rebuild_owner==p?ssx3_player_manager_cancel_phase_construction_owned_continue(g->players,p,&child):ssx3_player_manager_cancel_phase_construction_continue(g->players,&child);
 phase_retire_result(p,&child);if(!child.completed)p->retire_pending=child.pending&&!p->retirement_operation_error&&!p->retirement_error;else p->rebuild_pending=0;return child.completed?0:e?e:EBUSY;
}
static int phase_release_script(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p,int leave,int *done)
{
 struct ssx3_native_game_process_context *process=g->process;struct ssx3_native_script_runtime *r=p->script;
 int e=pthread_mutex_lock(&process->script_lock);if(e)return e;
 if(process->script_runtime!=r||!r->phase_borrowers)e=EINVAL;
 else {--r->phase_borrowers;p->script=NULL;*done=1;}
 int unlock=pthread_mutex_unlock(&process->script_lock);if(e)return e;
 if(unlock&&!p->retirement_error)p->retirement_error=unlock;
 if(leave)p->state=5;
 p->entry_stage=p->leaving=p->update_stage=p->course_reset_kind=0;p->transport_loan=0;memset(&p->course_caller_advance,0,sizeof p->course_caller_advance);return 0;
}
int ssx3_gameplay_course_phase_from_ride(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->state_service.current_present||g->state_service.current!=11||
    !g->state_service.previous_present||g->state_service.previous!=4||g->course_phase.transport_loan)return 0;
 if(!g->state_service.phase_present)
  return g->state_service.phase_pending==10&&!g->course_phase.script;
 return g->state_service.phase==10&&!g->state_service.phase_pending&&
        g->course_phase.script&&g->course_phase.script==g->script_channels;
}
static int shutdown_phase_channels(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p,int *done)
{
 *done=0;if(!g||!p||!g->process)return EINVAL;if(!p->script){int e=career_retire(g,p);if(e)return e;*done=1;return 0;}
 if(g->state_service.current_present&&(!g->module_stop_active||
    (g->state_service.current!=10&&g->state_service.current!=1&&
     !(p->transport_loan&&(g->state_service.current==11||g->state_service.current==14))&&
     !(p==&g->course_phase&&ssx3_gameplay_course_phase_from_ride(g)))))return EBUSY;
 if(g->state_service.entry_incomplete||g->state_service.state_one_stage||g->state_service.state_one_update_stage||
    g->state_service.state_one_source_owner||g->state_service.state_one_update_error)return EBUSY;
 struct ssx3_native_script_runtime *r=p->script;if(g->script_channels!=r)return EINVAL;
 int e=career_retire(g,p);if(e)return e;e=phase_retire_players(g,p);if(e)return e;
 for(unsigned i=0;i<4;i++){struct ssx3_sound_cancel_outcome child={0};e=ssx3_script_course_cancel_channel_continue(r,i,&child);
  phase_retire_result(p,&child);if(!child.completed)return e?e:EBUSY;}
 return phase_release_script(g,p,0,done);
}
int ssx3_gameplay_course_phase_shutdown_channels_continue(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);int done=0;if(p)p->retire_pending=0;int e=shutdown_phase_channels(g,p,&done);
 if(p){out->operation_error=p->retirement_operation_error;out->cleanup_error=p->retirement_error;out->pending=!done&&p->retire_pending&&!out->operation_error&&!out->cleanup_error;}
 if(done){out->completed=1;p->retirement_operation_error=p->retirement_error=0;p->retire_pending=0;return out->cleanup_error;}return e?e:EBUSY;
}
int ssx3_gameplay_course_phase_shutdown_channels(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_course_phase_shutdown_channels_continue(g,p,&out);
 return out.completed&&out.operation_error?out.operation_error:e;
}
static int leave_phase(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p,int *done)
{
 *done=0;if(!g||!p||!g->process)return EINVAL;if(!p->script){int e=career_retire(g,p);if(e)return e;*done=1;return 0;}
 if(p->entry_stage>7)return EBUSY;p->leaving=1;struct ssx3_native_script_runtime *r=p->script;
 int e=career_retire(g,p);if(e)return e;e=phase_retire_players(g,p);if(e)return e;
 if(p->entry_stage<=6){struct ssx3_native_file_result result={0};struct ssx3_script_close_outcome closed={0};
  e=ssx3_script_course_close_continue(r,&result,&closed);
  if(closed.operation_error&&!p->retirement_operation_error)p->retirement_operation_error=closed.operation_error;
  if(closed.cleanup_error&&!p->retirement_error)p->retirement_error=closed.cleanup_error;
  if(!closed.completed)return e?e:EBUSY;p->entry_stage=7;
 }
 struct ssx3_sound_cancel_outcome child={0};e=ssx3_script_course_cancel_channel_continue(r,1,&child);
 phase_retire_result(p,&child);if(!child.completed)return e?e:EBUSY;return phase_release_script(g,p,1,done);
}
int ssx3_gameplay_course_phase_leave_continue(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);int done=0;if(p)p->retire_pending=0;int e=leave_phase(g,p,&done);
 if(p){out->operation_error=p->retirement_operation_error;out->cleanup_error=p->retirement_error;out->pending=!done&&p->retire_pending&&!out->operation_error&&!out->cleanup_error;}
 if(done){out->completed=1;p->retirement_operation_error=p->retirement_error=0;p->retire_pending=0;return out->cleanup_error;}return e?e:EBUSY;
}
int ssx3_gameplay_course_phase_leave(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_course_phase_leave_continue(g,p,&out);
 return out.completed&&out.operation_error?out.operation_error:e;
}

/* D5230 on the same embedded object, with ordered real owners. */
int ssx3_gameplay_course_state10_enter(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p)
{
 if(!g||!p||!g->process||!g->process->frontend||!g->course||!g->players||!p->script)return EINVAL;
 struct ssx3_native_game_process_context *process=g->process;
 struct ssx3_game_services_owner *services=process->frontend->services;
 if(!services)return ENODATA;
 if(p->state10_entry_error)return p->state10_entry_error;
 int e=0,present=0,native=0;
 if(!p->state10_entry_stage){
  p->flag_1c=0;
  int special=0;e=state10_script_special(p->script,&special);if(e)return e;p->flag_1c=(uint8_t)special;
  p->state10_entry_stage=1;
 }
 if(p->state10_entry_stage==1){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;p->state10_entry_stage=2;}
 if(p->state10_entry_stage==2){e=ssx3_game_services_kind_access(services,13,&present);if(e)return e;if(!present)return ENODATA;p->state10_entry_stage=3;}
 if(p->state10_entry_stage==3){
  /* 52EC0 can partially write real award owners before native failure: never
   * restart it and duplicate those effects on a subsequent caller. */
  e=ssx3_rider_award_career_initialize(process,services);
  if(e){p->state10_entry_error=e;return e;}p->state10_entry_stage=4;
 }
 if(p->state10_entry_stage==4){
  p->state10_category=process->game_mode.selection.category;
  p->state10_session=process->game_mode.selection.session;
  int32_t course=g->course->mapping.selection;
  if(!p->state10_session&&course!=14&&course!=15&&course!=16){p->state10_mode=4;p->state10_argument=0;}
  else {p->state10_mode=1;p->state10_argument=!p->state10_session;}
  p->state10_entry_stage=5;
 }
 if(p->state10_entry_stage==5){
  if(p->state10_category==4)ssx3_player_manager_set_state(g->players,3);
  p->state10_entry_stage=6;
 }
 if(p->state10_entry_stage==6){
  if(!ssx3_game_services_select_provider(services,0,&native))return native?native:EIO;
  p->state10_entry_stage=7;
 }
 if(p->state10_entry_stage==7){
  if(!g->actor_registry||!g->actor_registry->script_loan)return ENODATA;
  struct ssx3_wscript_process *script=g->actor_registry->script_loan;struct ssx3_sound_cancel_outcome child={0};int retained=0;
  e=ssx3_wscript_course_initialize_owned_continue(script,process,script,0,&retained,&child);p->state10_wscript_pending=child.pending;
  if(child.operation_error&&!p->retirement_operation_error)p->retirement_operation_error=child.operation_error;
  if(child.cleanup_error&&!p->retirement_error)p->retirement_error=child.cleanup_error;
  if(child.completed)p->state10_entry_stage=8;
  if(child.operation_error||child.cleanup_error||e){if(!child.pending&&!p->state10_entry_error&&!child.cleanup_error)p->state10_entry_error=child.operation_error?child.operation_error:e;return child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;}
  if(!child.completed)return EBUSY;
 }
 if(p->state10_entry_stage==8){
  int32_t course=process->game_mode.selection.course;
  if(course<0||course>=22)return ERANGE;
  p->state10_entry_stage=process->game_mode.map_catalog.course_station[course]==1?9:12;
 }
 if(p->state10_entry_stage==9){e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;if(!present)return ENODATA;p->state10_entry_stage=10;}
 if(p->state10_entry_stage==10){
  /* 51AB0(0, course): use live kind1 selection and its mapped profile. */
  struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
  if(!characters||!data||characters->active_selections[0]>=6)return ENODATA;
  int32_t profile;if(!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>=3)return ERANGE;
  int32_t character=data->current_selections[characters->active_selections[0]].character;
  if(character<0||character>=10)return ERANGE;
  characters->profiles[profile][character].return_station=(uint32_t)process->game_mode.selection.course;
  ssx3_diagnostic("station profile=%d rider=%d course=%d",profile,character,process->game_mode.selection.course);
  p->state10_entry_stage=11;
 }
 if(p->state10_entry_stage==11){
  if(!ssx3_game_services_commit_current_selection(services,&native))return native?native:EIO;
  p->state10_entry_stage=12;
 }
 if(p->state10_entry_stage==12){g->players->state_flag_15=(p->state10_category!=4);p->state10_entry_stage=13;}
 if(p->state10_entry_stage==13){
  /* A6890(0): timer only resets when the resulting mask is zero. */
  if(!g->timer)return ENODATA;
  g->timer->flags&=~1u;if(!g->timer->flags)g->timer->elapsed=0.0f;
  p->state10_entry_stage=14;
 }
 if(p->state10_entry_stage==14){
  if(p->state10_session){
   p->state10_mode=1;p->state10_argument=0;
   if(atomic_load(&p->script->execution_phase)==2||p->state10_script_play_pending==2){
    e=state10_script_play(g,p,1,0,1);if(e)return e;
   }
  }else if(p->special){e=state10_script_play(g,p,1,1,0);if(e)return e;}
  p->state10_entry_stage=15;
 }
 if(p->state10_entry_stage==15){
  if(p->state10_session&&(atomic_load(&p->script->execution_phase)==2||p->state10_script_play_pending==1)){
   e=state10_script_play(g,p,0,0,1);if(e)return e;
  }
  p->state10_entry_stage=16;
 }
 if(p->state10_entry_stage==16){
  struct ssx3_native_game_audio *audio=process->frontend->audio;
  if(!audio||!audio->owner)return ENODATA;
  struct ssx3_sound_sequence *sequence=audio->owner->music.current_sequence;
  if(sequence&&!ssx3_frontend_sequence_pause(sequence,0,&native)){p->state10_entry_error=native?native:EIO;return p->state10_entry_error;}
  p->state10_entry_stage=17;
 }
 if(p->state10_entry_stage==17){
  struct ssx3_sound_cancel_outcome child={0};e=state10_speech_continue(g,p,0,&child);
  if(child.operation_error||child.cleanup_error)p->state10_entry_error=child.operation_error?child.operation_error:child.cleanup_error;
  if(e&&!p->state10_entry_error&&e!=EBUSY&&e!=EAGAIN)p->state10_entry_error=e;
  if(p->state10_entry_error)return p->state10_entry_error;
  if(!child.completed)return e?e:EBUSY;
  p->state10_script_touched=p->state10_script_phase_owned=p->state10_script_play_pending=0;
  p->state10_entry_stage=18;
 }
 return 0;
}

/* D53F0, with F8120's state!=3 return; state3 needs its active task. */
int ssx3_gameplay_course_state10_update(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p)
{
 if(!g||!p||!g->course||!p->script||p->state10_entry_stage!=18||p->state10_exit_stage)return EINVAL;
 if(p->flag_1c){
  int special=0;int e=state10_script_special(p->script,&special);if(e)return e;
  if(!special){e=ssx3_course_requests_allow_sky(&g->course->requests);if(e)return e;p->flag_1c=0;}
 }
 int32_t status=0;int e=ssx3_script_course_source_state(p->script,1,&status);if(e)return e;
 if(!status&&p->state10_mode){g->state_service.pending=p->state10_mode;g->state_service.pending_argument=p->state10_argument;}
 return 0;
}
/* D5440 as a component callback. CAC90's subsequent selection/entry of the
 * pending state remains a separate owner operation. */
int ssx3_gameplay_course_state10_exit(struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_course_phase *p)
{
 if(!g||!p||!g->process||!g->process->frontend||!g->replay||!g->views||!g->world)return EINVAL;
 if(p->state10_exit_stage==7)return 0;
 if(!p->script)return EINVAL;
 if(p->state10_entry_stage!=18||!g->actor_registry||!g->actor_registry->script_loan)return EBUSY;
 struct ssx3_wscript_process *script=g->actor_registry->script_loan;
 struct ssx3_game_services_owner *services=g->process->frontend->services;
 if(!services)return ENODATA;
 int e=0,present=0;
 if(!p->state10_exit_stage){e=ssx3_wscript_course_destroy_missions(script);if(e)return e;p->state10_exit_stage=1;}
 if(p->state10_exit_stage==1){e=ssx3_native_gameplay_course_input_reset(g);if(e)return e;p->state10_exit_stage=2;}
 if(p->state10_exit_stage==2){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;p->state10_exit_stage=3;}
 if(p->state10_exit_stage==3){
  /* 167E30: actual category4 single-Human challenge construction and
   * ED960 on the retained CourseInput owner precede 1667A0 programs. */
  if(g->process->game_mode.selection.category==4&&g->players->human_count==1){
   e=ssx3_wscript_course_enter_challenges(script,g);if(e)return e;
  }
  e=ssx3_wscript_course_exit_programs(script);if(e)return e;
  e=ssx3_wscript_course_finish_exit(script);if(e)return e;p->state10_exit_stage=4;
 }
 if(p->state10_exit_stage==4){
  e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
  e=ssx3_native_replay_reset_recording(g->replay,g->players->human_count);if(e)return e;
  /* reset_recording has admitted the same constructed owner; start_recording
   * cannot fail once that owner is held and its inputs are unchanged. */
  e=ssx3_native_replay_start_recording(g->replay);if(e)return e;
  p->special=0;p->state10_exit_stage=5;
 }
 if(p->state10_exit_stage==5){
  int category=g->process->game_mode.selection.category,session=g->process->game_mode.selection.session;
  if(!p->state10_exit_step){
   if(!session){
    e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
    int course=g->process->game_mode.selection.course;if(course<0||course>=23)return ERANGE;
    e=ssx3_game_services_state10_visit(services,g->process->game_mode.map_catalog.course_id[course]);if(e)return e;
   }
   p->state10_exit_step=1;
  }
  if(p->state10_exit_step==1){
   if(category==5||category==6){int accepted;
    e=ssx3_game_mode_threshold_award(&g->process->game_mode,g->players,0,0,&accepted);if(e)return e;
   }
   p->state10_exit_step=2;
  }
  if(g->views->camera_count==1){
   struct ssx3_game_view *view=g->views->owned_views[0];if(!view)return ENODATA;
   /* D54F9: GameView+B0 is the configured view index; zero selects World
    * view1, every nonzero value selects World view0. */
   unsigned index=view->view_index==0?1u:0u;
   g->world->parent.grid.sections.views[index].enabled=0;
  }
  p->state10_exit_stage=6;
 }
 if(p->state10_exit_stage==6){
  struct ssx3_native_game_process_context *process=g->process;
  int lock=pthread_mutex_lock(&process->script_lock);if(lock)return lock;
  if(process->script_runtime!=p->script||!p->script->phase_borrowers)e=EINVAL;
  else {--p->script->phase_borrowers;p->script=NULL;}
  int unlock=pthread_mutex_unlock(&process->script_lock);if(e)return e;if(unlock)return unlock;
  p->entry_stage=p->update_stage=p->leaving=0;
  p->state10_exit_stage=7;p->state10_exit_step=0;
 }
 return 0;
}
