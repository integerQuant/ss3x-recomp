#include "audio/gameplay/sound_gameplay_events.h"
#include "audio/speech/events.h"
#include "services/game/game_configuration.h"
#include "physics/sound/player_queue.h"

static int audio46_career_speech_probe(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_sound_context *sound=f->sound;
 struct ssx3_native_sound_process *audio=sound->process;
 struct ssx3_game_mode_selection *mode=&f->game.process->game_mode.selection;
 struct ssx3_game_mode_selection saved;memcpy(&saved,mode,sizeof saved);
 struct ssx3_game_configuration *config=NULL;
 int native=0,error=0,changed=0,consumed=0,queued=0,mapped=0,selected=0,playing=0,finished=0;
 int slot=-1;int32_t handle=-1,old_handles[64];uint8_t old_modes[64];
 if(!f->game.players||f->game.players->player_count!=1||!f->game.players->players[0])return ENODATA;
 if(mode->category==4||!sound->settings.values[3].requested)return ENODATA;
 for(int32_t i=0;i<6;i++)if(saved.order[i]!=i||saved.inverse_order[i]!=i)return ENOTSUP;
 if(!ssx3_game_services_configuration(sound->process->services,&config,&native)||!config)return native?native:ENODATA;
 int present=0;error=ssx3_sound_player_queue_contains(sound,0,0,&present);if(error||present)return error?error:EBUSY;
 if(mode->session!=0){
  error=ssx3_sound_gameplay_career_speech(sound,&consumed);if(error||!consumed)return error?error:EIO;
 }
 changed=1;
 if(!ssx3_game_services_mode_session(sound->process->services,0,&native)){error=native?native:EIO;goto done;}
 if(mode->session!=0||mode->category==4){error=ENODATA;goto done;}
 error=ssx3_native_audio_actor_lock(sound->settings.actor);if(error)goto done;
 for(unsigned i=0;i<64;i++){old_handles[i]=sound->inherited.monitors[i].handle;old_modes[i]=sound->inherited.monitors[i].mode;}
 for(unsigned i=0;i<10;i++)if(sound->speech.timers[i].active&&sound->speech.timers[i].voice==0&&sound->speech.timers[i].event==0x20c0)error=EBUSY;
 int32_t owner=-1;const struct ssx3_speech_event_record *record=ssx3_speech_events_find(&audio->speech_events,0,1,0x20c0,&owner);
 if(!error&&(!record||owner<0))error=ENODATA;
 consumed=0;if(!error)error=ssx3_sound_gameplay_career_speech(sound,&consumed);
 if(!error&&!consumed)error=EIO;
 if(consumed)for(unsigned i=0;i<10;i++){struct ssx3_sound_speech_mapping *m=&sound->speech.timers[i];
  if(m->active&&m->voice==0&&m->event==0x20c0&&m->category==11&&!m->entity&&!m->completion)mapped=1;}
 if(!error){
  uint32_t mask=(config->current.flags>>22)&7u;mask=mask==1?2:mask==2?4:mask==3?8:1;
  for(unsigned i=0;i<16;i++){struct ssx3_speech_pending_event *entry=&audio->speech_schedule.pending[i];
   if(entry->active&&entry->request.event_id==UINT32_C(0x010020c0)&&entry->request.parameter_count==2&&entry->request.parameters[1]==1&&
      (uint32_t)entry->request.parameters[0]==mask)++queued;}
  if(!mapped||queued!=1)error=ENODATA;
  if(!error){int duplicate=0;error=ssx3_sound_gameplay_career_speech(sound,&duplicate);
   if(!error&&!duplicate)error=EIO;
   int after=0;for(unsigned i=0;i<16;i++)if(audio->speech_schedule.pending[i].active&&
    audio->speech_schedule.pending[i].request.event_id==UINT32_C(0x010020c0))++after;
   if(!error&&after!=1)error=EIO;
  }
 }
 {int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);if(!error)error=unlock;}
 if(error)goto done;
 {
  double deadline=active_draw_time()+30.0;uint32_t tick=atomic_load(&audio->callbacks->elapsed_ticks);
  while(!finished){
   error=active_draw_pump(f);if(error)goto done;
   error=atomic_load(&audio->device.tick.error);if(error)goto done;
   uint32_t now=atomic_load(&audio->callbacks->elapsed_ticks);
   if(now!=tick){tick=now;
    error=ssx3_sound_inherited_update_monitors(&sound->inherited,0.02f);if(error)goto done;
    error=ssx3_sound_speech_update_initial(&sound->speech,&audio->speech_schedule,&audio->speech_banks,&ssx3_process_speech_selection_flag);if(error)goto done;
    error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)goto done;
    error=ssx3_sound_streams_update(&sound->streams);
    int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(!error)error=unlock;if(error)goto done;
    ssx3_native_renderer_frame(f->world.render->renderer,banks);
    if(ssx3_renderer_has_error(f->world.render->renderer)){error=f->world.render->renderer->native_error?f->world.render->renderer->native_error:EIO;goto done;}
   }
   if((audio->speech_schedule.previous_event[0]&0xffffu)==0x20c0)selected=1;
   if(slot>=0){struct ssx3_sound_bank_monitor *monitor=&sound->inherited.monitors[slot];
    if(playing&&(monitor->mode!=3||monitor->handle!=handle))finished=1;}
   for(unsigned i=0;selected&&i<64;i++){
    struct ssx3_sound_bank_monitor *monitor=&sound->inherited.monitors[i];
    if(monitor->mode!=3||!monitor->stream||monitor->attachment||monitor->subject.kind!=SSX3_SOUND_SUBJECT_CATEGORY||
       monitor->subject.value.category!=11||(monitor->mode==old_modes[i]&&monitor->handle==old_handles[i]))continue;
    struct ssx3_audio_track_query_result status={0};error=ssx3_sound_stream_track_query(monitor->stream,monitor->handle,&status);if(error)goto done;
    if(slot<0){slot=(int)i;handle=monitor->handle;}
    if((int)i!=slot||monitor->handle!=handle)continue;
    if(status.state==2&&status.elapsed_ms>0)playing=1;
    if(status.state==3&&playing)finished=1;
   }
   if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}
   if(!finished){struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL)){error=errno;goto done;}}
  }
 }
 if(!selected||!playing||!finished){error=ENODATA;goto done;}
 {
  double deadline=active_draw_time()+10.0;uint32_t tick=atomic_load(&audio->callbacks->elapsed_ticks);
  for(;;){
   error=ssx3_native_audio_actor_lock(sound->settings.actor);if(error)goto done;
   int outstanding=0;
   for(unsigned i=0;i<10;i++)if(sound->speech.timers[i].active&&sound->speech.timers[i].voice==0&&sound->speech.timers[i].event==0x20c0)outstanding=1;
   for(unsigned i=0;i<16;i++)if(audio->speech_schedule.pending[i].active&&audio->speech_schedule.pending[i].request.event_id==UINT32_C(0x010020c0))outstanding=1;
   int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);if(unlock){error=unlock;goto done;}
   if(!outstanding)break;
   error=active_draw_pump(f);if(error)goto done;
   error=atomic_load(&audio->device.tick.error);if(error)goto done;
   uint32_t now=atomic_load(&audio->callbacks->elapsed_ticks);
   if(now!=tick){tick=now;
    error=ssx3_sound_inherited_update_monitors(&sound->inherited,0.02f);if(error)goto done;
    error=ssx3_sound_speech_update_initial(&sound->speech,&audio->speech_schedule,&audio->speech_banks,&ssx3_process_speech_selection_flag);if(error)goto done;
    error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)goto done;
    error=ssx3_sound_streams_update(&sound->streams);
    unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(!error)error=unlock;if(error)goto done;
   }
   if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}
   struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL)){error=errno;goto done;}
  }
 }
 fprintf(stderr,"AUDIO46_20C0_PASS original_11A500_method session0_one_real_Human real_language_mask mapped_queued_selected_voice_elapsed_completed natural_mapping_and_queue_retired\n");
done:
 if(error&&mapped){
  int abort_error=ssx3_sound_speech_abort_dispatch(&sound->speech,&audio->speech_schedule);
  if(!abort_error){
   int lock=ssx3_native_audio_actor_lock(sound->settings.actor);
   if(!lock){for(unsigned i=0;i<16;i++)if(audio->speech_schedule.pending[i].active&&
      audio->speech_schedule.pending[i].request.event_id==UINT32_C(0x010020c0)){
     int finish=ssx3_speech_schedule_finish(&audio->speech_schedule,i);if(finish&&!abort_error)abort_error=finish;
    }
    int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);if(unlock&&!abort_error)abort_error=unlock;
   }else abort_error=lock;
   if(!abort_error){int completed=0;abort_error=ssx3_sound_speech_clear_mapping(&sound->speech,0,0x20c0,&completed);
    if(!abort_error&&!completed)abort_error=EBUSY;}
  }
  if(abort_error)fprintf(stderr,"AUDIO46_20C0_CLEANUP_RETAINED error=%d first=%d\n",abort_error,error);
 }
 if(changed){
  int restore=0;
  if(!ssx3_game_services_mode_session(sound->process->services,saved.session,&restore)&&!error)error=restore?restore:EIO;
  ssx3_game_mode_selection_set_base(mode,saved.base);
  int accepted=0;restore=0;
  if(!ssx3_game_services_mode_variant(sound->process->services,saved.variant,&accepted,&restore)&&!error)error=restore?restore:EIO;
  if(memcmp(mode,&saved,sizeof saved)&&!error)error=EIO;
 }
 if(error)fprintf(stderr,"AUDIO46_20C0_STOP error=%d consumed=%d mapped=%d queued=%d selected=%d playing=%d finished=%d\n",error,consumed,mapped,queued,selected,playing,finished);
 return error;
}
