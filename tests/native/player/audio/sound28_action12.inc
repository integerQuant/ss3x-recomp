#include "audio/gameplay/sound_mode_start.h"
#include "physics/sound_player_queue.h"
#include "audio/music/song.h"

static int sound28_mode_start_wait(struct player_speech_fixture *f,struct ssx3_sound_mode_start *op)
{
 int e=0,done=0;double deadline=active_draw_time()+10.0;
 do{
  e=ssx3_sound_mode_start(f->sound,op,&done);
  if(done||(e!=EBUSY&&e!=EAGAIN))break;
  int x=active_draw_pump(f);if(x)return x;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(!done);
 return e?e:done?0:EBUSY;
}
static int sound28_mode_start_abort_wait(struct player_speech_fixture *f,struct ssx3_sound_mode_start *op)
{
 int e=0,done=0;double deadline=active_draw_time()+10.0;
 do{
  e=ssx3_sound_mode_start_abort(f->sound,op,&done);
  if(done||(e!=EBUSY&&e!=EAGAIN))break;
  int x=active_draw_pump(f);if(x)return x;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(!done);
 return e?e:done?0:EBUSY;
}
static int sound28_mode_start_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_game_services_owner *services=s->process->services;
 if(!m||m->player_count!=2||m->human_count!=2||mode->selection.session==2||!f->game.views||
    !s->music.playlist_enabled||!s->music.current_sequence||!s->music.count)return ENODATA;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_sound_mode_start op={0};unsigned loans=m->sound_start_borrowers;
 float old_dj=s->settings.values[2].requested,old_pa=s->settings.values[4].requested;
 int e=0,native=0,accepted=0;int32_t depth=s->inherited.context.depth;
 if(!ssx3_game_services_mode_category(services,5,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_mode_event(services,4,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;goto out;}
 if(mode->selection.category!=5||mode->selection.event!=4||mode->selection.session==2){e=EIO;goto out;}
 e=ssx3_sound_gain_settings_set_channel(&s->settings,2,1.0f);if(e)goto out;
 e=ssx3_sound_gain_settings_set_channel(&s->settings,4,1.0f);if(e)goto out;
 for(unsigned i=0;i<2;i++){
  e=ssx3_game_view_controller_reset(f->game.views->controllers[i],m->tick);if(e)goto out;
  e=ssx3_game_view_update(f->game.views->owned_views[i]);if(e)goto out;
 }
 int32_t listener=-1;e=ssx3_player_speech_listener(f->game.views,m->players[1]->motion.position,
  f->game.process->player.script_listener_range,&listener);if(e||listener<0){if(!e)e=ENODATA;goto out;}
 for(unsigned pass=0;pass<2;pass++){
  int found=0;double deadline=active_draw_time()+8.0;
  do{
   e=ssx3_sound_player_queue_contains(s,0,0,&found);if(e)goto out;
   if(!found)break;
   e=ssx3_sound_player_queue_update(s);if(e)goto out;
   e=active_draw_pump(f);if(e)goto out;
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
  }while(found);
  const int32_t events[]={0x20d3,0x20cf};
  for(unsigned i=0;i<2;i++){int done=0;e=ssx3_sound_speech_clear_mapping(&s->speech,0,events[i],&done);if(e||!done){if(!e)e=EBUSY;goto out;}}
  if(s->speech.pending_actions[12]||s->startgate_speech_sent){e=EBUSY;goto out;}
  uint32_t tick=ssx3_player_manager_tick(m);
  f->stage="Sound28 actual category5 event4 10A7F0 component";
  e=sound28_mode_start_wait(f,&op);if(e)goto out;
  int32_t song=s->music.current_song;
  if(s->gameplay_start_tick_5404!=tick||song<0||(size_t)song>=s->music.count||!s->music.entries[song].song||
     !s->speech.pending_actions[12]||!s->startgate_speech_sent||
     s->startgate_music_sed!=s->music.entries[song].song->sed_value||m->sound_start_borrowers!=loans){e=EIO;goto out;}
  e=ssx3_sound_finish_dispatch_pending(s);if(e)goto out;
  if(s->speech.pending_actions[12]||!sound28_summary_mapping(s,0x20d3)||!s->startgate_speech_sent){e=EIO;goto out;}
  int queued=0;for(unsigned i=0;i<16;i++){
   const struct ssx3_speech_pending_event *q=&s->process->speech_schedule.pending[i];
   if(q->active&&q->request.event_id==UINT32_C(0x010020d3)&&q->request.parameter_count==3)queued=1;
  }
  if(!queued){e=ENODATA;goto out;}
  e=sound28_summary_wait(f);if(e)goto out;
  if(!sound28_summary_mapping(s,0x20cf)){e=EIO;goto out;}
  e=sound28_summary_drain(f);if(e)goto out;
  for(unsigned i=0;i<2;i++){int done=0;e=ssx3_sound_speech_clear_mapping(&s->speech,0,events[i],&done);if(e||!done){if(!e)e=EBUSY;goto out;}}
  fprintf(stderr,"SOUND28_ACTION12_PASS pass=%u actual_category5_event4_real_10A7F0_20D3_20CF_scheduler\n",pass);
  if(!pass){
   f->stage="Sound28 10A7F0 actual music retirement and full-context failure";
   double deadline=active_draw_time()+8.0;
   do{
    native=0;if(ssx3_native_game_audio_stop_music(&s->game_audio,&native))break;
    if(native!=EBUSY&&native!=EAGAIN){e=native?native:EIO;goto out;}
    e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
   }while(1);
   if(s->music.playlist_enabled||s->music.current_sequence){e=EIO;goto out;}
   while(s->inherited.context.depth<3){e=ssx3_sound_context_push(&s->inherited.context);if(e)goto out;}
   int done=0;e=ssx3_sound_mode_start(s,&op,&done);
   if(e!=EINVAL||done||op.error!=EINVAL||op.stage!=5||m->sound_start_borrowers!=loans+2){if(!e)e=EIO;goto out;}
   struct ssx3_game_random random=*s->process->random;int cached=ssx3_sound_mode_start(s,&op,&done);
   if(cached!=EINVAL||done||memcmp(&random,s->process->random,sizeof random)){e=EIO;goto out;}
   while(s->inherited.context.depth>depth){int x=ssx3_sound_context_pop(&s->inherited.context);if(x){e=x;goto out;}}
   e=sound28_mode_start_abort_wait(f,&op);
   if(e!=EINVAL||op.stage||m->sound_start_borrowers!=loans){if(!e)e=EIO;goto out;}
   e=0;
   fprintf(stderr,"SOUND28_ACTION12_ABORT_PASS real_music_stop_full_context_cached_RNG_two_loans_retired\n");
  }
 }
out:
 if(e)fprintf(stderr,"SOUND28_ACTION12_STOP stage=%s error=%d operation=%u/%d child=%u/%d loans=%u/%u flags=%u/%u\n",
  f->stage,e,op.stage,op.error,s->countdown_one.stage,s->countdown_one.error,m->sound_start_borrowers,loans,
  s->speech.pending_actions[12],s->startgate_speech_sent);
 while(s->inherited.context.depth>depth){int x=ssx3_sound_context_pop(&s->inherited.context);if(!e)e=x;if(x)break;}
 if(op.stage){int x=sound28_mode_start_abort_wait(f,&op);if(!e)e=x;}
 if(op.stage||op.loan)return e?e:EBUSY;
 if(!ssx3_game_services_mode_session(services,saved.session,&native)&&!e)e=native?native:EIO;
 if((!ssx3_game_services_mode_category(services,saved.category,&accepted,&native)||!accepted)&&!e)e=native?native:ENODATA;
 if(!ssx3_game_services_mode_event(services,saved.event,&accepted,&native)&&!e)e=native?native:EIO;
 if(mode->selection.event!=saved.event&&!e)e=EIO;
 if(!ssx3_game_services_mode_course(services,saved.course,&native)&&!e)e=native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 if((!ssx3_game_services_mode_variant(services,saved.variant,&accepted,&native)||!accepted)&&!e)e=native?native:ENODATA;
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)&&!e)e=native?native:EIO;
 {int x=ssx3_sound_gain_settings_set_channel(&s->settings,2,old_dj);if(!e)e=x;}
 {int x=ssx3_sound_gain_settings_set_channel(&s->settings,4,old_pa);if(!e)e=x;}
 if(!e&&m->sound_start_borrowers!=loans)e=EBUSY;
 return e;
}
