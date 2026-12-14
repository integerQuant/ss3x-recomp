#include "physics/sound/player_finish.h"
#include "audio/process/sound_process.h"
#include "audio/speech/speech.h"
#include "audio/music/voice.h"
#include "audio/process/sound_clock.h"
#include "physics/sound/player_jump.h"
#include "audio/gameplay/sound_player_special.h"
#include "audio/process/sound_event_owner.h"
#include "audio/world/group.h"
#include "audio/sequence/frontend_sequence.h"
#include "player/state/reset.h"
#include <limits.h>
#include "audio/speech/schedule.h"
#include "audio/world/sound_spatial.h"
#include "player/state/owner.h"
#include "gameplay/metrics/metrics.h"
#include "player/manager/manager.h"
#include "player/speech/speech_listener.h"
#include "player/speech/speech_identity.h"
#include "player/speech/speech_parameters.h"
#include "audio/speech/player_entity.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "gameplay/session/owner.h"
#include "gameplay/session/sound_view.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/process/process_callbacks.h"
#include "services/process/actor.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
static int context(struct ssx3_native_sound_context *s,struct ssx3_native_game_process_context **out)
{
 if(!s||!s->process||!s->process->callbacks||!s->settings.actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->process->published!=s||s->source_stopped||s->process->retiring)return EBUSY;
 *out=ssx3_native_game_process_current();return *out&&(*out)->frontend&&(*out)->frontend->services&&(*out)->gameplay&&(*out)->gameplay->players?0:ENODATA;
}
static int rank_mask(struct ssx3_native_game_process_context *g,struct ssx3_player *p,uint32_t *out)
{
 int present=0,e=ssx3_game_services_kind_access(g->frontend->services,0,&present);if(e)return e;
 int course=g->game_mode.selection.course;if(course<0||course>=23)return ERANGE;
 *out=ssx3_player_speech_ranking_mask(g->game_mode.selection.session,g->game_mode.selection.category,
  g->game_mode.map_catalog.course_id[course],p->course_rank_164,g->game_mode.ranks[0]);return 0;
}
/* 11A5F0: real listener, Player speech entity, 20B9 mapping and event. */
int ssx3_sound_finish_player_cue(struct ssx3_native_sound_context *s,struct ssx3_player *p)
{
 struct ssx3_native_game_process_context *g;int e=context(s,&g);if(e)return e;
 if(ssx3_native_float_equal(s->settings.values[4].requested,0.0f))return 0;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 e=ssx3_native_gameplay_sound_view(g->gameplay,&views,&state);if(e)return e;
 if(state&&*state!=0&&*state<10)return 0;
 int32_t listener=-1;e=ssx3_player_speech_listener(views,p->motion.position,g->player.script_listener_range,&listener);if(e||listener<0)return e;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(s->process->services,&characters,&data);if(e)return e;
 int32_t character=0,variant=0;e=ssx3_player_speech_identity(s->process->services,data,p,0,&character);if(e)return e;
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);if(!entity)return ENODATA;
 e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&s->speech,0,0x20b9,entity,character,0,NULL,0,&accepted);
 if(!e&&accepted){e=ssx3_player_speech_identity(s->process->services,data,p,0,&character);
  if(!e)e=ssx3_player_speech_identity(s->process->services,data,p,1,&variant);
  uint32_t rank=0;if(!e)e=rank_mask(g,p,&rank);
  if(!e){int present=0;e=ssx3_game_services_kind_access(s->process->services,0,&present);}
  if(!e){int event=g->game_mode.selection.event,session=g->game_mode.selection.session;
   int32_t result=rank==1?1:((event!=4&&event!=5&&session!=2&&(rank==2||rank==4))?4:2);
   struct ssx3_speech_request request={.event_id=UINT32_C(0x010020b9),.parameter_count=2};
   uint32_t mask=ssx3_player_speech_character_mask(character,variant);memcpy(&request.parameters[0],&mask,4);request.parameters[1]=result;
   int queued=0;e=ssx3_speech_schedule_enqueue(&s->process->speech_schedule,&request,&queued);}
 }
 int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);return e?e:unlock;
}
/* 11A8B0 resolves the source integer against the current real Manager. */
struct finish_clock_call {
 struct ssx3_native_sound_context *sound;
 struct ssx3_sound_clock_entry *entry;
 struct ssx3_sound_clock_callback_result result;
 int completed;
};
static void finish_clock_source(void *context_value)
{
 struct finish_clock_call *call=context_value;
 struct ssx3_native_sound_context *s=call->sound;struct ssx3_native_game_process_context *g=NULL;
 if(s->finish_deferred.cancel_stage){call->result=(struct ssx3_sound_clock_callback_result){.native_pending=1};return;}
 if(s->finish_deferred.error){call->result=(struct ssx3_sound_clock_callback_result){0};call->completed=1;return;}
 struct ssx3_player_manager *m=NULL;int borrowed=0,entered=0;int e=0;
 if(s->finish_deferred.active)e=EBUSY;else {s->finish_deferred.active=1;entered=1;}
 if(!e)e=context(s,&g);
 if(!e){m=g->gameplay->players;
  if(!m->constructed||m->player_count<=0||m->player_count>6)e=ENODATA;
  else if(m->sound_start_borrowers==UINT_MAX)e=EOVERFLOW;
  else {++m->sound_start_borrowers;borrowed=1;int32_t id=call->entry->payload[0];
   if(id<0||id>=m->player_count)id=0;struct ssx3_player *p=m->players[id];
   e=p?ssx3_sound_finish_player_cue(s,p):ENODATA;}
 }
 if(e&&!s->finish_deferred.error){s->finish_deferred.error=e;
  if(borrowed){s->finish_deferred.manager=m;borrowed=0;}}
 if(borrowed)--m->sound_start_borrowers;
 if(entered)s->finish_deferred.active=0;
 call->result=(struct ssx3_sound_clock_callback_result){.game_result=1};call->completed=1;
}
static struct ssx3_sound_clock_callback_result finish_clock(void *owner,struct ssx3_sound_clock_entry *entry)
{
 struct ssx3_native_sound_context *s=owner;
 if(!s||!s->process||!s->process->callbacks||!s->process->callbacks->actor||!s->settings.actor)
  return (struct ssx3_sound_clock_callback_result){.native_error=EINVAL};
 struct finish_clock_call call={.sound=s,.entry=entry};int native=0;
 if(!ssx3_native_audio_actor_call_source(s->settings.actor,s->process->callbacks->actor,finish_clock_source,&call,&native)){
  if(!call.completed&&native==EAGAIN)return (struct ssx3_sound_clock_callback_result){.native_pending=1};
  if(call.completed){if(!call.result.native_error)call.result.native_error=native?native:EIO;return call.result;}
  return (struct ssx3_sound_clock_callback_result){.native_error=native?native:EIO};
 }
 return call.result;
}
int ssx3_sound_finish_rank_speech_status(struct ssx3_native_sound_context *s,int *error)
{
 if(!s||!error||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 *error=s->finish_deferred.error;return 0;
}
int ssx3_sound_finish_rank_speech_cancel_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->finish_deferred.cancel_stage)*out=s->finish_deferred.cancel;else out->operation_error=s->finish_deferred.error;
 if(s->finish_deferred.active)return EBUSY;
 if(!s->finish_deferred.cancel_stage){s->finish_deferred.cancel_stage=1;s->finish_deferred.cancel.operation_error=s->finish_deferred.error;}
 if(s->finish_deferred.cancel_stage==1){int completed=0;
  int e=ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,finish_clock,s,&completed);
  if(!completed){*out=s->finish_deferred.cancel;return e?e:EBUSY;}
  if(e&&!s->finish_deferred.cancel.cleanup_error)s->finish_deferred.cancel.cleanup_error=e;
  s->finish_deferred.cancel_stage=2;
 }
 if(s->finish_deferred.manager){
  if(!s->finish_deferred.manager->sound_start_borrowers){*out=s->finish_deferred.cancel;return EINVAL;}
  --s->finish_deferred.manager->sound_start_borrowers;
 }
 *out=s->finish_deferred.cancel;out->completed=1;memset(&s->finish_deferred,0,sizeof s->finish_deferred);return out->cleanup_error;
}
int ssx3_sound_finish_rank_speech_cancel(struct ssx3_native_sound_context *s,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_finish_rank_speech_cancel_continue(s,&out);*done=(int)out.completed;
 return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_sound_finish_rank_speech(struct ssx3_native_sound_context *s,struct ssx3_player *p,int alternate)
{
 if(!p)return EINVAL;struct ssx3_native_game_process_context *g;int e=context(s,&g);if(e)return e;
 if(s->finish_deferred.cancel_stage)return EBUSY;
 if(s->finish_deferred.error)return s->finish_deferred.error;
 if(ssx3_native_float_equal(s->settings.values[3].requested,0.0f))return 0;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 e=ssx3_native_gameplay_sound_view(g->gameplay,&views,&state);if(e)return e;
 if(state&&*state!=0&&*state<10)return 0;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int32_t variant=0;int event,present=0;
 if(alternate){e=ssx3_game_services_player_state_borrow_marshaled(s->process->services,&characters,&data);if(e)return e;
  e=ssx3_player_speech_identity(s->process->services,data,p,1,&variant);if(e||variant)return e;}
 e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)return e;
 event=g->game_mode.selection.event;
 if(event==4||event==5){int32_t payload[4]={p->selection_index,0,0,0},slot=-1;
  return ssx3_sound_clock_schedule(&s->inherited.clock,1000,finish_clock,s,NULL,payload,&slot);}
 if(!alternate){
  e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)return e;
  if(event>=6&&event<=11)return 0;
  e=ssx3_game_services_player_state_borrow_marshaled(s->process->services,&characters,&data);if(e)return e;
  e=ssx3_player_speech_identity(s->process->services,data,p,1,&variant);if(e||variant)return e;
 }
 e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&s->speech,0,alternate?0x20c5:0x20c4,NULL,11,0,NULL,0,&accepted);
 if(!e&&accepted){struct ssx3_game_configuration *config=NULL;int native=0;
  if(!ssx3_game_services_configuration(s->process->services,&config,&native))e=native?native:EIO;
  if(!e&&!config)e=ENODATA;
  int32_t character=0;if(!e)e=ssx3_player_speech_identity(s->process->services,data,p,0,&character);
  uint32_t rank=0;if(!e)e=rank_mask(g,p,&rank);
  if(!e){unsigned language=(config->current.flags>>22)&7u;
   struct ssx3_speech_request request={.event_id=alternate?UINT32_C(0x010020c5):UINT32_C(0x010020c4),.parameter_count=3};
   request.parameters[0]=language==1?2:language==2?4:language==3?8:1;
   uint32_t mask=ssx3_player_speech_other_character_mask(character,variant);memcpy(&request.parameters[1],&mask,4);memcpy(&request.parameters[2],&rank,4);
   int queued=0;e=ssx3_speech_schedule_enqueue(&s->process->speech_schedule,&request,&queued);}
 }
 int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);return e?e:unlock;
}

/* 11A580 -> 1169D0/119140: operate on the real first Player and Sound owner. */
int ssx3_sound_finish_summary(struct ssx3_native_sound_context *s)
{
 struct ssx3_native_game_process_context *g;int e=context(s,&g);if(e)return e;
 int32_t current,round,elapsed;uint8_t fb,fa;
 e=ssx3_game_mode_hud_state(&g->game_mode,&current,&round,&fb,&elapsed,&fa);if(e)return e;
 int32_t previous;e=ssx3_game_mode_round_phases(&g->game_mode,&round,&previous);if(e)return e;
 if(current==1){s->finish_summary.active=s->finish_summary.perfect=0;
  s->finish_summary.stat120_total=s->finish_summary.stat10c_total=0;
  s->finish_summary.rank=s->finish_summary.course=-1;s->finish_summary.threshold=23;}
 struct ssx3_player_manager *m=g->gameplay->players;
 if(!m->constructed||m->player_count<=0||!m->players[0]||!m->players[0]->metrics)return ENODATA;
 struct ssx3_player *p=m->players[0];int present=0;
 e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)return e;
 int32_t course=g->game_mode.selection.course;if(course<0||course>=23)return ERANGE;
 int32_t course_id=g->game_mode.map_catalog.course_id[course];
 uint32_t wipeouts=((uint32_t)course_id<=4||g->game_mode.selection.category==0||g->game_mode.selection.category==5)?p->metrics->statistics.wipeout_secondary:0;
 uint8_t flag,dirty;e=ssx3_game_mode_script_gates(&g->game_mode,&flag,&dirty);if(e)return e;
 if(flag||round<=current){s->finish_summary.active=1;
  if(!p->score_disqualified_4e0&&current==3)s->finish_summary.perfect=1;
  s->finish_summary.rank=g->game_mode.ranks[0];
  e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)return e;
  s->finish_summary.course=course_id;
 }
 s->finish_summary.stat120_total+=wipeouts;s->finish_summary.stat10c_total+=p->metrics->statistics.source_10c;return 0;
}

static void finish_release(struct ssx3_native_sound_context *s)
{
 if(s->finish_operation.manager&&s->finish_operation.manager->sound_start_borrowers)--s->finish_operation.manager->sound_start_borrowers;
 memset(&s->finish_operation,0,sizeof s->finish_operation);
}
/* 10C3F0: source-ordered operations; a partially issued MIDI group remains
 * with the real Sound owner and is retired by its own abort operation. */
int ssx3_sound_player_finish_step(struct ssx3_native_sound_context *s,struct ssx3_player *p,
 const struct ssx3_player_reset_services *services,int *completed)
{
 if(!p||!services||!completed)return EINVAL;*completed=0;
 struct ssx3_native_game_process_context *g;int e=context(s,&g);if(e)return e;
 struct ssx3_player_manager *m=g->gameplay->players;
 if(services->module!=g->gameplay||services->players!=m||p->manager_owner!=m)return EINVAL;
 if(s->finish_operation.aborting)return EBUSY;
 if(s->finish_operation.error)return s->finish_operation.error;
 if(s->finish_operation.stage&&s->finish_operation.player!=p)return EBUSY;
 if(!s->finish_operation.stage){
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  e=ssx3_native_gameplay_sound_view(g->gameplay,&views,&state);if(e)return e;
  struct ssx3_player *selected=NULL;e=ssx3_sound_select_player(m,state?*state:15,p->local_human_index,&selected);if(e)return e;
  if(selected!=p){*completed=1;return 0;}
  if(m->sound_start_borrowers==UINT_MAX)return EOVERFLOW;
  ++m->sound_start_borrowers;s->finish_operation.manager=m;s->finish_operation.player=p;s->finish_operation.stage=1;
 }
 if(s->finish_operation.stage==1){
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;e=ssx3_native_gameplay_sound_view(g->gameplay,&views,&state);if(e)goto failed;
  int32_t profile=state&&*state!=0&&*state<10?0:p->local_human_index;if(profile<0||profile>=3){e=ERANGE;goto failed;}
  s->finish_operation.listener=(unsigned)profile;
  struct ssx3_world_audio_group_owner *groups=s->events.event_groups;
  int available=groups&&(unsigned)profile<groups->count&&!groups->active_kind&&!groups->groups[profile].midi_error;
  e=ssx3_sound_event_owner_group_play(&s->events,(unsigned)profile,2,0);
  if(available&&(groups->groups[profile].midi_phase||groups->groups[profile].midi_error))s->finish_operation.group_owned=1;
  if(e)goto failed;s->finish_operation.group_owned=0;s->finish_operation.stage=2;
 }
 if(s->finish_operation.stage==2){e=ssx3_sound_player_loop_end(s,p,services,0);if(e)goto failed;s->finish_operation.stage=3;}
 if(s->finish_operation.stage==3){e=ssx3_sound_player_loop_end(s,p,services,1);if(e)goto failed;s->finish_operation.stage=4;}
 if(s->finish_operation.stage==4){e=ssx3_sound_player_metric_special_end(s,p);if(e)goto failed;s->finish_operation.stage=5;}
 if(s->finish_operation.stage==5){
  int32_t current,round,elapsed;uint8_t fb,fa;int present=0;
  e=ssx3_game_mode_hud_state(&g->game_mode,&current,&round,&fb,&elapsed,&fa);if(e)goto failed;
  e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)goto failed;
  int32_t previous;e=ssx3_game_mode_round_phases(&g->game_mode,&round,&previous);if(e)goto failed;
  int special=(g->game_mode.selection.category==2||g->game_mode.selection.category==3)&&round>current;
  if(s->settings.output_mode==0||s->settings.output_mode==1||s->settings.output_mode==3){
   int wanted=special?36:10;
   if(s->music.playlist_enabled&&s->music.active_playlist!=(uint32_t)wanted){
    if(s->music.current_sequence){int native=0,done=0;int32_t result=0;
     int ok=ssx3_frontend_sequence_select_attempt(s->music.current_sequence,wanted,0,&result,&done,&native);
     if(done)s->music.active_playlist=(uint32_t)wanted;
     if(!ok){e=native?native:EIO;goto failed;}if(!done)return EBUSY;
    }else s->music.active_playlist=(uint32_t)wanted;
   }
   if(wanted==10&&(!s->music.playlist_enabled||!s->music.current_sequence||s->music.current_sequence->last_value==-1)){
    if(g->gameplay_sound_previous==1&&s->music.playlist_enabled&&s->music.current_sequence){int native=0,done=0;int32_t result=0;
     int ok=ssx3_frontend_sequence_select_attempt(s->music.current_sequence,8,0,&result,&done,&native);
     if(!ok){e=native?native:EIO;goto failed;}if(!done)return EBUSY;
    }
    s->music.playlist_enabled=0;
   }
   if(special){s->gameplay_events.enabled_5e34=0;s->countdown_music_enabled=0;}
  }
  s->finish_operation.stage=6;
 }
 if(s->finish_operation.stage==6){
  int present=0;e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)goto failed;
  if(!p->score_disqualified_4e0){
   e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)goto failed;
   int32_t course=g->game_mode.selection.course;if(course<0||course>=23){e=ERANGE;goto failed;}
   int32_t id=g->game_mode.map_catalog.course_id[course];int category=g->game_mode.selection.category;
   int alternate=(uint32_t)id<=4||category==0||category==5;
   if(g->game_mode.selection.session!=2&&!alternate){int32_t current,round,elapsed;uint8_t fb,fa;
    e=ssx3_game_mode_hud_state(&g->game_mode,&current,&round,&fb,&elapsed,&fa);if(e)goto failed;if(current>2)alternate=1;}
   if(g->game_mode.selection.session==2&&!alternate){
    if(m->human_count<0||m->human_count>2){e=ERANGE;goto failed;}
    int all_finished=1;
    for(int i=0;i<m->human_count;i++){
     if(!m->humans[i]){e=ENODATA;goto failed;}
     enum ssx3_numeric_order order=ssx3_native_original_compare_f32(m->humans[i]->contact_elapsed_4d0,0.0f);
     if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){all_finished=0;break;}
    }
    if(all_finished)alternate=1;
   }
   e=ssx3_sound_finish_rank_speech(s,p,alternate);if(e)goto failed;
  }
  s->finish_operation.stage=7;
 }
 if(s->finish_operation.stage==7){if(g->game_mode.selection.session==0){e=ssx3_sound_finish_summary(s);if(e)goto failed;}s->finish_operation.stage=8;}
 if(s->finish_operation.stage==8){finish_release(s);*completed=1;return 0;}
 return EINVAL;
failed:if(e!=EBUSY||(s->finish_operation.stage!=1&&s->finish_operation.stage!=5))s->finish_operation.error=e;return e;
}
int ssx3_sound_player_finish_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s)return EINVAL;
 if(!s->finish_operation.stage){out->completed=1;return 0;}
 if(!s->process||!s->process->callbacks||!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(!s->finish_operation.aborting){s->finish_operation.aborting=1;s->finish_operation.cancel.operation_error=s->finish_operation.error;}
 if(s->finish_operation.stage==1&&s->finish_operation.group_owned&&s->events.event_groups){
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_world_audio_group_abort_play_continue(s->events.event_groups,s->finish_operation.listener,&child);
  if(child.operation_error&&!s->finish_operation.cancel.operation_error)s->finish_operation.cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!s->finish_operation.cancel.cleanup_error)s->finish_operation.cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=s->finish_operation.cancel;return e?e:EBUSY;}
 }
 if(!s->finish_operation.manager||!s->finish_operation.manager->sound_start_borrowers){*out=s->finish_operation.cancel;return EINVAL;}
 *out=s->finish_operation.cancel;finish_release(s);out->completed=1;return out->cleanup_error;
}
int ssx3_sound_player_finish_abort(struct ssx3_native_sound_context *s)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_player_finish_abort_continue(s,&out);return out.completed&&out.operation_error?out.operation_error:e;}
