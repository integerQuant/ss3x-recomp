#include "audio/music/countdown_music.h"
#include "audio/sequence/frontend_sequence.h"
#include "audio/speech/speech.h"
#include "audio/process/sound_clock.h"
#include "audio/speech/selection.h"
#include "audio/speech/events.h"
#include "audio/speech/banks.h"

static unsigned sound28_delayed_count(struct ssx3_native_sound_context *s)
{
 unsigned count=0;
 for(unsigned i=0;i<48;i++){
  const struct ssx3_sound_clock_entry *v=&s->inherited.clock.entries[i];
  if(v->active&&v->target==s&&v->selector==1000)++count;
 }
 return count;
}
static int sound28_delayed_wait(struct player_speech_fixture *f,int expect_mapping)
{
 struct ssx3_native_sound_context *s=f->sound;double deadline=active_draw_time()+4.0;
 for(;;){
  int e=active_draw_pump(f);if(e)return e;
  e=atomic_load(&s->process->device.tick.error);if(e)return e;
  int outcome=0;e=ssx3_sound_finish_rank_speech_status(s,&outcome);if(e||outcome)return e?e:outcome;
  e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
  unsigned count=sound28_delayed_count(s);int mapping=0;
  for(unsigned i=0;i<10;i++)if(s->speech.timers[i].active&&s->speech.timers[i].event==0x20b9)mapping=1;
  e=ssx3_native_audio_actor_unlock(s->settings.actor);if(e)return e;
  if(!count)return mapping==expect_mapping?0:EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
static int sound28_delayed_arm(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;
 f->stage="Sound28 delayed actual event4 finish producer";
 int e=player_challenge_finish28_case(f,5,1,0);if(e)return e;
 e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
 unsigned count=sound28_delayed_count(s);
 e=ssx3_native_audio_actor_unlock(s->settings.actor);if(e)return e;
 if(count!=2){fprintf(stderr,"SOUND28_DELAYED_ARM_STOP timers=%u\n",count);return EIO;}
 return 0;
}
static int sound28_delayed_voice_failure(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;
 struct ssx3_speech_schedule *schedule=&s->process->speech_schedule;
 struct ssx3_speech_banks *banks=&s->process->speech_banks;
 struct ssx3_speech_play_request request={0};unsigned slot=16;int e=0,selected=0;
 for(unsigned i=0;i<16;i++)if(schedule->pending[i].active&&
    schedule->pending[i].request.event_id==UINT32_C(0x010020b9)){slot=i;break;}
 if(slot==16||!schedule->pending[slot].record)return ENODATA;
 const struct ssx3_speech_event_record *event=schedule->pending[slot].record;
 uint8_t enabled=0;
 for(size_t i=0;i<event->mapping_count&&i<8;i++){
  unsigned argument=event->mapping_arguments[i];
  if(argument<20&&(!argument||argument<=schedule->pending[slot].request.parameter_count))enabled|=(uint8_t)(0x80u>>i);
 }
 for(size_t choice=0;choice<event->choice_count&&!selected;choice++){
  int pass=0;e=ssx3_speech_schedule_choice_conditions(schedule,slot,choice,&pass);if(e)return e;if(!pass)continue;
  uint32_t mask=0;if(event->flags&8u){e=ssx3_speech_schedule_argument_mask(schedule,slot,&mask);if(e)return e;
   e=ssx3_speech_schedule_choice_matches_mask(schedule,slot,choice,mask,&pass);if(e)return e;if(!pass)continue;}
  struct ssx3_speech_candidates candidates;
  e=ssx3_speech_candidates_build(schedule,banks,slot,choice,0,enabled,0,&candidates,&pass);if(e)return e;if(!pass||!candidates.group_count)continue;
  e=ssx3_speech_candidates_choose(schedule,banks,slot,choice,0,0,schedule->bytes_per_second,&candidates,&pass);if(e)return e;if(!pass)continue;
  e=ssx3_speech_candidates_request(schedule,banks,slot,&candidates,0,&request);if(e)return e;
  if(!request.length||request.event_id!=UINT32_C(0x010020b9))continue;
  selected=1;
  fprintf(stderr,"SOUND28_DELAYED_VOICE_CHOICE event=20B9 choice=%zu bank=%d record=%u offset=%u length=%u\n",choice,request.bank_slot,request.record,request.offset,request.length);
 }
 if(!selected){fprintf(stderr,"SOUND28_DELAYED_ELIGIBILITY_STOP choices=%zu mask=%d result=%d banks=%zu\n",event->choice_count,
  schedule->pending[slot].request.parameters[0],schedule->pending[slot].request.parameters[1],banks->count);return ENODATA;}
 int32_t depth=s->inherited.context.depth;
 while(s->inherited.context.depth<3){e=ssx3_sound_context_push(&s->inherited.context);if(e)return e;}
 f->stage="Sound28 delayed decoded 20B9 choice real voice capacity failure";
 int32_t track=-1;e=ssx3_sound_speech_play_initial(&s->speech,&request,&track);
 if(e!=EINVAL||!s->speech.play_in_progress){fprintf(stderr,"SOUND28_DELAYED_VOICE_STOP error=%d track=%d playing=%u\n",e,track,s->speech.play_in_progress);return EIO;}
 size_t loans=0;e=ssx3_speech_player_entity_outstanding(f->game.players->humans[0]->speech_entity,&loans);if(e)return e;
 if(loans<2)return EIO;
 while(s->inherited.context.depth>depth){e=ssx3_sound_context_pop(&s->inherited.context);if(e)return e;}
 int cleared=0;e=ssx3_sound_speech_clear_mapping(&s->speech,0,0x20b9,&cleared);if(e!=EBUSY||cleared)return EIO;
 e=ssx3_speech_player_entity_outstanding(f->game.players->humans[0]->speech_entity,&loans);if(e||loans<2)return e?e:EIO;
 struct ssx3_game_configuration *config=NULL;int native=0;
 if(!ssx3_game_services_configuration(s->process->services,&config,&native)||!config)return native?native:ENODATA;
 uint32_t flags=config->current.flags;unsigned language=(flags>>22)&7u;
 config->current.flags=(flags&~(7u<<22))|((language==1?0u:1u)<<22);
 f->stage="Sound28 delayed actual failed-voice retirement and language reload";
 double deadline=active_draw_time()+5.0;
 do{e=ssx3_native_sound_context_reload_language(s);if(e!=EBUSY&&e!=EAGAIN)break;
  e=active_draw_pump(f);if(e)break;if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
 }while(1);
 config->current.flags=flags;if(e)return e;
 do{e=ssx3_native_sound_context_reload_language(s);if(e!=EBUSY&&e!=EAGAIN)break;
  e=active_draw_pump(f);if(e)break;if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
 }while(1);
 if(e)return e;
 cleared=0;e=ssx3_sound_speech_clear_mapping(&s->speech,0,0x20b9,&cleared);if(e||!cleared)return e?e:EBUSY;
 e=ssx3_speech_player_entity_outstanding(f->game.players->humans[0]->speech_entity,&loans);if(e)return e;
 if(loans||schedule->reading||s->speech.play_in_progress||s->speech.update_in_progress)return EIO;
 fprintf(stderr,"SOUND28_DELAYED_VOICE_PASS decoded20B9_choice_real_voice_partial_error_entity_loan_actual_language_reload_reuse\n");return 0;
}
static int sound28_delayed_music(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_game_services_owner *provider=s->process->services;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_character_selection selections[6];
 for(unsigned i=0;i<6;i++){unsigned k=f->inputs.characters->active_selections[i];if(k>=6)return ERANGE;selections[i]=f->inputs.service_data->current_selections[k];}
 int native=0,accepted=0,e=0,done=0;int32_t depth=s->inherited.context.depth;unsigned loans=m->sound_start_borrowers;
 if(!ssx3_game_services_mode_session(provider,1,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_category(provider,3,&accepted,&native)||!accepted)return native?native:ENODATA;
 if(!ssx3_game_services_mode_event(provider,2,&accepted,&native)||!accepted)return native?native:ENODATA;
 if(!ssx3_game_services_mode_course(provider,8,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_variant(provider,0,&accepted,&native)||!accepted)return native?native:ENODATA;
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native))return native?native:EIO;
 e=ssx3_game_mode_select_handler0(mode,2,m,provider,f->inputs.characters,f->inputs.service_data);if(e)goto out;
 f->stage="Sound28 actual music-load capacity failure and retained loans";
 while(s->inherited.context.depth<3){e=ssx3_sound_context_push(&s->inherited.context);if(e)goto out;}
 e=ssx3_sound_gameplay_start_music(s,12,&done);
 if(e!=EINVAL||done||!s->countdown_one.stage||m->sound_start_borrowers!=loans+1u){
  fprintf(stderr,"SOUND28_DELAYED_MUSIC_STOP error=%d stage=%u done=%d loans=%u/%u mode=%d list=%016llx\n",e,s->countdown_one.stage,done,m->sound_start_borrowers,loans,s->settings.output_mode,(unsigned long long)s->playlist_current);e=EIO;goto out;}
 struct ssx3_game_random after_choice=*s->process->random;int32_t chosen=s->music.current_song;
 done=0;e=ssx3_sound_countdown_music_one_abort(s,&done);
 if(!done||s->countdown_one.stage||m->sound_start_borrowers!=loans||memcmp(&after_choice,s->process->random,sizeof after_choice)){if(!e)e=EIO;goto out;}
 while(s->inherited.context.depth>depth){e=ssx3_sound_context_pop(&s->inherited.context);if(e)goto out;}
 f->stage="Sound28 actual music owner reentry and sequence publication";
 double deadline=active_draw_time()+8.0;
 do{done=0;e=ssx3_sound_gameplay_load_current_music(s,12,&done);
  if(e&&e!=EBUSY&&e!=EAGAIN)goto out;if(done)break;
  e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }while(!done);
 if(!s->music.current_sequence||!s->music.playlist_enabled||s->music.current_song!=chosen){e=EIO;goto out;}
 do{int ready=0;
  if(!ssx3_frontend_sequence_start(s->music.current_sequence,&ready,&native)){e=native?native:EIO;goto out;}
  if(ready)break;
  e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }while(1);
 int32_t current=0,round=0,elapsed=0;uint8_t fb=0,fa=0;
 e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)goto out;
 uint32_t expected=round>current?36u:10u;
 f->stage="Sound28 actual finish selection10 on published music sequence";
 struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)goto out;
 done=0;e=ssx3_sound_player_finish_step(s,m->humans[0],&reset,&done);
 if(e||!done||s->music.active_playlist!=expected){if(!e)e=EIO;goto out;}
 fprintf(stderr,"SOUND28_DELAYED_MUSIC_PASS actual_partial_load_error_abort_Manager_loan_preserved_choice_reuse_finish_selection%u\n",expected);
out:
 if(s->finish_operation.stage){int x=ssx3_sound_player_finish_abort(s);if(!e)e=x;}
 if(s->countdown_one.stage){int consumed=0;int x=ssx3_sound_countdown_music_one_abort(s,&consumed);if(!e)e=x;}
 while(s->inherited.context.depth>depth){int x=ssx3_sound_context_pop(&s->inherited.context);if(x){if(!e)e=x;break;}}
 {double stop_deadline=active_draw_time()+5.0;
  while(!ssx3_native_game_audio_stop_music(&s->game_audio,&native)){
   if(native!=EBUSY&&native!=EAGAIN){if(!e)e=native?native:EIO;break;}
   int x=active_draw_pump(f);if(x){if(!e)e=x;break;}
   if(active_draw_time()>stop_deadline){if(!e)e=ETIMEDOUT;break;}
  }
 }
 if(!ssx3_game_services_mode_session(provider,saved.session,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_category(provider,saved.category,&accepted,&native)&&!e)e=native?native:EIO;
 for(unsigned i=0;i<6;i++){int x=color27_selection(provider,i,selections[i].character,selections[i].variant);if(!e)e=x;}
 if(!ssx3_game_services_mode_event(provider,saved.event,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_course(provider,saved.course,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_variant(provider,saved.variant,&accepted,&native)&&!e)e=native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native)&&!e)e=native?native:EIO;
 return e;
}
static int player_sound28_delayed_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_game_services_owner *provider=s->process->services;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_character_selection selections[6];
 for(unsigned i=0;i<6;i++){unsigned k=f->inputs.characters->active_selections[i];if(k>=6)return ERANGE;selections[i]=f->inputs.service_data->current_selections[k];}
 int native=0,accepted=0;
 if(!ssx3_game_services_mode_session(provider,1,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_category(provider,5,&accepted,&native)||!accepted)return native?native:ENODATA;
 if(!ssx3_game_services_mode_event(provider,4,&accepted,&native)||!accepted)return native?native:ENODATA;
 if(!ssx3_game_services_mode_course(provider,5,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_variant(provider,0,&accepted,&native)||!accepted)return native?native:ENODATA;
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native))return native?native:EIO;
 int e=sound28_delayed_arm(f),done=0,retired=0;if(e)return e;
 f->stage="Sound28 delayed original cancellation before actual clock deadline";
 e=ssx3_sound_finish_rank_speech_cancel(s,&done);if(e||!done)return e?e:EBUSY;
 e=sound28_delayed_wait(f,0);if(e)return e;
 f->stage="Sound28 delayed actual camera reset before callback admission";
 for(unsigned i=0;i<2;i++){
  e=ssx3_game_view_controller_reset(f->game.views->controllers[i],m->tick);if(!e)e=ssx3_game_view_update(f->game.views->owned_views[i]);if(e)return e;
 }
 int32_t listener=-1;e=ssx3_player_speech_listener(f->game.views,m->humans[1]->motion.position,f->game.process->player.script_listener_range,&listener);
 if(e||listener<0)return e?e:ENODATA;
 f->stage="Sound28 delayed actual retiring entity callback error and retained loan";
 e=ssx3_speech_player_entity_begin_retire(m->humans[1]->speech_entity);if(e)return e;
 e=ssx3_sound_finish_rank_speech(s,m->humans[1],0);if(e)return e;
 e=sound28_delayed_wait(f,0);
 if(e!=EBUSY||m->sound_start_borrowers!=1||ssx3_player_reset(m->humans[1],&f->reset)!=EBUSY||ssx3_native_gameplay_close_views(&f->game)!=EBUSY){
  fprintf(stderr,"SOUND28_DELAYED_ERROR_STOP error=%d cached=%d loans=%u listener=%d\n",e,s->finish_deferred.error,m->sound_start_borrowers,listener);return EIO;}
 if(ssx3_sound_finish_rank_speech(s,m->humans[1],0)!=EBUSY)return EIO;
 done=0;e=ssx3_sound_finish_rank_speech_cancel(s,&done);
 if(e!=EBUSY||!done||m->sound_start_borrowers||atomic_load(&s->process->device.tick.error))return EIO;
 int outcome=0;e=ssx3_sound_finish_rank_speech_status(s,&outcome);if(e||outcome)return e?e:outcome;
 fprintf(stderr,"SOUND28_DELAYED_ERROR_PASS actual_entity_retirement_EBUSY_Source_outcome_Manager_view_Player_loans_cancel_join_no_tick_poison\n");
 e=ssx3_sound_finish_rank_speech(s,m->humans[1],0);if(e)return e;
 f->stage="Sound28 delayed real Human1 retirement and current-roster fallback";
 e=finish28_retire_second_human(f,&retired);if(e)return e;
 if(!retired||m->human_count!=1||m->player_count!=1)return EIO;
 e=ssx3_game_view_controller_reset(f->game.views->controllers[0],m->tick);if(!e)e=ssx3_game_view_update(f->game.views->owned_views[0]);if(e)return e;
 f->stage="Sound28 delayed real periodic timer and synchronous game actor call";
 e=sound28_delayed_wait(f,1);if(e)return e;
 struct ssx3_player *p=m->humans[0];int mapping=0,queued=0;int32_t character=0,variant=0;
 e=ssx3_player_speech_identity(s->process->services,f->inputs.service_data,p,0,&character);if(e)return e;
 e=ssx3_player_speech_identity(s->process->services,f->inputs.service_data,p,1,&variant);if(e)return e;
 uint32_t mask=ssx3_player_speech_character_mask(character,variant);
 for(unsigned i=0;i<10;i++)if(s->speech.timers[i].active&&s->speech.timers[i].event==0x20b9&&s->speech.timers[i].entity==p->speech_entity)mapping=1;
 for(unsigned i=0;i<16;i++){
  struct ssx3_speech_pending_event *v=&s->process->speech_schedule.pending[i];uint32_t actual=0;memcpy(&actual,&v->request.parameters[0],4);
  if(v->active&&v->request.event_id==UINT32_C(0x010020b9)&&v->request.parameter_count==2&&actual==mask)++queued;
 }
 if(!mapping||queued!=1||m->sound_start_borrowers){fprintf(stderr,"SOUND28_DELAYED_STOP mapping=%d queued=%d loans=%u\n",mapping,queued,m->sound_start_borrowers);return EIO;}
 fprintf(stderr,"SOUND28_DELAYED_TIMER_PASS original_event4_finish1000_clock_callback_current_roster_fallback_20B9_mapping_single_queue\n");
 e=sound28_delayed_voice_failure(f);if(e)return e;
 e=ssx3_sound_finish_rank_speech(s,m->humans[0],0);if(e)return e;
 e=sound28_delayed_wait(f,1);if(e)return e;
 int cleared=0;e=ssx3_sound_speech_clear_mapping(&s->speech,0,0x20b9,&cleared);if(e||!cleared)return e?e:EBUSY;
 fprintf(stderr,"SOUND28_DELAYED_REUSE_PASS actual_fresh_voice_owner_natural_timer_mapping_reentry\n");
 e=sound28_delayed_music(f);if(e)return e;
 done=0;e=ssx3_sound_finish_rank_speech_cancel(s,&done);if(e||!done)return e?e:EBUSY;
 if(!ssx3_game_services_mode_session(provider,saved.session,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_category(provider,saved.category,&accepted,&native))return native?native:EIO;
 for(unsigned i=0;i<6;i++){e=color27_selection(provider,i,selections[i].character,selections[i].variant);if(e)return e;}
 if(!ssx3_game_services_mode_event(provider,saved.event,&accepted,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_course(provider,saved.course,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_variant(provider,saved.variant,&accepted,&native))return native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native))return native?native:EIO;
 fprintf(stderr,"SOUND28_DELAYED_PASS natural_timer_Source_handoff_cancel_current_roster_partial_voice_music_errors_loans_reuse\n");return 0;
}
