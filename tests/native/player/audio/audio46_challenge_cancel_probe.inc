#include "audio/gameplay/sound_scene_consumers.h"
#include "audio/gameplay/sound_player_special.h"
#include "audio/music/countdown_music.h"
#include "audio/gameplay/sound_player_stop.h"
#include "audio/streams/sound_streams.h"
#include "audio/streams/stream_registry.h"
#include "audio/speech/selection.h"
#include "audio/speech/events.h"

static int audio46_pending_first_complete,audio46_pending_local_error;

static int audio46_cancel_pump(struct player_speech_fixture *f)
{
 int e=active_draw_pump(f);if(e)return e;struct timespec pause={.tv_nsec=1000000};return nanosleep(&pause,NULL)?errno:0;
}
static int audio46_cancel_timers(struct ssx3_native_sound_context *s,unsigned *speech,unsigned *music,unsigned *retry)
{
 *speech=*music=*retry=0;int e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 for(unsigned i=0;i<48;i++){const struct ssx3_sound_clock_entry *q=&s->inherited.clock.entries[i];
  if(ssx3_sound_gameplay_scene18_timer(s,q))++*speech;
  if(ssx3_sound_script_music_scene18_timer(s,q))++*music;
  if(ssx3_sound_scene18_retry_timer(s,q))++*retry;
 }
 return ssx3_native_audio_actor_unlock(s->inherited.clock.actor);
}
static int audio46_cancel_peak(struct player_speech_fixture *f)
{
 double deadline=active_draw_time()+20.0;int e=0,done=0;
 while(!done){e=ssx3_sound_gameplay_load_peak(f->sound,1,&done);if(e&&e!=EBUSY)return e;
  if(!done){e=audio46_cancel_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}}
 return f->sound->music.current_sequence&&f->sound->music.current_sequence->last_value==1?0:ENODATA;
}
static int audio46_cancel_entry(struct player_speech_fixture *f,int retry,unsigned *frames)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_player_manager *m=g->players;struct ssx3_native_sound_context *s=f->sound;
 double deadline=active_draw_time()+45.0;uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);int entered=0;
 for(;;){unsigned speech=0,music=0,retries=0;int e=audio46_cancel_timers(s,&speech,&music,&retries);if(e)return e;
  struct ssx3_player *selected=NULL;struct ssx3_sound_spatial_value q={0};e=audio46_scene18_selected(f,&selected,&q);if(e)return e;
  if(!entered&&q.first[0]==0&&q.second[0]==18&&s->gameplay_marker_5e4c==18){entered=1;
   fprintf(stderr,"AUDIO46_SCENE18_AUDIO_TAIL challenge_cancel=1 retry=%d manager_frames=%u selected_local=%d kind=%d value=%d real_audio_callbacks\n",retry,*frames,selected->local_human_index,q.first[0],q.second[0]);fflush(stderr);}
  if((retry&&retries)||(!retry&&speech&&music))return 0;
  e=audio46_cancel_pump(f);if(e)return e;uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
  if(now!=tick){tick=now;
   if(!entered){if(!g->process->frontend->actions||!g->process->frontend->actions->input)return ENODATA;
    if(!ssx3_native_process_input_consume(g->process->frontend->actions->input)){if(active_draw_time()>deadline)return ETIMEDOUT;continue;}
    e=audio46_countdown_wscript(f,deadline);if(e)return e;int done=0;
    do{e=ssx3_player_manager_frame(m,&done);if(e==EBUSY&&!m->frame.error&&!done)e=audio46_cancel_pump(f);else break;}while(!done&&active_draw_time()<deadline);
    if(e||!done)return e?e:ETIMEDOUT;++*frames;
    if(m->state!=5||g->state_service.current!=4)return ENODATA;
    if(*frames%30u==0){struct ssx3_player *p=m->humans[0];if(!p||!p->metrics)return ENODATA;
     fprintf(stderr,"AUDIO46_CUE104_PROGRESS frames=%u intensity=%g reserve=%g mode=%d submode=%d score=%g height=%g vertical=%g\n",*frames,(double)p->effect_intensity_35c,(double)p->effect_scalar_364,p->physics.mode,p->physics.submode,(double)p->metrics->trick.score,(double)p->motion.position[2],(double)p->velocity[2]);fflush(stderr);}
   }
   if(!entered){do{e=ssx3_native_sound_context_update_initial(s);if(e==EBUSY&&s->source_update_active)e=audio46_cancel_pump(f);else break;}while(s->source_update_active&&active_draw_time()<deadline);if(e||s->source_update_active)return e?e:ETIMEDOUT;}
  }
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
static int audio46_pending_abort(struct player_speech_fixture *f,struct ssx3_wscript_process *script,int32_t id)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_native_sound_process *a=s->process;
 struct ssx3_speech_schedule *q=&a->speech_schedule;struct ssx3_speech_banks *banks=&a->speech_banks;
 struct ssx3_player *p=f->game.players->humans[0];struct ssx3_speech_play_request request={0};
 int e=0,first=0,chosen=0,producer=0,failed=0,observed=0,locked=0;
 int32_t depth=0;double deadline=active_draw_time()+20.0;
 e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;locked=1;depth=s->inherited.context.depth;
 if(!p||!p->view_icon_class||!p->animation_events_enabled||!f->game.replay||!s->settings.values[10].requested||s->player_special.count){e=ENODATA;goto done;}
 enum ssx3_numeric_order contact=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if(contact!=SSX3_NUM_LESS&&contact!=SSX3_NUM_UNORDERED){e=ENODATA;goto done;}
 int32_t replay=f->game.replay->state;if(replay!=0&&replay<10){e=ENODATA;goto done;}
 struct ssx3_player *selected=NULL;e=ssx3_sound_select_player(f->game.players,replay,-1,&selected);if(e||selected!=p){if(!e)e=ENODATA;goto done;}
 for(unsigned i=0;i<10;i++)if(s->speech.timers[i].active&&s->speech.timers[i].event==0x20a8){fprintf(stderr,"AUDIO46_PENDING_PRECHECK busy=speech_mapping slot=%u voice=%d remaining=%d\n",i,s->speech.timers[i].voice,s->speech.timers[i].remaining);e=EBUSY;goto done;}
 for(unsigned i=0;i<16;i++)if(q->pending[i].active&&q->pending[i].request.event_id==UINT32_C(0x010020a8)){fprintf(stderr,"AUDIO46_PENDING_PRECHECK busy=speech_queue slot=%u category=%u\n",i,q->pending[i].category);e=EBUSY;goto done;}
 for(unsigned i=0;i<48;i++){const struct ssx3_sound_clock_entry *entry=&s->inherited.clock.entries[i];
  if(entry->active&&entry->target==s&&(entry->callback==ssx3_sound_player_delayed_cue||entry->callback==ssx3_sound_player_clock_callback)){fprintf(stderr,"AUDIO46_PENDING_PRECHECK busy=producer_clock slot=%u selector=%d remaining=%d pending=%u kind=%s\n",i,entry->selector,entry->remaining,entry->callback_pending,entry->callback==ssx3_sound_player_delayed_cue?"cue":"player");e=EBUSY;goto done;}}
 struct ssx3_audio_stream_query_result before={0};e=ssx3_sound_streams_query(&s->streams,0,&before);if(e){fprintf(stderr,"AUDIO46_PENDING_PRECHECK busy=speech_query error=%d\n",e);goto done;}if(before.active_tracks){fprintf(stderr,"AUDIO46_PENDING_PRECHECK busy=speech_stream tracks=%u first=%u buffered_ms=%u\n",before.active_tracks,before.first_track_handle,before.buffered_ms);e=EBUSY;goto done;}
 producer=1;e=ssx3_sound_player_metric_unlocked(s,p);if(e)goto done;
 unsigned slot=16;for(unsigned i=0;i<16;i++)if(q->pending[i].active&&q->pending[i].request.event_id==UINT32_C(0x010020a8)){slot=i;break;}
 if(slot==16||!q->pending[slot].record){e=ENODATA;goto done;}
 const struct ssx3_speech_event_record *event=q->pending[slot].record;uint8_t enabled=0;
 for(size_t i=0;i<event->mapping_count&&i<8;i++){unsigned argument=event->mapping_arguments[i];if(argument<20&&(!argument||argument<=q->pending[slot].request.parameter_count))enabled|=(uint8_t)(0x80u>>i);}
 for(size_t choice=0;choice<event->choice_count&&!chosen;choice++){
  int pass=0;e=ssx3_speech_schedule_choice_conditions(q,slot,choice,&pass);if(e)goto done;if(!pass)continue;
  uint32_t mask=0;if(event->flags&8u){e=ssx3_speech_schedule_argument_mask(q,slot,&mask);if(e)goto done;
   e=ssx3_speech_schedule_choice_matches_mask(q,slot,choice,mask,&pass);if(e)goto done;if(!pass)continue;}
  struct ssx3_speech_candidates candidates;e=ssx3_speech_candidates_build(q,banks,slot,choice,0,enabled,0,&candidates,&pass);if(e)goto done;if(!pass||!candidates.group_count)continue;
  e=ssx3_speech_candidates_choose(q,banks,slot,choice,0,0,q->bytes_per_second,&candidates,&pass);if(e)goto done;if(!pass)continue;
  e=ssx3_speech_candidates_request(q,banks,slot,&candidates,0,&request);if(e)goto done;
  if(request.length&&request.event_id==UINT32_C(0x010020a8))chosen=1;
 }
 if(!chosen){e=ENODATA;goto done;}
 while(s->inherited.context.depth<3){e=ssx3_sound_context_push(&s->inherited.context);if(e)goto done;}
 {int32_t track=-1;e=ssx3_sound_speech_play_initial(&s->speech,&request,&track);
  int pending=0,diagnostic=0;int query=ssx3_sound_speech_scene18_pending(&s->speech,&pending,&diagnostic);if(diagnostic)failed=1;
  if(query){if(!e)e=query;goto done;}
  if(e!=EINVAL||!s->speech.play_in_progress||diagnostic!=EINVAL||pending){if(!e)e=EIO;goto done;}e=0;
  struct ssx3_audio_stream_query_result qstate={0};e=ssx3_sound_streams_query(&s->streams,0,&qstate);
  if(e||qstate.active_tracks!=1||(int32_t)qstate.first_track_handle<0){if(!e)e=EIO;goto done;}
  fprintf(stderr,"AUDIO46_PENDING_FAILED_TRACK event=20A8 track=%u active=%u diagnostic=%d\n",qstate.first_track_handle,qstate.active_tracks,diagnostic);}
 while(s->inherited.context.depth>depth){e=ssx3_sound_context_pop(&s->inherited.context);if(e)goto done;}
 e=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(e)return e;locked=0;
 while(!observed){
  e=audio46_cancel_pump(f);if(e)goto done;
  e=atomic_load(&a->device.tick.error);if(e)goto done;
  int phase=0,pending_clock=0;e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)goto done;
  phase=s->gameplay_events.callback3_phase;
  for(unsigned i=0;i<48;i++){const struct ssx3_sound_clock_entry *entry=&s->inherited.clock.entries[i];
   if(ssx3_sound_gameplay_scene18_timer(s,entry)&&entry->callback_pending&&s->inherited.clock.resume_pending)pending_clock=1;}
  e=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(e)goto done;
  if(phase==1&&pending_clock){unsigned loans=f->game.players->sound_start_borrowers;uint8_t flag=s->challenge_music_flag;
   e=ssx3_sound_challenge_begin(s,script,id);
   if(e!=EBUSY||s->challenge_sound.stage!=12||s->challenge_sound.error||f->game.players->sound_start_borrowers!=loans+1u||s->challenge_music_flag!=flag){if(!e||e==EBUSY)e=EIO;goto done;}
   int done=0;e=ssx3_sound_challenge_abort(s,script,&done);if(e||!done){if(!e)e=EBUSY;goto done;}
   if(s->challenge_sound.stage||s->challenge_music_flag!=flag||f->game.players->sound_start_borrowers!=loans){e=EIO;goto done;}
   observed=1;
  }
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
 }
 fprintf(stderr,"AUDIO46_CHALLENGE_STAGE12_ABORT real_20A8_voice_capacity_failure callback_phase=1 loans_restored=1\n");
done:
 first=e;
 if(locked){
  while(s->inherited.context.depth>depth){int x=ssx3_sound_context_pop(&s->inherited.context);if(x){if(!first)first=x;break;}}
  int x=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(x)return first?first:x;locked=0;
 }
 if(s->challenge_sound.stage){int done=0,x=ssx3_sound_challenge_abort(s,script,&done);if((x||!done)&&!first)first=x?x:EBUSY;
  if(!done)return first;}
 if(failed){int consumed=0,retire_error=0;deadline=active_draw_time()+30.0;
  do{retire_error=ssx3_native_sound_context_retire_gameplay(s,&consumed);if(consumed)break;
   if(retire_error!=EBUSY&&retire_error!=EAGAIN&&retire_error!=EINVAL)break;
   int x=audio46_cancel_pump(f);if(x){retire_error=x;break;}if(active_draw_time()>deadline){retire_error=ETIMEDOUT;break;}
  }while(1);
  if(!consumed||retire_error!=EINVAL||!s->scene18_speech_retired||s->gameplay_events.callback3_phase||s->gameplay_queries){
   if(!first)first=retire_error?retire_error:EIO;
  }else{audio46_pending_local_error=retire_error;fprintf(stderr,"AUDIO46_PENDING_FAILED_OWNER_RETIRED error=%d consumed=%d speech_retired=1\n",retire_error,consumed);}
 }else if(producer){int completed=0,x=ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,ssx3_sound_player_delayed_cue,s,&completed);
  if((x||!completed)&&!first)first=x?x:EBUSY;
  completed=0;x=ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,ssx3_sound_player_clock_callback,s,&completed);
  if((x||!completed)&&!first)first=x?x:EBUSY;
  x=ssx3_sound_speech_abort_dispatch(&s->speech,q);if(x&&!first)first=x;
  if(!x){for(unsigned i=0;i<16;i++)if(q->pending[i].active&&q->pending[i].request.event_id==UINT32_C(0x010020a8)){
    x=ssx3_speech_schedule_finish(q,i);if(x&&!first)first=x;}
   int mapped=0;for(unsigned i=0;i<10;i++)if(s->speech.timers[i].active&&s->speech.timers[i].voice==0&&s->speech.timers[i].event==0x20a8)mapped=1;
   if(mapped){completed=0;x=ssx3_sound_speech_clear_mapping(&s->speech,0,0x20a8,&completed);if((x||!completed)&&!first)first=x?x:EBUSY;}}
 }
 if(!first){int x=atomic_load(&a->device.tick.error);if(!x)x=atomic_load(&a->callbacks->error);if(x)first=x;}
 if(first)fprintf(stderr,"AUDIO46_PENDING_ABORT_STOP error=%d observed=%d failed=%d producer=%d phase=%u speech_retired=%u gameplay_retire=%u\n",first,observed,failed,producer,s->gameplay_events.callback3_phase,s->scene18_speech_retired,s->gameplay_retire.stage);
 return first;
}
static int audio46_cancel_wait_speech(struct player_speech_fixture *f,int wanted,struct ssx3_wscript_process *script,int32_t descriptor,int *abort_seen)
{
 struct ssx3_native_sound_context *s=f->sound;double deadline=active_draw_time()+15.0;uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);
 for(;;){
  if(wanted&&script&&abort_seen&&!*abort_seen&&!s->challenge_sound.stage&&
     (s->gameplay_events.callback3_phase||s->scene18.stage)){
   unsigned loans=f->game.players->sound_start_borrowers;uint8_t flag=s->challenge_music_flag;
   int e=ssx3_sound_challenge_begin(s,script,descriptor);
   if(e==EBUSY&&s->challenge_sound.stage==12&&!s->challenge_sound.error){int done=0;
    e=ssx3_sound_challenge_abort(s,script,&done);if(e||!done)return e?e:EBUSY;
    if(s->challenge_sound.stage||s->challenge_music_flag!=flag||f->game.players->sound_start_borrowers!=loans)return EIO;
    *abort_seen=1;fprintf(stderr,"AUDIO46_CHALLENGE_STAGE12_ABORT real_pending_callback=1 loans_restored=1\n");
   }else{fprintf(stderr,"AUDIO46_CHALLENGE_STAGE12_ABORT_FAILURE error=%d stage=%u callback=%u scene=%u\n",e,s->challenge_sound.stage,s->gameplay_events.callback3_phase,s->scene18.stage);return e?e:EIO;}
  }
  int active=0,e=ssx3_sound_speech_character_active(&s->speech,10,&active);if(e&&e!=EBUSY)return e;if(!e&&!!active==!!wanted)return 0;
  e=audio46_cancel_pump(f);if(e)return e;uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
  if(now!=tick){tick=now;do{e=ssx3_native_sound_context_update_initial(s);
    if(e==EBUSY&&s->source_update_active)e=audio46_cancel_pump(f);else break;
   }while(s->source_update_active&&active_draw_time()<deadline);
   if(e||s->source_update_active)return e?e:ETIMEDOUT;
  }
  if(active_draw_time()>deadline){unsigned speech=0,music=0,retry=0;int timers=audio46_cancel_timers(s,&speech,&music,&retry);
   fprintf(stderr,"AUDIO46_CHALLENGE_SPEECH_WAIT wanted=%d active=%d Replay=%d DJ=%g callback=%u/%d speech=%u/%u/%u timers=%d/%u/%u/%u\n",wanted,active,f->game.replay?f->game.replay->state:-1,(double)s->settings.values[2].requested,s->gameplay_events.callback3_phase,s->gameplay_events.callback_error,s->speech.update_in_progress,s->speech.play_in_progress,s->speech.retirement_in_progress,timers,speech,music,retry);
   return ETIMEDOUT;}
 }
}
static int audio46_cancel_finish_pending_music(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;double deadline=active_draw_time()+10.0;uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);
 for(;;){unsigned a=0,b=0,c=0;int e=audio46_cancel_timers(s,&a,&b,&c);if(e)return e;
  e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;int pending=s->spatial_music_flag_5e2d||s->script_music.consuming;
  int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(unlock)return unlock;
  if(!b&&!pending)return 0;e=audio46_cancel_pump(f);if(e)return e;uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
  if(now!=tick){tick=now;do{e=ssx3_native_sound_context_update_initial(s);if(e==EBUSY&&s->source_update_active)e=audio46_cancel_pump(f);else break;}while(s->source_update_active&&active_draw_time()<deadline);
   if(e||s->source_update_active)return e?e:ETIMEDOUT;}
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
static int audio46_cancel_reconstruct(struct player_speech_fixture *f,const struct ssx3_game_mode_selection *saved,int free_ride)
{
 int e=player_state3_sound_retire(f);if(e)return e;e=ssx3_sound_gameplay_queries_close(f->sound);if(e)return e;
 e=audio46_scene18_mode(f,saved,0);if(e)return e;e=player_state3_sound_startup(f);if(e)return e;
 return free_ride?audio46_scene18_mode(f,saved,1):0;
}
static int audio46_pending_drain_speech(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_speech_schedule *q=&s->process->speech_schedule;
 double deadline=active_draw_time()+30.0;uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);
 unsigned frames=0,stable=0,initial=0,tracks=0,mapping=0,queued=0,clock=0,speech_timer=0,music_timer=0,retry_timer=0;
 int e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 struct ssx3_audio_stream_query_result start={0};e=ssx3_sound_streams_query(&s->streams,0,&start);
 for(unsigned i=0;i<10;i++)if(s->speech.timers[i].active&&s->speech.timers[i].event==0x20a8)++mapping;
 for(unsigned i=0;i<16;i++)if(q->pending[i].active&&q->pending[i].request.event_id==UINT32_C(0x010020a8))++queued;
 int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(!e)e=unlock;if(e)return e;
 initial=start.active_tracks;
 fprintf(stderr,"AUDIO46_PENDING_DRAIN_BEGIN category=%d tracks=%u mapping20A8=%u queued20A8=%u selected=%u\n",f->game.process->game_mode.selection.category,initial,mapping,queued,q->dispatch.selected_count);
 for(;;){int e=audio46_cancel_pump(f);if(e)return e;uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
  if(now!=tick){tick=now;do{e=ssx3_native_sound_context_update_initial(s);if(e==EBUSY&&s->source_update_active)e=audio46_cancel_pump(f);else break;}while(s->source_update_active&&active_draw_time()<deadline);
   if(e||s->source_update_active)return e?e:ETIMEDOUT;++frames;
   e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
   struct ssx3_audio_stream_query_result state={0};e=ssx3_sound_streams_query(&s->streams,0,&state);
   tracks=state.active_tracks;mapping=queued=clock=speech_timer=music_timer=retry_timer=0;
   for(unsigned i=0;i<10;i++)if(s->speech.timers[i].active&&s->speech.timers[i].event==0x20a8)++mapping;
   for(unsigned i=0;i<16;i++)if(q->pending[i].active&&q->pending[i].request.event_id==UINT32_C(0x010020a8))++queued;
   for(unsigned i=0;i<48;i++){const struct ssx3_sound_clock_entry *entry=&s->inherited.clock.entries[i];
    if(entry->active&&entry->target==s&&(entry->callback==ssx3_sound_player_delayed_cue||entry->callback==ssx3_sound_player_clock_callback))++clock;
    if(ssx3_sound_gameplay_scene18_timer(s,entry))++speech_timer;
    if(ssx3_sound_script_music_scene18_timer(s,entry))++music_timer;
    if(ssx3_sound_scene18_retry_timer(s,entry))++retry_timer;
   }
   int waiting=s->speech.update_in_progress||s->speech.play_in_progress||q->dispatch.building||q->dispatch.held_bank||q->dispatch.selected_count;
   int invalid=f->game.process->game_mode.selection.category==4||s->gameplay_marker_5e4c==18||speech_timer||music_timer||retry_timer;
   int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(!e)e=unlock;if(e)return e;
   if(invalid){fprintf(stderr,"AUDIO46_PENDING_DRAIN_STOP reason=scene_already_armed category=%d marker=%d timers=%u/%u/%u\n",f->game.process->game_mode.selection.category,s->gameplay_marker_5e4c,speech_timer,music_timer,retry_timer);return EIO;}
   if(!tracks&&!mapping&&!queued&&!clock&&!waiting)++stable;else stable=0;
   if(stable>=2){fprintf(stderr,"AUDIO46_PENDING_DRAIN_PASS real_sound_frames=%u initial_tracks=%u tracks=0 producer_owners=0 category=%d marker=%d timers=0\n",frames,initial,f->game.process->game_mode.selection.category,s->gameplay_marker_5e4c);return 0;}
  }
  if(active_draw_time()>deadline){fprintf(stderr,"AUDIO46_PENDING_DRAIN_STOP reason=timeout frames=%u tracks=%u mapping=%u queued=%u clock=%u speech=%u/%u selected=%u\n",frames,tracks,mapping,queued,clock,s->speech.update_in_progress,s->speech.play_in_progress,q->dispatch.selected_count);return ETIMEDOUT;}
 }
}
static int audio46_cancel_challenge(struct player_speech_fixture *f,struct ssx3_wscript_process *script,int32_t descriptor,int retry)
{
 struct ssx3_native_sound_context *s=f->sound;unsigned a=0,b=0,c=0;int e=audio46_cancel_timers(s,&a,&b,&c);if(e)return e;
 if(retry?!c:(!a||!b)){fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_PRECHECK missing_timer retry=%d speech=%u music=%u retry_count=%u\n",retry,a,b,c);return ENODATA;}
 if(s->settings.output_mode==2||!s->music.playlist_enabled||!s->music.current_sequence||s->music.current_sequence->last_value!=1){fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_PRECHECK receiver mode=%d enabled=%u sequence=%d last=%d retry=%d\n",s->settings.output_mode,s->music.playlist_enabled,s->music.current_sequence!=NULL,s->music.current_sequence?s->music.current_sequence->last_value:-999,retry);return ENODATA;}
 uint8_t prior=s->spatial_music_flag_5e2d;int32_t code=s->script_music.pending_code;uint8_t spoken=s->startgate_speech_sent;
 double deadline=active_draw_time()+20.0;
 do{e=ssx3_sound_challenge_begin(s,script,descriptor);
  if(e==EBUSY&&s->challenge_sound.stage&&!s->challenge_sound.error){e=audio46_cancel_pump(f);if(e)return e;}
  else break;
 }while(active_draw_time()<deadline);
 if(e||s->challenge_sound.stage){fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_BEGIN_FAILURE error=%d stage=%u native_error=%d cancel_phase=%u retry=%d\n",e,s->challenge_sound.stage,s->challenge_sound.error,s->challenge_sound.cancel_phase,retry);return e?e:ETIMEDOUT;}
 e=audio46_cancel_timers(s,&a,&b,&c);if(e)return e;if(a||b||c){fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_FAILURE remaining speech=%u music=%u retry=%u retry_case=%d\n",a,b,c,retry);return EIO;}
 double until=active_draw_time()+(retry?0.5:2.5);
 while(active_draw_time()<until){e=audio46_cancel_pump(f);if(e)return e;e=audio46_cancel_timers(s,&a,&b,&c);if(e)return e;
  if(a||b||c||s->spatial_music_flag_5e2d!=prior||s->script_music.pending_code!=code||s->startgate_speech_sent!=spoken){fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_FAILURE rearm speech=%u music=%u retry=%u flag=%u/%u code=%d/%d spoken=%u/%u retry_case=%d\n",a,b,c,s->spatial_music_flag_5e2d,prior,s->script_music.pending_code,code,s->startgate_speech_sent,spoken,retry);return EIO;}}
 fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_SOURCE timers=%s real_callbacks_no_rearm descriptor=%d\n",retry?"retry100":"speech1500_music2000",descriptor);
 deadline=active_draw_time()+20.0;do{e=ssx3_sound_challenge_complete(s,script);if(e==EBUSY&&s->challenge_sound.stage&&!s->challenge_sound.error)e=audio46_cancel_pump(f);else break;}while(active_draw_time()<deadline);
 if(e||s->challenge_sound.stage){fprintf(stderr,"AUDIO46_CHALLENGE_COMPLETE_FAILURE error=%d stage=%u native_error=%d retry=%d\n",e,s->challenge_sound.stage,s->challenge_sound.error,retry);return e?e:ETIMEDOUT;}
 return 0;
}
static int audio46_challenge_cancel_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_native_sound_context *s=f->sound;struct ssx3_wscript_process *script=g->actor_registry?g->actor_registry->script_loan:NULL;
 if(!script||g->state_service.current!=4||!g->players||g->players->state!=5||!s->gameplay_queries){fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_STOP stage=admission error=%d\n",ENODATA);return ENODATA;}
 struct ssx3_game_mode_selection saved=g->process->game_mode.selection;int descriptor=-1,e=0,changed=0,abort_seen=0;unsigned frames=0;const char *stage="mode";
 for(unsigned i=0;i<88;i++)if(g->process->game_mode.map_catalog.descriptor_ids[i]==0x0472bfb2){descriptor=(int)i;break;}
 if(descriptor<0){fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_STOP stage=descriptor error=%d\n",ENODATA);return ENODATA;}int32_t id=g->process->game_mode.map_catalog.descriptor_ids[descriptor];
 changed=1;e=audio46_scene18_mode(f,&saved,1);if(e)goto done;
 fprintf(stderr,"AUDIO46_CUE104_INPUT_READY real_uinput challenge_cancel_Peak1_receiver_component use_game_controls\n");fflush(stderr);
 stage="initial speech and Peak1 receiver";e=audio46_cancel_wait_speech(f,0,NULL,0,NULL);if(e)goto done;e=audio46_cancel_peak(f);if(e)goto done;
 stage="first real entry";e=audio46_cancel_entry(f,0,&frames);if(e)goto done;stage="1500/2000 cancellation abort and reuse";e=audio46_cancel_challenge(f,script,id,0);if(e)goto done;
 int pending_case=getenv("SSX3_NATIVE_TEST_AUDIO46_PENDING_ABORT")&&!audio46_pending_first_complete;
 stage="first reconstruction";e=audio46_cancel_reconstruct(f,&saved,!pending_case);if(e)goto done;
 if(pending_case){stage="ordinary speech drain before FreeRide";e=audio46_pending_drain_speech(f);if(e)goto done;
  stage="real FreeRide after speech drain";e=audio46_scene18_mode(f,&saved,1);if(e)goto done;
 }else{e=audio46_cancel_wait_speech(f,0,NULL,0,NULL);if(e)goto done;}
 stage="real speech producer";e=audio46_cancel_entry(f,0,&frames);if(e)goto done;
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PENDING_ABORT")&&!audio46_pending_first_complete){
  stage="final Manager WScript work before Speech failure";e=audio46_countdown_wscript(f,active_draw_time()+10.0);if(e)goto done;
  stage="pending admission abort";e=audio46_pending_abort(f,script,id);if(e)goto done;abort_seen=1;goto done;
 }
 e=audio46_cancel_wait_speech(f,1,script,id,&abort_seen);if(e)goto done;
 stage="speech reconstruction and pending music";e=audio46_cancel_reconstruct(f,&saved,1);if(e)goto done;e=audio46_cancel_finish_pending_music(f);if(e)goto done;
 stage="retry Peak1 receiver";e=audio46_cancel_peak(f);if(e)goto done;
 stage="real active speech eligibility";{int active=0;e=ssx3_sound_speech_character_active(&s->speech,10,&active);if(e||!active){if(!e)e=ENODATA;goto done;}}
 stage="real retry entry";e=audio46_cancel_entry(f,1,&frames);if(e)goto done;stage="retry cancellation";e=audio46_cancel_challenge(f,script,id,1);if(e)goto done;
 stage="final real WScript drain and music retirement";e=audio46_countdown_wscript(f,active_draw_time()+10.0);if(e)goto done;e=audio46_music_stop(f);
done:
 if(g->players&&g->players->frame.active){int x=ssx3_player_manager_frame_abort(g->players);if(!e)e=x;}
 if(s->challenge_sound.stage){int complete=0,x=ssx3_sound_challenge_abort(s,script,&complete);if(!complete){int first=e?e:(x?x:EBUSY);fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_STOP stage=abort error=%d cleanup=%d retained=1\n",first,x);return first;}if(!e)e=x;}
 if(e&&changed){int retired=0,x=0;double deadline=active_draw_time()+30.0;
  while(!retired){x=ssx3_native_sound_context_retire_gameplay(s,&retired);if(retired)break;if(x&&x!=EBUSY)break;x=audio46_cancel_pump(f);if(x||active_draw_time()>deadline)break;}
  if(!retired){fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_STOP stage=retirement error=%d cleanup=%d retained=1\n",e,x);return e;}}
 if(changed){int x=audio46_scene18_mode(f,&saved,0);if(!e)e=x;}
 if(!e&&audio46_pending_local_error==EINVAL&&!audio46_pending_first_complete)fprintf(stderr,"AUDIO46_PENDING_ABORT_FIRST_PASS expected_local_error=EINVAL stage12_abort=1\n");
 else if(!e)fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_PASS Peak1_receiver_component real18_entry speech_music_retry_cancellation actual114BA0_method_completion reuse stage12_abort_observed=%d frames=%u\n",abort_seen,frames);
 else fprintf(stderr,"AUDIO46_CHALLENGE_CANCEL_STOP stage=%s error=%d frames=%u challenge=%u/%d retry=%u\n",stage,e,frames,s->challenge_sound.stage,s->challenge_sound.error,s->scene18_retry_timers);
 return e;
}
