#include "audio/gameplay/sound_player_stop.h"
#include "audio/speech/events.h"
#include "audio/world/sound_spatial.h"

static int audio46_producer107_probe(struct player_speech_fixture *f,struct ssx3_player *player,
 struct ssx3_command_banks *banks,unsigned cycle)
{
 struct ssx3_native_sound_context *sound=f->sound;struct ssx3_native_sound_process *audio=sound->process;
 struct ssx3_sound_clock *clock=&sound->inherited.clock;
 if(!player||!player->view_icon_class||!player->animation_events_enabled||!f->game.replay||
    !sound->settings.values[10].requested||sound->player_special.count)return ENODATA;
 enum ssx3_numeric_order contact=ssx3_native_original_compare_f32(player->contact_elapsed_4d0,0.0f);
 if(contact!=SSX3_NUM_LESS&&contact!=SSX3_NUM_UNORDERED)return ENODATA;
 int32_t replay=f->game.replay->state;if(replay!=0&&replay<10)return ENODATA;
 struct ssx3_player *selected_player=NULL;int error=ssx3_sound_select_player(f->game.players,replay,-1,&selected_player);
 if(error||selected_player!=player)return error?error:ENODATA;
 int32_t argument=player->effect_mode_360==10?16:player->effect_mode_360<5?4:8;
 int32_t old_handles[64];uint8_t old_modes[64];int owns_cue=0,owns_timer=0,mapped=0,queued=0;
 int delivered=0,selected=0,playing=0,finished=0,slot=-1,attempted=0;int32_t handle=-1;
 uint32_t prior_event=0;int32_t prior_count=0;
 error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
 if(!sound->inherited.effects.count||sound->inherited.effects.states[0].state!=1)error=ENODATA;
 for(unsigned i=0;i<64;i++){old_handles[i]=sound->inherited.monitors[i].handle;old_modes[i]=sound->inherited.monitors[i].mode;}
 for(unsigned i=0;i<48;i++)if(clock->entries[i].active&&clock->entries[i].target==sound&&
   (clock->entries[i].callback==ssx3_sound_player_delayed_cue||clock->entries[i].callback==ssx3_sound_player_clock_callback))error=EBUSY;
 for(unsigned i=0;i<10;i++)if(sound->speech.timers[i].active&&sound->speech.timers[i].voice==0&&sound->speech.timers[i].event==0x20a8)error=EBUSY;
 for(unsigned i=0;i<16;i++)if(audio->speech_schedule.pending[i].active&&audio->speech_schedule.pending[i].request.event_id==UINT32_C(0x010020a8))error=EBUSY;
 int32_t record_owner=-1;const struct ssx3_speech_event_record *record=ssx3_speech_events_find(&audio->speech_events,0,1,0x20a8,&record_owner);
 if(!error&&(!record||record_owner<0||record->chance!=100))error=ENODATA;
 prior_event=audio->speech_schedule.previous_event[0];prior_count=audio->speech_schedule.previous_count[0];
 if(!error){attempted=1;error=ssx3_sound_player_metric_unlocked(sound,player);}
 if(attempted)for(unsigned i=0;i<48;i++){
  const struct ssx3_sound_clock_entry *entry=&clock->entries[i];
  if(!entry->active||entry->target!=sound)continue;
  if(entry->callback==ssx3_sound_player_delayed_cue&&entry->selector==400&&entry->payload[0]==0&&entry->payload[1]==107&&
     entry->payload[2]==127&&entry->payload_owner==&sound->settings.values[9].effective)++owns_cue;
  if(entry->callback==ssx3_sound_player_clock_callback&&entry->selector==3000&&entry->payload_owner==player)++owns_timer;
 }
 if(attempted)for(unsigned i=0;i<10;i++){const struct ssx3_sound_speech_mapping *m=&sound->speech.timers[i];
  if(m->active&&m->voice==0&&m->event==0x20a8&&m->category==12&&!m->entity&&!m->completion)mapped=1;}
 if(attempted)for(unsigned i=0;i<16;i++){const struct ssx3_speech_pending_event *entry=&audio->speech_schedule.pending[i];
  if(entry->active&&entry->request.event_id==UINT32_C(0x010020a8)&&entry->request.parameter_count==1&&entry->request.parameters[0]==argument)queued=1;}
 if(!error&&(owns_cue!=1||owns_timer!=1||!mapped||!queued))error=ENODATA;
 {int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;}
 if(error)goto done;
 {
  double deadline=active_draw_time()+30.0;uint32_t tick=atomic_load(&audio->callbacks->elapsed_ticks);
  for(;;){
   error=active_draw_pump(f);if(error)goto done;
   error=atomic_load(&audio->device.tick.error);if(error)goto done;
   uint32_t now=atomic_load(&audio->callbacks->elapsed_ticks);
   if(now!=tick){tick=now;
    error=ssx3_sound_inherited_update_monitors(&sound->inherited,0.02f);if(error)goto done;
    error=ssx3_sound_speech_update_initial(&sound->speech,&audio->speech_schedule,&audio->speech_banks,&ssx3_process_speech_selection_flag);if(error)goto done;
    error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto done;
    error=ssx3_sound_streams_update(&sound->streams);
    int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;if(error)goto done;
    ssx3_native_renderer_frame(f->world.render->renderer,banks);
    if(ssx3_renderer_has_error(f->world.render->renderer)){error=f->world.render->renderer->native_error?f->world.render->renderer->native_error:EIO;goto done;}
   }
   error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto done;
   int cue_pending=0,timer_pending=0,speech_pending=0;
   for(unsigned i=0;i<48;i++){const struct ssx3_sound_clock_entry *entry=&clock->entries[i];
    if(!entry->active||entry->target!=sound)continue;
    if(entry->callback==ssx3_sound_player_delayed_cue&&entry->payload[1]==107)cue_pending=1;
    if(entry->callback==ssx3_sound_player_clock_callback&&entry->payload_owner==player)timer_pending=1;
   }
   for(unsigned i=0;i<10;i++)if(sound->speech.timers[i].active&&sound->speech.timers[i].voice==0&&sound->speech.timers[i].event==0x20a8)speech_pending=1;
   for(unsigned i=0;i<16;i++)if(audio->speech_schedule.pending[i].active&&audio->speech_schedule.pending[i].request.event_id==UINT32_C(0x010020a8))speech_pending=1;
   if((audio->speech_schedule.previous_event[0]&0xffffu)==0x20a8u&&
      ((prior_event&0xffffu)!=0x20a8u||audio->speech_schedule.previous_count[0]>prior_count))selected=1;
   for(unsigned i=0;i<64;i++){
    struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[i];
    if(m->mode==1&&m->instrument==107&&m->handle>=0&&m->bank_slot==sound->inherited.effects.states[0].bank_slot&&
       m->volume_control==&sound->settings.values[9].effective){
     int old=0;for(unsigned j=0;j<64;j++)if(old_modes[j]==1&&old_handles[j]==m->handle)old=1;
     struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(audio->device.tick.pool,(uint32_t)m->handle);
     if(!old&&voice&&voice->mixer_ready&&voice->voice.codec==10&&voice->source_amplitude>0.0f&&voice->rate[0].source_position>0){
      for(unsigned j=0;j<28;j++)if(isfinite(voice->voice.channel[0].pending[j])&&voice->voice.channel[0].pending[j]!=0.0f)delivered=1;
     }
    }
   }
   if(slot>=0){struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[slot];
    if(playing&&(m->mode!=3||m->handle!=handle))finished=1;}
   for(unsigned i=0;selected&&i<64;i++){
    struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[i];
    if(m->mode!=3||!m->stream||m->attachment||m->subject.kind!=SSX3_SOUND_SUBJECT_CATEGORY||
       m->subject.value.category!=12||(m->mode==old_modes[i]&&m->handle==old_handles[i]))continue;
    struct ssx3_audio_track_query_result status={0};error=ssx3_sound_stream_track_query(m->stream,m->handle,&status);if(error)break;
    if(slot<0){slot=(int)i;handle=m->handle;}
    if((int)i!=slot||m->handle!=handle)continue;
    if(status.state==2&&status.elapsed_ms>0)playing=1;
    if(status.state==3&&playing)finished=1;
   }
   int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;if(error)goto done;
   if(!cue_pending)owns_cue=0;if(!timer_pending)owns_timer=0;
   if(delivered&&selected&&playing&&finished&&!cue_pending&&!timer_pending&&!speech_pending)break;
   if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}
  }
 }
 fprintf(stderr,"AUDIO46_113810_PASS cycle=%u actual_Human_reset_gate cue107_voice=1 speech20A8_elapsed_completed=1 player_10FAC0_real_clock_retired=1\n",cycle);
done:
 if(error){int first=0,completed=0;
  if(owns_cue){first=ssx3_sound_clock_cancel_callback_attempt(clock,ssx3_sound_player_delayed_cue,sound,&completed);if(!completed&&!first)first=EBUSY;}
  if(owns_timer){completed=0;int e=ssx3_sound_clock_cancel_callback_attempt(clock,ssx3_sound_player_clock_callback,sound,&completed);if((e||!completed)&&!first)first=e?e:EBUSY;}
  if(mapped){int e=ssx3_sound_speech_abort_dispatch(&sound->speech,&audio->speech_schedule);if(e&&!first)first=e;
   if(!e){int lock=ssx3_native_audio_actor_lock(clock->actor);if(lock&&!first)first=lock;
    if(!lock){for(unsigned i=0;i<16;i++)if(audio->speech_schedule.pending[i].active&&audio->speech_schedule.pending[i].request.event_id==UINT32_C(0x010020a8)){
      int x=ssx3_speech_schedule_finish(&audio->speech_schedule,i);if(x&&!first)first=x;}
     int x=ssx3_native_audio_actor_unlock(clock->actor);if(x&&!first)first=x;}
    if(!first){completed=0;e=ssx3_sound_speech_clear_mapping(&sound->speech,0,0x20a8,&completed);if((e||!completed)&&!first)first=e?e:EBUSY;}
   }
  }
  if(first)fprintf(stderr,"AUDIO46_113810_CLEANUP_RETAINED first=%d cleanup=%d\n",error,first);
  fprintf(stderr,"AUDIO46_113810_STOP error=%d cue=%d timer=%d mapped=%d queued=%d delivered=%d selected=%d playing=%d finished=%d\n",
   error,owns_cue,owns_timer,mapped,queued,delivered,selected,playing,finished);
 }
 return error;
}
