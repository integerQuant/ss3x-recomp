#include "audio/sound_gameplay_events.h"
#include "audio/sound_process.h"
#include "audio/sound_gameplay_frame.h"
#include "audio/sound_script_music.h"
#include "audio/sound_player_special.h"
#include "physics/sound_player_queue.h"
#include "services/game_configuration.h"
#include "services/renderer_numeric.h"
#include "physics/sound_player_finish.h"
#include "audio/sound_speech.h"
#include "audio/sound_inherited.h"
#include "audio/speech_schedule.h"
#include "audio/speech_events.h"
#include "audio/speech_banks.h"
#include "audio/speech_selection.h"
#include "services/game_process_context.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_sound_view.h"
#include "services/game_services.h"
#include "services/game_services_data.h"
#include "frontend/character_process.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "audio/frontend_sequence.h"
#include "audio/music_song.h"
#include "services/process_callbacks.h"
#include "audio/music_voice.h"
#include "services/actor.h"
#include "audio/sound_clock.h"
#include "audio/sound_scene_consumers.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

int ssx3_sound_gameplay_career_speech(struct ssx3_native_sound_context *sound,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;
 if(!sound||!sound->process||!sound->process->callbacks||!sound->settings.actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(ssx3_native_float_equal(sound->settings.values[3].requested,0.0f)){*consumed=1;return 0;}
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process||!process->gameplay)return ENODATA;
 int present=0,error=ssx3_game_services_kind_access(sound->process->services,0,&present);
 if(error)return error;if(!present)return ENODATA;
 if(process->game_mode.selection.category==4){*consumed=1;return 0;}
 error=ssx3_game_services_kind_access(sound->process->services,0,&present);
 if(error)return error;if(!present)return ENODATA;
 if(process->game_mode.selection.session!=0){*consumed=1;return 0;}
 struct ssx3_player_manager *manager=process->gameplay->players;
 if(!manager||!manager->constructed)return ENODATA;
 if(manager->player_count>1){*consumed=1;return 0;}
 error=ssx3_native_audio_actor_lock(sound->settings.actor);if(error)return error;
 int found=0;error=ssx3_sound_player_queue_contains(sound,0,0,&found);
 if(!error&&found)*consumed=1;
 if(!error&&!found){int accepted=0;
  error=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,0x20c0,NULL,11,0,NULL,0,&accepted);
  if(!error){*consumed=1;
   if(accepted){struct ssx3_game_configuration *config=NULL;int native=0;
    if(!ssx3_game_services_configuration(sound->process->services,&config,&native))error=native?native:EIO;
    else if(!config)error=ENODATA;
    if(!error){unsigned language=(config->current.flags>>22)&7u;
     struct ssx3_speech_request request={.event_id=UINT32_C(0x010020c0),.parameter_count=2};
     request.parameters[0]=language==1?2:language==2?4:language==3?8:1;request.parameters[1]=1;
     int queued=0;error=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);
    }
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return error?error:unlock;
}
void ssx3_sound_gameplay_events_initialize(struct ssx3_sound_gameplay_events *o)
{
 memset(o,0,sizeof *o);o->course_5e38=23;o->enabled_5e34=1;
}
int ssx3_sound_gameplay_events_snapshot(struct ssx3_native_sound_context *s,struct ssx3_native_gameplay_state *g)
{
 if(!s||!g||!g->players||!g->process||!s->process||!s->process->services)return EINVAL;
 if(g->process->game_mode.selection.session!=0)return ENOTSUP;
 struct ssx3_player_manager *m=g->players;if(!m->constructed||m->player_count<=0||!m->players[0])return ENODATA;
 int32_t selected=m->players[0]->selection_index;if(selected<0||selected>=19)return ERANGE;
 struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(s->process->services,&c,&data);if(e)return e;
 int32_t profile;if(!c||!data||!ssx3_character_selected_category(c,(unsigned)selected,&profile)||profile<0||profile>=3)return ENODATA;
 uint32_t slot=c->active_selections[profile];if(slot>=6)return ERANGE;
 int32_t character=data->current_selections[slot].character;if(character<0||character>=10||c->profiles_initialized!=30)return ENODATA;
 uint32_t flags=c->profiles[profile][character].progress[2];
 for(unsigned i=0;i<23;i++)s->gameplay_events.course_snapshot[i]=(uint8_t)((flags&(UINT32_C(1)<<i))==0);
 s->gameplay_events.snapshot_ready=1;return 0;
}
static struct ssx3_sound_clock_callback_result guard_clear_clock(void *target,struct ssx3_sound_clock_entry *entry)
{
 (void)entry;struct ssx3_native_sound_context *s=target;
 s->gameplay_events.guard_53f0=0;return (struct ssx3_sound_clock_callback_result){.game_result=1};
}
int ssx3_sound_gameplay_events_suppress(struct ssx3_native_sound_context *s,int *completed)
{
 if(!s||!completed||!s->process||!s->process->callbacks||!s->settings.actor)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->source_stopped||s->process->published!=s||s->process->retiring)return EBUSY;
 int e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
 s->gameplay_events.guard_53f0=1;int32_t payload[4]={0},slot=-1;
 e=ssx3_sound_clock_schedule(&s->inherited.clock,30000,guard_clear_clock,s,NULL,payload,&slot);
 if(slot>=0||!e)*completed=1;
 int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);return e?e:unlock;
}
int ssx3_sound_gameplay_events_guard(struct ssx3_native_sound_context *s,int *active)
{
 if(!s||!active||!s->settings.actor)return EINVAL;*active=0;
 int e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
 int guard=s->gameplay_events.guard_53f0;
 int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);if(unlock)return unlock;
 return guard?ssx3_sound_speech_character_active(&s->speech,10,active):0;
}
int ssx3_sound_gameplay_prepare_course(struct ssx3_native_sound_context *s,int32_t target,int *completed)
{
 if(!s||!completed||!s->process||!s->process->callbacks)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->source_stopped||s->process->published!=s||s->process->retiring||s->process->closing)return EBUSY;
 if((uint32_t)target>23)return ERANGE;
 struct ssx3_sound_gameplay_events *o=&s->gameplay_events;
 if(o->abort_stage||o->cancel_stage)return EBUSY;
 if(o->prepare_error)return o->prepare_error;if(o->stage||o->callback_active)return EBUSY;
 if(!o->prepare_stage){int e=ssx3_native_sound_context_acquire_player(s);if(e)return e;
  o->prepare_loan=1;o->prepare_target=target;o->prepare_stage=1;
 }else if(o->prepare_target!=target)return EBUSY;
 int e=0;
 if(o->prepare_stage==1){o->course_5e38=target;o->prepare_stage=2;}
 if(o->prepare_stage==2){
  struct ssx3_native_game_process_context *g=ssx3_native_game_process_current();int present=0;
  e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)goto failed;
  if(present){if(!g){e=ENODATA;goto failed;}int32_t ci=g->game_mode.selection.course;
   if((uint32_t)ci>=23){e=ERANGE;goto failed;}
   o->prepare_stage=g->game_mode.map_catalog.course_id[ci]==target?3:6;
  }else o->prepare_stage=6;
 }
 if(o->prepare_stage==3){s->finish_dj.blocked=0;s->speech.pending_actions[10]=0;
  s->gameplay_marker_5e4c=-1;s->finish_dj.initial_pending=0;o->prepare_stage=4;}
 if(o->prepare_stage==4){int done=0;e=ssx3_sound_gameplay_choose_song(s,&o->prepare_choice,&done);
  if(e)goto failed;if(!done)return EBUSY;o->prepare_stage=5;}
 if(o->prepare_stage==5){int committed=0;e=ssx3_sound_script_music_schedule(s,10,2,1,&committed);
  if(committed||!e)o->prepare_stage=6;if(e)goto failed;}
 if(o->prepare_stage==6){e=ssx3_native_sound_context_release_player(s);if(e)goto failed;
  o->prepare_loan=0;o->prepare_stage=0;*completed=1;return 0;}
 return EBUSY;
failed:o->prepare_error=e?e:EIO;return o->prepare_error;
}
int ssx3_sound_gameplay_prepare_course_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;struct ssx3_sound_gameplay_events *o=&s->gameplay_events;
 out->operation_error=o->prepare_error;
 if(o->prepare_loan){int e=ssx3_native_sound_context_release_player(s);if(e)return e;o->prepare_loan=0;}
 o->prepare_stage=0;o->prepare_error=0;memset(&o->prepare_choice,0,sizeof o->prepare_choice);out->completed=1;return 0;
}
int ssx3_sound_gameplay_prepare_course_abort(struct ssx3_native_sound_context *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_gameplay_prepare_course_abort_continue(s,&out);
 *completed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}

static int release_manager(struct ssx3_native_sound_context *s,struct ssx3_sound_gameplay_events *o)
{
 if(o->manager){if(!o->manager->sound_start_borrowers)return EINVAL;int e=ssx3_native_sound_context_release_player(s);if(e)return e;--o->manager->sound_start_borrowers;o->manager=NULL;}
 return 0;
}
static int failed(struct ssx3_sound_gameplay_events *o,int error)
{
 if(!o->error&&!o->event_cleanup_error)o->error=error?error:EIO;return o->error?o->error:o->event_cleanup_error;
}
static int playlist(struct ssx3_native_sound_context *s,int32_t value,int *committed)
{
 *committed=0;
 if(!s->music.playlist_enabled||s->music.active_playlist==(uint32_t)value){*committed=1;return 0;}
 if(s->music.current_sequence){int native=0,child=0;int32_t result=0;
  int ok=ssx3_frontend_sequence_select_attempt(s->music.current_sequence,value,0,&result,&child,&native);
  if(child){s->music.active_playlist=(uint32_t)value;*committed=1;}
  return ok?0:(native?native:EIO);
 }
 s->music.active_playlist=(uint32_t)value;*committed=1;return 0;
}
static int mode_allows(const struct ssx3_native_sound_context *s)
{return s->settings.output_mode==0||s->settings.output_mode==1||s->settings.output_mode==3;}
static void event_result(struct ssx3_sound_gameplay_events *o,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!o->error)o->error=child->operation_error;
 if(child->cleanup_error&&!o->event_cleanup_error)o->event_cleanup_error=child->cleanup_error;
}
static int event_music(struct ssx3_native_sound_context *s,unsigned program,int32_t selection,int peak,int *done)
{
 int retained=0;struct ssx3_sound_cancel_outcome child={0};struct ssx3_sound_gameplay_events *o=&s->gameplay_events;
 int e=peak?ssx3_sound_gameplay_load_peak_owned_continue(s,program,o,&retained,&child):
  ssx3_sound_gameplay_load_program_owned_continue(s,program,selection,o,&retained,&child);
 *done=child.completed;o->music_owned=retained!=0;event_result(o,&child);
 o->event_pending=child.pending&&retained&&!o->error&&!o->event_cleanup_error;
 return o->error?o->error:o->event_cleanup_error?o->event_cleanup_error:e;
}
static int speech_reset_step(struct ssx3_native_sound_context *s,struct ssx3_speech_reset_receipt *receipt,int *completed,int *pending)
{
 *completed=*pending=0;struct ssx3_sound_cancel_outcome child={0};
 int e=ssx3_sound_speech_reset_voice_zero_owned_continue(&s->speech,receipt,0,&child);*completed=child.completed;
 event_result(&s->gameplay_events,&child);
 if(child.operation_error||child.cleanup_error)return child.operation_error?child.operation_error:child.cleanup_error;
 if(!child.completed){*pending=child.pending;return *pending?0:e?e:EIO;}return e;
}
static int finish_cue_step(struct ssx3_native_sound_context *s,int first,int second,int *pending)
{
 *pending=0;struct ssx3_sound_cancel_outcome child={0};
 int e=ssx3_sound_finish_cue_20e5(s,&s->gameplay_events.cue,first,second,&child);
 event_result(&s->gameplay_events,&child);
 if(child.operation_error||child.cleanup_error)return child.operation_error?child.operation_error:child.cleanup_error;
 if(!child.completed){*pending=child.pending;return *pending?0:e?e:EIO;}return e;
}
struct event_clock_call {struct ssx3_native_sound_context *sound;struct ssx3_sound_clock_entry *entry;struct ssx3_sound_clock_callback_result result;int completed;};
static int scene18_announcement_prefix(struct ssx3_native_sound_context *s,struct ssx3_sound_clock_entry *entry,int *pending)
{
 struct ssx3_sound_gameplay_events *o=&s->gameplay_events;int e=0,done=0;*pending=0;
 if(!o->callback3_phase){o->callback3_phase=1;o->callback3_entry=entry;}
 else if(o->callback3_entry!=entry)return EBUSY;
 if(o->callback3_phase==1){int again=0;e=speech_reset_step(s,&o->callback_reset,&done,&again);
  if(e)return e;if(again){*pending=1;return 0;}if(done)o->callback3_phase=2;}
 if(o->callback3_phase==2){struct ssx3_native_game_process_context *g=ssx3_native_game_process_current();
  if(!g||!g->gameplay)return ENODATA;const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  e=ssx3_native_gameplay_sound_view(g->gameplay,&views,&state);if(e)return e;(void)views;
  o->callback3_phase=((state&&*state!=0&&*state<10)||ssx3_native_float_equal(s->settings.values[2].requested,0.0f))?7:3;
 }
 if(o->callback3_phase==3){int again=0;done=0;e=speech_reset_step(s,&o->callback_reset,&done,&again);
  if(e)return e;if(again){*pending=1;return 0;}if(done)o->callback3_phase=4;}
 if(o->callback3_phase==4){int accepted=0;e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
  e=ssx3_sound_speech_register_mapping_attempt(&s->speech,0,0x20e5,NULL,10,0,NULL,0,&accepted);
  if(!e)o->callback3_phase=accepted?5:7;
  int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);if(!e)e=unlock;if(e){o->speech_error=1;return e;}}
 if(o->callback3_phase==5){struct ssx3_game_configuration *configuration=NULL;int native=0;
  if(!ssx3_game_services_configuration(s->process->services,&configuration,&native))return native?native:EIO;
  if(!configuration)return ENODATA;uint32_t language=(configuration->current.flags>>22)&7u;
  o->callback3_language=language<4?(UINT32_C(1)<<language):1u;s->startgate_first_speech=0;o->callback3_phase=6;
 }
 if(o->callback3_phase==6){struct ssx3_speech_request request={.event_id=UINT32_C(0x010020e5),.parameter_count=3};
  request.parameters[0]=(int32_t)o->callback3_language;request.parameters[1]=(entry->payload[0]==2||entry->payload[0]==4)?2:1;request.parameters[2]=(entry->payload[0]==1||entry->payload[0]==2)?2:1;
  e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;int queued=0;
  e=ssx3_speech_schedule_enqueue(&s->process->speech_schedule,&request,&queued);if(!e)o->callback3_phase=7;
  int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);if(!e)e=unlock;if(e){o->speech_error=1;return e;}
 }
 if(o->callback3_phase==7){int32_t count=0;e=ssx3_sound_speech_process_scene18_group_zero(&s->speech,&s->process->speech_schedule,&s->process->speech_banks,&ssx3_process_speech_selection_flag,&count);
  if(e==EBUSY){int again=0,diagnostic=0;int x=ssx3_sound_speech_scene18_pending(&s->speech,&again,&diagnostic);if(x)return x;if(again){*pending=1;return 0;}if(diagnostic)e=diagnostic;}
  if(e){o->speech_error=1;return e;}o->callback3_phase=8;}
 return 0;
}
static void event_clock_source(void *arg)
{
 struct event_clock_call *c=arg;struct ssx3_native_sound_context *s=c->sound;struct ssx3_sound_gameplay_events *o=&s->gameplay_events;
 if(o->cancel_stage){c->result.native_pending=1;c->completed=1;return;}
 if(o->callback_error){c->result.native_error=o->callback_error;c->completed=1;return;}
 if(o->callback_active){c->result.native_error=EBUSY;c->completed=1;return;}
 o->callback_active=1;int e=0;
 int32_t value=c->entry->payload[0];
 if(value!=0&&value!=1&&value!=2&&value!=3&&value!=4&&value!=5&&value!=7){o->callback_active=0;c->result.game_result=1;c->completed=1;return;}
 if(!e&&(value==3||value==4||value==5)&&c->entry->payload[1]==-1){o->callback_active=0;c->result.game_result=1;c->completed=1;return;}
 if(value!=5){int pending=0;e=scene18_announcement_prefix(s,c->entry,&pending);
  if(pending){o->callback_active=0;c->result.native_pending=1;c->completed=1;return;}
  if(e){if(o->callback3_phase>=5)o->speech_error=1;if(!o->callback_error)o->callback_error=e;if(!s->scene18_latched_error)s->scene18_latched_error=e;o->callback_active=0;c->result.native_error=e;c->completed=1;return;}}
 if(!e&&value==7){s->speech.pending_actions[11]=1;s->startgate_speech_sent=1;
  if(!s->music.current_sequence||!s->music.current_sequence->song)e=ENODATA;
  else s->startgate_music_sed=s->music.current_sequence->song->sed_value;
 }
 struct ssx3_native_game_process_context *g=ssx3_native_game_process_current();
 if(!e&&!g)e=ENODATA;
 if(!e){int present=0;e=ssx3_game_services_kind_access(s->process->services,0,&present);if(!e&&!present)e=ENODATA;}
 if(!e){int event=g->game_mode.selection.event;
  if(value==3||value==4||value==5){
   if(event<6||event>11){
    struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
    e=ssx3_game_services_player_state_borrow_marshaled(s->process->services,&characters,&data);
    if(!e&&!characters)e=ENODATA;
    if(!e){int32_t profile;uint32_t slot=characters->active_selections[0];
     if(slot>=6||!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>=3)e=ENODATA;
     else{int32_t character=characters->selections[slot].character;int available=0,native=0;
      if(character<0||character>=10)e=ERANGE;
      else if(!ssx3_game_services_peak_available(s->process->services,(unsigned)profile,(unsigned)character,1,&available,&native))e=native?native:EIO;
      else if(available){int32_t ci=g->game_mode.selection.course;if((uint32_t)ci>=23)e=ERANGE;
       else{int32_t course=g->game_mode.map_catalog.course_id[ci];
        if((uint32_t)course>=23)e=ERANGE;
        else{static const uint8_t group[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
         if((uint32_t)course<22&&group[course]==1&&o->course_snapshot[course]==1){
          if(course<=7)s->speech.pending_actions[9]=1;o->course_snapshot[course]=0;}}}
      }
     }
    }
   }
   if(!e){s->startgate_speech_sent=1;s->startgate_music_sed=c->entry->payload[1];}
  }else if(value==7){int32_t ci=g->game_mode.selection.course;if((uint32_t)ci>=23)e=ERANGE;
   else{static const uint8_t group[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
    int32_t course=g->game_mode.map_catalog.course_id[ci];if((uint32_t)course<22&&group[course]==2)o->course_snapshot[15]=0;else o->course_snapshot[16]=0;}
  }else if(event<6||event>11){if(value==0){s->speech.pending_actions[8]=1;
    int32_t ci=g->game_mode.selection.course;if((uint32_t)ci>=23)e=ERANGE;
    else{static const uint8_t group[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};int32_t course=g->game_mode.map_catalog.course_id[ci];
     if((uint32_t)course<22&&group[course]==1){s->speech.pending_actions[10]=1;o->course_snapshot[14]=0;s->finish_dj.parameter=2;}}
   }else s->speech.pending_actions[2]=1;}
 }
 if(e&&!o->callback_error)o->callback_error=e;if(value==3&&e&&!s->scene18_latched_error)s->scene18_latched_error=e;o->callback_active=0;
 if(e)c->result.native_error=e;else {if(value!=5){o->callback3_phase=0;o->callback3_group_reserved=0;o->callback3_entry=NULL;}c->result.game_result=1;}
 c->completed=1;
}
static struct ssx3_sound_clock_callback_result event_clock(void *target,struct ssx3_sound_clock_entry *entry)
{
 struct ssx3_native_sound_context *s=target;if(!s||!entry||!s->process||!s->process->callbacks||!s->process->callbacks->actor||!s->settings.actor)return (struct ssx3_sound_clock_callback_result){.native_error=EINVAL};
 struct event_clock_call c={.sound=s,.entry=entry};int native=0;
 if(!ssx3_native_audio_actor_call_source(s->settings.actor,s->process->callbacks->actor,event_clock_source,&c,&native)){
  if(!c.completed&&native==EAGAIN)return (struct ssx3_sound_clock_callback_result){.native_pending=1};
  if(c.completed){if(!c.result.native_error)c.result.native_error=native?native:EIO;return c.result;}
  return (struct ssx3_sound_clock_callback_result){.native_error=native?native:EIO};
 }
 return c.result;
}
int ssx3_sound_gameplay_events_challenge_ready(struct ssx3_native_sound_context *s,int *ready)
{
 if(!s||!ready||!s->process||!s->process->callbacks||!s->inherited.clock.actor)return EINVAL;*ready=0;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->gameplay_events.callback_error)return s->gameplay_events.callback_error;
 if(s->scene18_latched_error)return s->scene18_latched_error;
 if(s->scene11.error)return s->scene11.error;
 int e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 *ready=!s->inherited.clock.dispatch_depth&&!s->scene18.stage&&!s->scene11.stage&&!s->scene_marker.stage&&!s->gameplay_events.callback3_phase&&!s->gameplay_events.callback_active;
 return ssx3_native_audio_actor_unlock(s->inherited.clock.actor);
}
int ssx3_sound_gameplay_events_challenge_cancel(struct ssx3_native_sound_context *s,int *done)
{
 if(!s||!done||!s->process||!s->process->callbacks||!s->inherited.clock.actor)return EINVAL;*done=0;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->gameplay_events.callback_error)return s->gameplay_events.callback_error;
 if(s->scene18_latched_error)return s->scene18_latched_error;
 if(s->scene11.error)return s->scene11.error;
 int e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 if(s->inherited.clock.dispatch_depth||s->scene18.stage||s->scene11.stage||s->scene_marker.stage||s->gameplay_events.callback3_phase||s->gameplay_events.callback_active)e=EBUSY;
 else {int child=0;
  if(!s->challenge_sound.cancel_phase){e=ssx3_sound_challenge_cancel_music_clock(s,&child);if(child)s->challenge_sound.cancel_phase=1;if(!e&&!child)e=EBUSY;}
  if(!e&&s->challenge_sound.cancel_phase==1){child=0;e=ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,event_clock,s,&child);if(child)s->challenge_sound.cancel_phase=2;if(!e&&!child)e=EBUSY;}
  if(!e&&s->challenge_sound.cancel_phase==2){child=0;e=ssx3_sound_scene18_cancel(s,&child);if(child)s->challenge_sound.cancel_phase=3;if(!e&&!child)e=EBUSY;}
  if(!e&&s->challenge_sound.cancel_phase==3)*done=1;
 }
 int release=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);return e?e:release;
}
int ssx3_sound_gameplay_scene11_timer(const struct ssx3_native_sound_context *s,const struct ssx3_sound_clock_entry *e)
{return s&&e&&e->active&&e->callback==event_clock&&e->target==s&&e->selector==1500&&e->payload[0]==4;}
int ssx3_sound_gameplay_scene11_announcement(struct ssx3_native_sound_context *s,int initialized,int *committed)
{
 if(!s||!committed)return EINVAL;*committed=0;
 int32_t payload[4]={4,initialized?1:0,0,0},slot=-1;
 int e=ssx3_sound_clock_schedule(&s->inherited.clock,1500,event_clock,s,NULL,payload,&slot);
 if(slot>=0)*committed=1;return e;
}
int ssx3_sound_gameplay_scene18_timer(const struct ssx3_native_sound_context *s,const struct ssx3_sound_clock_entry *e)
{return s&&e&&e->active&&e->callback==event_clock&&e->target==s&&e->selector==1500&&e->payload[0]==3;}
int ssx3_sound_gameplay_scene18_announcement(struct ssx3_native_sound_context *s,int32_t sed,int *committed)
{
 if(!s||!committed)return EINVAL;*committed=0;
 int32_t payload[4]={3,sed,0,0},slot=-1;
 int e=ssx3_sound_clock_schedule(&s->inherited.clock,1500,event_clock,s,NULL,payload,&slot);
 if(slot>=0)*committed=1;return e;
}
int ssx3_sound_gameplay_events_begin_tail(struct ssx3_native_sound_context *s,int *completed)
{
 if(!s||!completed||!s->process||!s->process->callbacks)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 struct ssx3_native_game_process_context *g=ssx3_native_game_process_current();if(!g)return ENODATA;
 struct ssx3_sound_gameplay_events *o=&s->gameplay_events;if(o->error)return o->error;if(o->callback_error)return o->callback_error;
 if(o->startup_phase==0){
  if(s->finish_dj.initial_pending||g->game_mode.selection.session!=0){*completed=1;return 0;}
  int32_t ci=g->game_mode.selection.course;if((uint32_t)ci>=23)return ERANGE;
  int32_t course=g->game_mode.map_catalog.course_id[ci];int32_t payload[4]={0,0,0,0};
  if(course>=17&&course<=21){o->startup_phase=2;s->gameplay_marker_5e4c=13;payload[0]=2;}
  else{if(!s->music.current_sequence||!s->music.current_sequence->song)return ENODATA;o->startup_phase=2;payload[0]=4;payload[1]=s->music.current_sequence->song->sed_value;}
  int32_t slot=-1;int e=ssx3_sound_clock_schedule(&s->inherited.clock,2,event_clock,s,NULL,payload,&slot);
  if(slot>=0||!e)o->startup_phase=1;if(e)return failed(o,e);
 }
 o->startup_phase=0;*completed=1;return 0;
}
static int event_locked(struct ssx3_native_sound_context *s,const void *caller,int32_t kind,int *admitted,int *completed,int *executed)
{
 if(!s||!caller||!admitted||!completed||!executed||!s->process||!s->process->callbacks||!s->settings.actor)return EINVAL;*completed=0;*admitted=0;*executed=0;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->process->published!=s||s->source_stopped||s->process->retiring||s->process->closing)return EBUSY;
 if(kind!=19&&kind!=20)return ENOTSUP;
 struct ssx3_sound_gameplay_events *o=&s->gameplay_events;
 if(o->event_owner&&o->event_owner!=caller)return EBUSY;
 if(o->event_owner==caller)*admitted=1;
 if(o->abort_stage||o->cancel_stage)return EBUSY;
 if(o->error)return o->error;if(o->event_cleanup_error)return o->event_cleanup_error;if(o->callback_error)return o->callback_error;if(o->prepare_stage)return EBUSY;
 if(kind==19&&!o->stage&&!o->enabled_5e34){*executed=1;o->event_owner=caller;o->kind=(unsigned)kind;*admitted=1;int done=0;int e=playlist(s,19,&done);if(e)return failed(o,e);if(done){*completed=1;o->event_owner=NULL;o->kind=0;}return done?0:EBUSY;}
 struct ssx3_native_game_process_context *g=ssx3_native_game_process_current();
 if(!g||!g->gameplay||!g->gameplay->players||!s->process->services)return ENODATA;
 struct ssx3_player_manager *m=g->gameplay->players;int e=0,present=0;
 if(!o->stage){
  if(!m->constructed||m->player_count<=0||m->player_count>6||!m->players[0])return ENODATA;
  if(m->sound_start_borrowers==UINT_MAX)return EOVERFLOW;
  e=ssx3_native_sound_context_acquire_player(s);if(e)return e;
  ++m->sound_start_borrowers;o->manager=m;o->kind=(unsigned)kind;o->event_owner=caller;*admitted=1;o->stage=1;
 }else if(o->kind!=(unsigned)kind||o->manager!=m)return EBUSY;
 *executed=1;
 if(kind==19){
  if(o->stage==1){
   e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return failed(o,e);
   uint8_t initial_pending=s->finish_dj.initial_pending,blocked=s->finish_dj.blocked;
   uint8_t secondary=s->settings.secondary_enabled;
   int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);if(unlock)return failed(o,unlock);
   if(!o->enabled_5e34){int done=0;e=playlist(s,19,&done);if(e)return failed(o,e);if(!done)return EBUSY;o->stage=9;}
   else{
    e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e||!present)return failed(o,e?e:ENODATA);
    int32_t course=g->game_mode.selection.course;if((uint32_t)course>=23)return failed(o,ERANGE);
    course=g->game_mode.map_catalog.course_id[course];
    if((course>=14&&course<=16)&&!initial_pending){
     int category=g->game_mode.selection.category;
     if(!mode_allows(s)||category==5||category==6)o->stage=8;
     else o->stage=18;
    }else if((course>=14&&course<=16)||initial_pending){
     if(!mode_allows(s)){o->stage=8;}
     else{static const uint8_t group[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
      if((uint32_t)course>=22)return failed(o,ERANGE);
      if(!secondary&&s->music.playlist_enabled&&s->music.current_sequence){int native=0;
       if(!ssx3_frontend_sequence_fade(s->music.current_sequence,2.0f,&native))return failed(o,native?native:EIO);}
      if(group[course]==1){int changed=s->gameplay_marker_5e4c!=11;s->gameplay_marker_5e4c=11;
       if(changed)o->stage=13;else o->stage=8;
      }else{s->gameplay_marker_5e4c=-1;o->stage=15;}
     }
    }else
    if(course<17||course>21||blocked)o->stage=8;else o->stage=2;
   }
  }
  if(o->stage==2){int pending=0;e=finish_cue_step(s,0,1,&pending);if(pending){o->event_pending=1;return EBUSY;}
   if(e){o->speech_error=1;return failed(o,e);}o->stage=3;}
  if(o->stage==3){int32_t count=0;e=ssx3_sound_speech_process_group_zero(&s->speech,&s->process->speech_schedule,&s->process->speech_banks,&ssx3_process_speech_selection_flag,&count);if(e){o->speech_error=1;return failed(o,e);}o->stage=4;}
  if(o->stage==4){e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return failed(o,e);
   s->speech.pending_actions[2]=1;o->stage=8;e=ssx3_native_audio_actor_unlock(s->settings.actor);if(e)return failed(o,e);}
  if(o->stage==18){
   if(!s->music.current_sequence||!s->music.current_sequence->song)return failed(o,ENODATA);
   int32_t payload[4]={s->finish_dj.blocked?5:4,s->music.current_sequence->song->sed_value,0,0},slot=-1;
   e=ssx3_sound_clock_schedule(&s->inherited.clock,0,event_clock,s,NULL,payload,&slot);
   if(slot>=0||!e)o->stage=19;if(e)return failed(o,e);
  }
  if(o->stage==19){int done=0;e=playlist(s,0,&done);if(e)return failed(o,e);if(!done)return EBUSY;o->stage=8;}
  if(o->stage==15){int done=0;e=ssx3_sound_gameplay_choose_song(s,&o->choice,&done);if(e)return failed(o,e);if(!done)return EBUSY;o->stage=16;}
  if(o->stage==16){int committed=0;e=ssx3_sound_script_music_schedule(s,2000,1,1,&committed);if(committed||!e)o->stage=17;if(e)return failed(o,e);}
  if(o->stage==17){int32_t payload[4]={7,0,0,0},slot=-1;e=ssx3_sound_clock_schedule(&s->inherited.clock,1500,event_clock,s,NULL,payload,&slot);
   if(slot>=0||!e)o->stage=8;if(e)return failed(o,e);}
  if(o->stage==13){int committed=0;e=ssx3_sound_script_music_schedule(s,3000,0,1,&committed);if(committed||!e)o->stage=14;if(e)return failed(o,e);}
  if(o->stage==14){int32_t payload[4]={0,0,0,0},slot=-1;e=ssx3_sound_clock_schedule(&s->inherited.clock,2500,event_clock,s,NULL,payload,&slot);
   if(slot>=0||!e)o->stage=8;if(e)return failed(o,e);}
  if(o->stage==8){e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return failed(o,e);
   s->finish_dj.blocked=0;o->stage=9;e=ssx3_native_audio_actor_unlock(s->settings.actor);if(e)return failed(o,e);}
 }else{
  if(o->stage==1){e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return failed(o,e);
   o->music_first=1;s->script_sound_active_5e14=1;s->finish_summary.threshold=o->course_5e38;s->finish_dj.blocked=0;
   s->gameplay_marker_5e4c=-1;s->finish_dj.initial_pending=0;s->startgate_speech_sent=0;memset(s->speech.pending_actions,0,sizeof s->speech.pending_actions);
   o->stage=2;e=ssx3_native_audio_actor_unlock(s->settings.actor);if(e)return failed(o,e);}
  if(o->stage==2){int done=0;e=ssx3_sound_challenge_cancel_music_clock(s,&done);if(e)return failed(o,e);if(!done)return EBUSY;o->stage=20;}
  if(o->stage==20){int done=0;e=ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,event_clock,s,&done);if(e)return failed(o,e);if(!done)return EBUSY;o->stage=3;}
  if(o->stage==3){
   e=ssx3_sound_surface_stop(s,ssx3_process_sound_surface_stop_seconds);if(e)return failed(o,e);o->stage=4;}
  if(o->stage==4||o->stage==5){unsigned slot=o->stage-4;struct ssx3_player *p=m->players[0];
   if(!p)return failed(o,ENODATA);if(p->loop_sound[slot]>=0){struct ssx3_sound_monitor_outcome out={0};
    e=ssx3_sound_inherited_stop_monitor(&s->inherited,1,p->loop_sound[slot],0.75f,&out);
    if(!e||out.backend_completed){p->loop_sound[slot]=-1;++o->stage;}
    if(e)return failed(o,e);
   }else ++o->stage;
  }
  if(o->stage==6){e=ssx3_sound_player_metric_special_end(s,NULL);if(e)return failed(o,e);o->stage=7;}
  if(o->stage==7){
   if(mode_allows(s)){
    int32_t ci=g->game_mode.selection.course;if((uint32_t)ci>=23)return failed(o,ERANGE);
    int32_t course=g->game_mode.map_catalog.course_id[ci],category=g->game_mode.selection.category;
    if(category!=4&&((course>=0&&course<=7)||category==0||category==1||category==5||category==6)){
     int32_t current,round,elapsed;uint8_t fb,fa;
     e=ssx3_game_mode_hud_state(&g->game_mode,&current,&round,&fb,&elapsed,&fa);if(e)return failed(o,e);
     if(current>1){o->stage=10;goto music;}
    }
    o->stage=21;
   }else o->stage=30;
  }
event20_tail:
  if(o->stage==21){
   int32_t target=o->course_5e38;
   if(target>=14&&target<=16){
    if(o->course_snapshot[target]==1){int active=0;e=ssx3_sound_gameplay_events_guard(s,&active);if(e)return failed(o,e);
     if(!active){int done=0,pending=0;e=speech_reset_step(s,&o->event_reset,&done,&pending);if(pending){o->event_pending=1;return EBUSY;}
      if(e||!done)return failed(o,e?e:EIO);}
     o->stage=31;
    }
   }
   if(o->stage==21)o->stage=o->music_first&&target!=23?22:24;
  }
  if(o->stage==22){int done=0;e=ssx3_sound_gameplay_choose_song(s,&o->choice,&done);if(e)return failed(o,e);if(!done)return EBUSY;o->stage=23;}
  if(o->stage==23){int committed=0;e=ssx3_sound_script_music_schedule(s,10,2,1,&committed);if(committed||!e)o->stage=24;if(e)return failed(o,e);}
  if(o->stage==24){
   int present=0;e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)return failed(o,e);
   int32_t ci=g->game_mode.selection.course;if((uint32_t)ci>=23)return failed(o,ERANGE);
   if(s->finish_summary.threshold!=23&&g->game_mode.map_catalog.course_id[ci]!=s->finish_summary.threshold){int active=0;
    e=ssx3_sound_gameplay_events_guard(s,&active);if(e)return failed(o,e);o->stage=active?29:25;
   }else o->stage=29;
  }
  if(o->stage==25){int pending=0;e=finish_cue_step(s,0,1,&pending);if(pending){o->event_pending=1;return EBUSY;}
   if(e){o->speech_error=1;return failed(o,e);}o->stage=26;}
  if(o->stage==26){int32_t count=0;e=ssx3_sound_speech_process_group_zero(&s->speech,&s->process->speech_schedule,&s->process->speech_banks,&ssx3_process_speech_selection_flag,&count);
   if(e){o->speech_error=1;return failed(o,e);}o->stage=27;}
  if(o->stage==27){s->speech.pending_actions[4]=1;s->finish_dj.blocked=1;o->stage=29;}
  if(o->stage==29){o->enabled_5e34=1;o->stage=9;}
  if(o->stage==30){
   if(o->course_5e38!=23){int32_t target=o->course_5e38;
    static const uint8_t group[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
    unsigned program=(uint32_t)target<22&&group[target]==1?1u:(uint32_t)target<22&&group[target]==2?2u:3u;
    int32_t value=s->music.playlist_enabled&&s->music.current_sequence?s->music.current_sequence->last_value:-1;
    if(value!=(int32_t)program+100){int done=0;e=event_music(s,program,12,1,&done);if(e)return o->event_pending?e:failed(o,e);if(!done)return EBUSY;}
   }
   int done=0;e=playlist(s,30,&done);if(e)return failed(o,e);if(!done)return EBUSY;o->stage=29;
  }
  if(o->stage==31){
   int32_t target=o->course_5e38;
   static const uint8_t group[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
   int selection=(uint32_t)target<22&&group[target]==2?2:3,done=0;
   e=event_music(s,4,selection,0,&done);if(e)return o->event_pending?e:failed(o,e);if(!done)return EBUSY;o->stage=29;
  }
  if(o->stage==29){o->enabled_5e34=1;o->stage=9;}

 }
music:
 if(kind==20&&o->stage==10){int done=0;e=ssx3_sound_gameplay_choose_song(s,&o->choice,&done);if(e)return failed(o,e);if(!done)return EBUSY;o->stage=11;}
 if(kind==20&&o->stage==11){int committed=0;e=ssx3_sound_script_music_schedule(s,10,3,1,&committed);if(committed||!e)o->stage=12;if(e)return failed(o,e);}
 if(kind==20&&o->stage==12){o->music_first=0;o->stage=21;goto event20_tail;}
 if(o->stage==9){e=release_manager(s,o);if(e)return failed(o,e);o->stage=o->kind=0;o->event_owner=NULL;*completed=1;return 0;}
 return EBUSY;
}
int ssx3_sound_gameplay_event_owned_continue(struct ssx3_native_sound_context *s,const void *caller,int32_t kind,
 int *admitted,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!admitted)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};*admitted=0;if(!s||!caller)return EINVAL;
 struct ssx3_sound_gameplay_events *o=&s->gameplay_events;
 if(o->event_owner==caller){*admitted=1;out->operation_error=o->error?o->error:o->callback_error;out->cleanup_error=o->event_cleanup_error;}
 if(!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(o->event_owner==caller){struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
  if(o->kind!=(unsigned)kind||(o->manager&&(!process||!process->gameplay||process->gameplay->players!=o->manager))){
   *admitted=1;out->operation_error=o->error?o->error:o->callback_error;out->cleanup_error=o->event_cleanup_error;return EBUSY;}}
 if(s->process&&s->process->callbacks&&ssx3_process_callbacks_is_actor(s->process->callbacks)&&(!o->event_owner||o->event_owner==caller))o->event_pending=0;
 int completed=0,executed=0,e=event_locked(s,caller,kind,admitted,&completed,&executed);
 if(o->event_owner==caller)*admitted=1;out->completed=completed;
 if(*admitted){out->operation_error=o->error?o->error:o->callback_error;out->cleanup_error=o->event_cleanup_error;
  out->pending=!completed&&o->event_pending&&!out->operation_error&&!out->cleanup_error;
  if(executed&&e&&!completed&&!out->pending&&!out->operation_error&&!out->cleanup_error){o->error=e;out->operation_error=e;}}
 return e;
}
int ssx3_sound_gameplay_event_continue(struct ssx3_native_sound_context *s,int32_t kind,struct ssx3_sound_cancel_outcome *out)
{int admitted=0;return ssx3_sound_gameplay_event_owned_continue(s,s,kind,&admitted,out);}

int ssx3_sound_gameplay_event(struct ssx3_native_sound_context *s,int32_t kind,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_gameplay_event_continue(s,kind,&out);
 *completed=out.completed;return e;
}

int ssx3_sound_gameplay_events_status(struct ssx3_native_sound_context *s,int *error)
{
 if(!s||!error||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 *error=s->gameplay_events.prepare_error?s->gameplay_events.prepare_error:s->gameplay_events.error?s->gameplay_events.error:s->gameplay_events.event_cleanup_error?s->gameplay_events.event_cleanup_error:s->gameplay_events.callback_error?s->gameplay_events.callback_error:s->scene18_latched_error;return 0;
}
static void events_child(struct ssx3_sound_cancel_outcome *parent,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!parent->operation_error)parent->operation_error=child->operation_error;
 if(child->cleanup_error&&!parent->cleanup_error)parent->cleanup_error=child->cleanup_error;
}
static int scene18_retire_failed_speech_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 struct ssx3_sound_gameplay_events *o=&s->gameplay_events;struct ssx3_native_sound_process *p=s->process;
 *out=o->speech_retire_out;s->scene18_speech_retired=1;if(!o->callback3_retire_phase)o->callback3_retire_phase=1;int e=0,pending_child=0;
 if(o->callback3_retire_phase==1){e=ssx3_speech_schedule_release_failed_borrow(&p->speech_schedule);if(e)goto pending;o->callback3_retire_phase=2;}
 if(o->callback3_retire_phase==2){int waiting=0;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_sound_speech_retire_voices_continue(&s->speech,&waiting,&child);events_child(&o->speech_retire_out,&child);
  if(!child.completed){pending_child=child.pending;goto pending;}o->callback3_retire_phase=3;}
 if(o->callback3_retire_phase==3){e=ssx3_speech_schedule_stop(&p->speech_schedule);if(e)goto pending;o->callback3_retire_phase=4;}
 if(o->callback3_retire_phase==4){ssx3_speech_events_reset(&p->speech_events);o->callback3_retire_phase=5;}
 if(o->callback3_retire_phase==5){e=ssx3_speech_banks_close(&p->speech_banks);if(e)goto pending;o->callback3_retire_phase=6;}
 if(o->callback3_retire_phase==6){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_speech_release_voices_continue(&s->speech,&child);
  events_child(&o->speech_retire_out,&child);if(!child.completed){pending_child=child.pending;goto pending;}o->callback3_retire_phase=7;}
 *out=o->speech_retire_out;out->completed=1;return out->cleanup_error;
pending:
 *out=o->speech_retire_out;out->pending=pending_child&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_sound_gameplay_events_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!s->process||!s->process->callbacks)return EINVAL;if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 struct ssx3_sound_gameplay_events *o=&s->gameplay_events;int e=0,pending_child=0;
 if(o->abort_stage)*out=o->abort_out;if(o->callback_active)return EBUSY;
 if(!o->abort_stage){o->abort_stage=1;o->abort_out.operation_error=o->prepare_error?o->prepare_error:o->error?o->error:o->callback_error;o->abort_out.cleanup_error=o->event_cleanup_error;}
 if(o->abort_stage==1){
  struct ssx3_sound_cancel_outcome cue={0};e=ssx3_sound_finish_cue_abort_continue(s,&o->cue,&cue);
  events_child(&o->abort_out,&cue);if(!cue.completed){pending_child=cue.pending;goto pending;}
  struct ssx3_speech_reset_receipt *receipts[2]={&o->event_reset,&o->callback_reset};
  for(unsigned i=0;i<2;i++){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_sound_speech_reset_voice_zero_owned_continue(&s->speech,receipts[i],1,&child);
   events_child(&o->abort_out,&child);if(!child.completed){pending_child=child.pending;goto pending;}}
  if(o->callback3_retire_phase&&o->callback3_retire_phase<7){struct ssx3_sound_cancel_outcome child={0};
   e=scene18_retire_failed_speech_continue(s,&child);events_child(&o->abort_out,&child);if(!child.completed){pending_child=child.pending;goto pending;}
  }
  o->abort_stage=2;
 }
 if(o->abort_stage==2){
  if(!s->scene18_speech_retired&&o->callback3_phase==7&&!o->callback_error){int32_t count=0;
   e=ssx3_sound_speech_process_scene18_group_zero(&s->speech,&s->process->speech_schedule,&s->process->speech_banks,&ssx3_process_speech_selection_flag,&count);
   if(e==EBUSY){int again=0,diagnostic=0;int x=ssx3_sound_speech_scene18_pending(&s->speech,&again,&diagnostic);
    if(x){e=x;goto pending;}if(again){pending_child=1;goto pending;}if(diagnostic)e=diagnostic;}
   if(e){if(!o->abort_out.operation_error)o->abort_out.operation_error=e;if(!o->callback_error)o->callback_error=e;
    if(!s->scene18_latched_error)s->scene18_latched_error=e;o->speech_error=1;}
   else o->callback3_phase=8;
  }
  o->abort_stage=3;
 }
 if(o->abort_stage==3){
  if(!s->scene18_speech_retired&&(o->speech_error||o->callback3_phase>=7)){
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_speech_abort_dispatch_continue(&s->speech,&s->process->speech_schedule,&child);
   events_child(&o->abort_out,&child);
   if(!child.completed){
    int again=0,diagnostic=0;int x=ssx3_sound_speech_scene18_pending(&s->speech,&again,&diagnostic);if(x){e=x;goto pending;}
    if(!diagnostic&&!(o->callback_error&&o->callback3_phase>=7)){pending_child=child.pending||again;goto pending;}
    if(diagnostic&&!o->abort_out.operation_error)o->abort_out.operation_error=diagnostic;
    child=(struct ssx3_sound_cancel_outcome){0};e=scene18_retire_failed_speech_continue(s,&child);
    events_child(&o->abort_out,&child);if(!child.completed){pending_child=child.pending;goto pending;}
   }
  }
  o->abort_stage=4;
 }
 if(o->abort_stage==4){
  if(o->music_owned){
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_countdown_music_one_owned_abort_continue(s,o,&child);
   events_child(&o->abort_out,&child);if(!child.completed){pending_child=child.pending;goto pending;}o->music_owned=0;
  }
  o->abort_stage=5;
 }
 if(o->abort_stage==5){if(o->prepare_loan){e=ssx3_native_sound_context_release_player(s);if(e)goto pending;o->prepare_loan=0;}o->abort_stage=6;}
 if(o->abort_stage==6){e=release_manager(s,o);if(e)goto pending;
  o->prepare_stage=0;o->prepare_error=0;memset(&o->prepare_choice,0,sizeof o->prepare_choice);
  o->callback3_phase=o->callback3_retire_phase=o->callback3_group_reserved=0;o->callback3_entry=NULL;o->callback3_language=0;
  o->stage=o->kind=o->startup_phase=o->event_pending=0;o->event_owner=NULL;o->error=o->callback_error=o->event_cleanup_error=0;o->speech_error=0;memset(&o->choice,0,sizeof o->choice);
  events_child(&o->abort_out,&o->speech_retire_out);o->speech_retire_out=(struct ssx3_sound_cancel_outcome){0};
  *out=o->abort_out;out->completed=1;o->abort_out=(struct ssx3_sound_cancel_outcome){0};o->abort_stage=0;return out->cleanup_error;
 }
 e=EINVAL;
pending:
 *out=o->abort_out;out->pending=pending_child&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_sound_gameplay_events_abort_owned_continue(struct ssx3_native_sound_context *s,const void *caller,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s||!caller)return EINVAL;
 if(s->gameplay_events.event_owner!=caller){out->completed=1;return 0;}
 return ssx3_sound_gameplay_events_abort_continue(s,out);
}
int ssx3_sound_gameplay_events_abort(struct ssx3_native_sound_context *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_gameplay_events_abort_continue(s,&out);
 *completed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_sound_gameplay_events_cancel_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!s->process||!s->process->callbacks)return EINVAL;if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 struct ssx3_sound_gameplay_events *o=&s->gameplay_events;int e=0,done=0;
 if(o->cancel_stage)*out=o->cancel_out;if(o->callback_active)return EBUSY;
 if(!o->cancel_stage){o->cancel_stage=1;o->cancel_out.operation_error=o->error?o->error:o->callback_error?o->callback_error:o->prepare_error;}
 if(o->cancel_stage<=3){
  e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)goto pending;
  if(s->inherited.clock.dispatch_depth){e=EBUSY;goto unlock;}
  if(o->cancel_stage==1){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_scene18_cancel_continue(s,&child);
   events_child(&o->cancel_out,&child);if(!child.completed)goto unlock;o->cancel_stage=2;}
  if(o->cancel_stage==2){e=ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,event_clock,s,&done);
   if(done){o->cancel_stage=3;if(e&&!o->cancel_out.cleanup_error)o->cancel_out.cleanup_error=e;}else goto unlock;}
  if(o->cancel_stage==3){done=0;e=ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,guard_clear_clock,s,&done);
   if(done){o->cancel_stage=4;if(e&&!o->cancel_out.cleanup_error)o->cancel_out.cleanup_error=e;}}
unlock:
  {int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(unlock&&!o->cancel_out.cleanup_error)o->cancel_out.cleanup_error=unlock;if(!e)e=unlock;}
  if(o->cancel_stage<4)goto pending;
 }
 if(o->cancel_stage==4){
  if(o->callback3_retire_phase&&o->callback3_retire_phase<7){struct ssx3_sound_cancel_outcome child={0};
   e=scene18_retire_failed_speech_continue(s,&child);events_child(&o->cancel_out,&child);if(!child.completed)goto pending;
  }else if(!s->scene18_speech_retired){int again=0,diagnostic=0;e=ssx3_sound_speech_scene18_pending(&s->speech,&again,&diagnostic);if(e)goto pending;
   if(diagnostic){if(!o->cancel_out.operation_error)o->cancel_out.operation_error=diagnostic;if(!o->callback_error)o->callback_error=diagnostic;
    struct ssx3_sound_cancel_outcome child={0};e=scene18_retire_failed_speech_continue(s,&child);events_child(&o->cancel_out,&child);if(!child.completed)goto pending;}}
  o->cancel_stage=5;
 }
 if(o->cancel_stage==5){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_gameplay_events_abort_continue(s,&child);
  events_child(&o->cancel_out,&child);if(!child.completed)goto pending;
  *out=o->cancel_out;out->completed=1;o->cancel_out=(struct ssx3_sound_cancel_outcome){0};o->cancel_stage=0;
  if(s->scene18_latched_error)s->scene18_error_reported=1;return out->cleanup_error;}
 e=EINVAL;
pending:
 *out=o->cancel_out;return e?e:EBUSY;
}
int ssx3_sound_gameplay_events_cancel(struct ssx3_native_sound_context *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_gameplay_events_cancel_continue(s,&out);
 *completed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}

int ssx3_sound_gameplay_transition_clock_cancel(struct ssx3_native_sound_context *s,int *done)
{
 if(!s||!done)return EINVAL;
 return ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,event_clock,s,done);
}
int ssx3_sound_gameplay_transition_announcement(struct ssx3_native_sound_context *s,int32_t sed,int *committed)
{
 if(!s||!committed)return EINVAL;*committed=0;
 int32_t payload[4]={4,sed,0,0},slot=-1;
 int e=ssx3_sound_clock_schedule(&s->inherited.clock,3000,event_clock,s,NULL,payload,&slot);
 if(slot>=0)*committed=1;return e;
}
