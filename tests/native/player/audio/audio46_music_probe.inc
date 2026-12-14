#include "audio/gameplay/sound_gameplay_frame.h"
#include "services/game/game_music.h"
#include "audio/music/song.h"
#include "audio/sequence/frontend_sequence.h"

static int audio46_music_stop(struct player_speech_fixture *f)
{
 double deadline=active_draw_time()+20.0;
 for(;;){int native=0;
  if(ssx3_native_game_audio_stop_music(&f->sound->game_audio,&native))return 0;
  if(native!=EAGAIN&&native!=EBUSY)return native?native:EIO;
  int error=active_draw_pump(f);if(error)return error;
 if(active_draw_time()>deadline){fprintf(stderr,"AUDIO46_MUSIC_STOP_TIMEOUT phase=%u loop_stop=%u native=%d\n",f->sound->game_audio.stop_phase,f->sound->game_audio.music_loop_stop_phase,native);return ETIMEDOUT;}
  struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL))return errno;
 }
}
static int audio46_select_deep(struct ssx3_native_sound_context *sound)
{
 struct ssx3_sound_context *context=&sound->inherited.context;
 int error=ssx3_sound_context_push(context);if(error)return error;
 int32_t frame=context->depth;context->volume_control[frame]=&sound->settings.values[1].effective;
 int native=0;
 if(!ssx3_native_game_audio_select_named(&sound->game_audio,"Deep",12,1,&native))error=native?native:EIO;
 if(context->depth!=frame)return error?error:EBUSY;
 int pop=ssx3_sound_context_pop(context);return error?error:pop;
}
static int audio46_music_loop_probe(struct player_speech_fixture *f,struct ssx3_player *player)
{
 struct ssx3_native_sound_context *sound=f->sound;struct ssx3_native_game_audio *audio=&sound->game_audio;
 struct ssx3_sound_clock *clock=&sound->inherited.clock;int error=0,native=0,capacity_owned=0;
 struct ssx3_native_file_provider *music_provider=NULL;
 const char *stage="mount";unsigned cycle=0,phase=0;
 if(!player||!player->view_icon_class||!player->animation_events_enabled)return ENODATA;
 error=ssx3_native_sound_context_prepare_world_buffers(sound);if(error)goto done;
 struct ssx3_native_file_request mount={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=*f->live_priority,
  .input.mount={.path="data/audio/music2.big",.prefix="data/audio/music2.big"}};
 error=group_file_job(sound->files,&mount);music_provider=mount.result.provider;if(error)goto done;
 if(!music_provider){error=ENODATA;goto done;}
 for(cycle=0;cycle<3;cycle++){
  stage="select Deep";
  error=audio46_select_deep(sound);if(error)goto done;
  struct ssx3_sound_sequence *sequence=audio->music->current_sequence;
  if(!sequence||!sequence->song||strcmp(sequence->song->path_data,"deepend.mpf")||
     strcmp(sequence->song->loop_data,"deloops0.mus")||sequence->song->delay_count||
     sequence->resource_index!=12){error=ENODATA;goto done;}
  if(cycle==0){
   error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto done;
   unsigned vacant=0;for(unsigned i=0;i<48;i++){
    if(clock->entries[i].selector==-1)++vacant;
    if(clock->entries[i].active&&clock->entries[i].callback==ssx3_sound_player_delayed_cue&&clock->entries[i].target==sound)error=EBUSY;
   }
   for(unsigned i=0;!error&&i<vacant;i++){error=ssx3_sound_player_peer_deferred(sound,player);capacity_owned=1;}
   unsigned left=0;for(unsigned i=0;i<48;i++)if(clock->entries[i].selector==-1)++left;
   if(!error&&(!vacant||left))error=ENODATA;
   if(!error&&!ssx3_native_game_audio_start_music_loop(audio,&native))error=native?native:EIO;
   if(!error&&(!sequence->flag_4c||sequence->music_loop_loans))error=EIO;
   if(!error&&!ssx3_native_game_audio_stop_music_loop(audio,&native))error=native?native:EIO;
   if(!error&&(sequence->flag_4c||audio->music->current_sequence!=sequence))error=EIO;
   int completed=0;if(!error)error=ssx3_sound_clock_cancel_callback_attempt(clock,ssx3_sound_player_delayed_cue,sound,&completed);
   if(completed)capacity_owned=0;
   if(!error&&!completed)error=EBUSY;
   int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;
   if(error)goto done;
   stage="capacity sequence retirement";error=audio46_music_stop(f);if(error)goto done;
   fprintf(stderr,"AUDIO46_MUSIC_CAPACITY_PASS real_48_slots flag_commit disable_and_sequence_retirement\n");
   continue;
  }
  error=ssx3_native_sound_gameplay_frame(sound);if(error)goto done;
  if(!(sound->gameplay_sound_user_gain>0.0f)){error=ENODATA;goto done;}
  int32_t prior_handles[64];unsigned prior_count=0;
  for(phase=0;phase<(cycle==1?2u:1u);phase++){
  if(audio->music->current_sequence!=sequence){error=EIO;goto done;}
  if(!ssx3_native_game_audio_start_music_loop(audio,&native)){error=native?native:EIO;goto done;}
  int played=0;int32_t first_handle=-1,live_handle=-1;uint32_t first_tick=0;double deadline=active_draw_time()+20.0;
  stage="recurring decoded voices";
  while(!played){
   error=active_draw_pump(f);if(error)goto done;
   error=ssx3_sound_loader_update(&sound->inherited.loader);if(error)goto done;
   error=atomic_load(&sound->process->device.tick.error);if(error)goto done;
   error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto done;
   if(sequence->resource_index<0||(size_t)sequence->resource_index>=sound->inherited.effects.count)error=EINVAL;
   else {struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[sequence->resource_index];
    for(unsigned i=0;i<64;i++){
     struct ssx3_sound_bank_monitor *monitor=&sound->inherited.monitors[i];
     int old=0;for(unsigned j=0;j<prior_count;j++)if(prior_handles[j]==monitor->handle)old=1;
     if(monitor->mode!=1||monitor->handle<0||old||monitor->bank_slot!=effect->bank_slot||
        monitor->volume_control!=&sound->gameplay_sound_user_gain)continue;
     struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(sound->process->device.tick.pool,(uint32_t)monitor->handle);
     if(voice&&voice->mixer_ready&&voice->voice.codec==10&&!voice->voice.hardware_pcm16&&
        voice->event_volume_q16>0&&voice->source_amplitude>0.0f&&voice->rate[0].source_position>0){
      int decoded=0;for(unsigned j=0;j<28;j++)if(isfinite(voice->voice.channel[0].pending[j])&&voice->voice.channel[0].pending[j]!=0.0f)decoded=1;
      if(decoded){if(first_handle<0){first_handle=monitor->handle;first_tick=clock->ticks;}
       else if(first_handle!=monitor->handle&&clock->ticks!=first_tick){played=1;live_handle=monitor->handle;break;}}
     }
    }
   }
   if(!error&&played&&cycle==1&&phase==0){
    struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[sequence->resource_index];
    int32_t bank=effect->bank_slot;
    struct ssx3_audio_voice_group *before=ssx3_audio_voice_pool_lookup(sound->process->device.tick.pool,(uint32_t)live_handle);
    if(!before||effect->state!=1)error=ENODATA;
    if(!error&&!ssx3_native_game_audio_stop_music_loop(audio,&native))error=native?native:EIO;
    if(!error)for(unsigned i=0;i<64;i++){
     struct ssx3_sound_bank_monitor *monitor=&sound->inherited.monitors[i];
     if(monitor->mode==1&&monitor->handle>=0&&monitor->bank_slot==bank&&
        monitor->volume_control==&sound->gameplay_sound_user_gain)prior_handles[prior_count++]=monitor->handle;
    }
    if(!error&&(audio->music->current_sequence!=sequence||sequence->flag_4c||sequence->music_loop_loans||
       effect->state!=1||effect->bank_slot!=bank||
       ssx3_audio_voice_pool_lookup(sound->process->device.tick.pool,(uint32_t)live_handle)!=before))error=EIO;
    if(!error)for(unsigned i=0;i<48;i++)if(clock->entries[i].active&&clock->entries[i].target==audio&&
      (clock->entries[i].callback==audio->effect_wait_timer||clock->entries[i].callback==audio->effect_monitor_timer)){error=EIO;break;}
   }
   int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;if(error)goto done;
   if(!played){if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}
    struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL)){error=errno;goto done;}}
  }
  error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto done;
  unsigned loans=sequence->music_loop_loans;
  int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(unlock){error=unlock;goto done;}
  if(cycle==1&&phase==0){if(loans){error=EIO;goto done;}continue;}
  if(!loans){error=ENODATA;goto done;}
  }
  stage="playing sequence retirement";error=audio46_music_stop(f);if(error)goto done;
  if(audio->music->current_sequence||audio->music_select_constructing||audio->music_loop_launch.launch_active){error=EBUSY;goto done;}
  fprintf(stderr,"AUDIO46_MUSIC_LOOP cycle=%u song=Deep original_104F40_method decoded_nonzero_voices=2 real_recurring_ticks=1 disable_reenable_same_sequence=%u cancellation=105150 sequence_retired=1\n",cycle,cycle==1);
 }
done:
 if(error){int lock=ssx3_native_audio_actor_lock(clock->actor);
  if(!lock){struct ssx3_sound_sequence *sequence=audio->music->current_sequence;
   fprintf(stderr,"AUDIO46_MUSIC_STOP error=%d stage=%s cycle=%u phase=%u tick_error=%d stop=%u loader=%d/%u/%u sequence=%d flag=%d loans=%u\n",error,stage,cycle,phase,atomic_load(&sound->process->device.tick.error),audio->stop_phase,sound->inherited.loader.active,sound->inherited.loader.start_phase,sound->inherited.loader.cancel_phase,sequence!=NULL,sequence?sequence->flag_4c:0,sequence?sequence->music_loop_loans:0);
   if(sequence&&sequence->resource_index>=0&&(size_t)sequence->resource_index<sound->inherited.effects.count){
    struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[sequence->resource_index];
    fprintf(stderr,"AUDIO46_MUSIC_BANK state=%d slot=%d transition=%d gain=%g\n",effect->state,effect->bank_slot,sequence->transition_state,(double)sound->gameplay_sound_user_gain);
   }
   for(unsigned i=0;i<48;i++){const struct ssx3_sound_clock_entry *entry=&clock->entries[i];
    if(entry->active&&entry->target==audio)fprintf(stderr,"AUDIO46_MUSIC_TIMER slot=%u selector=%d remaining=%d pending=%u kind=%d beat=%d period=%d\n",i,entry->selector,entry->remaining,entry->callback_pending,entry->callback==audio->effect_wait_timer?1:2,entry->payload[1],entry->payload[2]);
   }
   (void)ssx3_native_audio_actor_unlock(clock->actor);
  }
 }
 if(capacity_owned){int completed=0;int cancel=ssx3_sound_clock_cancel_callback_attempt(clock,ssx3_sound_player_delayed_cue,sound,&completed);
  if(!error&&(cancel||!completed))error=cancel?cancel:EBUSY;}
 if(audio->music->current_sequence||audio->music_select_constructing||audio->music_select_active){
  int stop=audio46_music_stop(f);if(!error)error=stop;
 }
 if(music_provider){struct ssx3_native_file_request unmount={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=*f->live_priority,
   .input.unmount={music_provider}};
  int retired=group_file_job(sound->files,&unmount);if(!error)error=retired;
  if(unmount.input.unmount.provider){fprintf(stderr,"AUDIO46_MUSIC_PROVIDER_RETAINED error=%d first=%d\n",retired,error);_Exit(1);}
 }
 return error;
}
static int audio46_music_postvoice_failure(struct player_speech_fixture *f,struct ssx3_player *player)
{
 struct ssx3_native_sound_context *sound=f->sound;struct ssx3_native_game_audio *audio=&sound->game_audio;
 struct ssx3_sound_clock *clock=&sound->inherited.clock;int error=ssx3_native_sound_context_prepare_world_buffers(sound),native=0;
 if(error)return error;error=ssx3_native_sound_gameplay_frame(sound);
 if(error)return error;if(!(sound->gameplay_sound_user_gain>0.0f))return ENODATA;
 error=audio46_select_deep(sound);if(error)return error;
 struct ssx3_sound_sequence *sequence=audio->music->current_sequence;if(!sequence||!sequence->song)return ENODATA;
 audio->music_loop_launch.test_post_voice_error=EINVAL;
 if(!ssx3_native_game_audio_start_music_loop(audio,&native))return native?native:EIO;
 double deadline=active_draw_time()+20.0;
 while(!atomic_load(&sound->process->device.tick.error)){
  int e=0;if(!ssx3_native_file_pump_actor(sound->files,&e))return e?e:EIO;
  ssx3_process_callbacks_dispatch(sound->process->callbacks,0);e=atomic_load(&sound->process->callbacks->error);if(e)return e;
  error=ssx3_sound_loader_update(&sound->inherited.loader);if(error)return error;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL))return errno;
 }
 error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
 struct ssx3_sound_player_special *launch=&audio->music_loop_launch;int pending=0;
 for(unsigned i=0;i<48;i++)if(clock->entries[i].active&&clock->entries[i].callback==audio->effect_monitor_timer&&clock->entries[i].target==audio&&clock->entries[i].callback_pending)pending=1;
 if(atomic_load(&sound->process->device.tick.error)!=EINVAL||!pending||!clock->resume_pending||!launch->launch_active||!launch->launch_frame_active||!launch->launch_started||launch->launch_error!=EINVAL||launch->launch_handle<0||launch->test_post_voice_error||!ssx3_audio_voice_pool_lookup(sound->process->device.tick.pool,(uint32_t)launch->launch_handle))error=EIO;
 if(error)fprintf(stderr,"AUDIO46_MUSIC_POSTVOICE_STOP error=%d tick=%d pending=%d resume=%u active=%u frame=%u started=%u launch_error=%d handle=%d seam=%d\n",error,atomic_load(&sound->process->device.tick.error),pending,clock->resume_pending,launch->launch_active,launch->launch_frame_active,launch->launch_started,launch->launch_error,launch->launch_handle,launch->test_post_voice_error);
 int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;if(error)return error;
 int stopped=ssx3_native_game_audio_stop_music_loop(audio,&native);
 if(stopped||native!=EINVAL||audio->music_loop_launch.launch_active||sequence->music_loop_loans||atomic_load(&sound->process->device.tick.error)!=EINVAL){fprintf(stderr,"AUDIO46_MUSIC_ABORT_STOP stopped=%d error=%d active=%u loans=%u tick=%d\n",stopped,native,audio->music_loop_launch.launch_active,sequence->music_loop_loans,atomic_load(&sound->process->device.tick.error));return EIO;}
 error=audio46_music_stop(f);if(error)return error;
 error=audio46_queue_for_stop(sound,player);if(error)return error;
 fprintf(stderr,"AUDIO46_MUSIC_POSTVOICE_PASS constructed_fault=EINVAL real_tick=1 published_voice=1 retained=1 abort=1 first_error_preserved=1\n");return 0;
}
static int audio46_positive_delay_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *sound=f->sound;struct ssx3_native_game_audio *audio=&sound->game_audio;
 struct ssx3_sound_clock *clock=&sound->inherited.clock;struct ssx3_native_file_provider *provider=NULL;
 struct ssx3_sound_sequence *sequence=NULL;const struct ssx3_native_music_song *original=NULL;int error=0,native=0,started=0;
 struct ssx3_native_music_song song;int32_t instrument=-1,volume=-1;int queued=0,played=0;
 struct ssx3_native_file_request mount={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=*f->live_priority,.input.mount={.path="data/audio/music2.big",.prefix="data/audio/music2.big"}};
 error=group_file_job(sound->files,&mount);provider=mount.result.provider;if(error||!provider){if(!error)error=ENODATA;goto done;}
 error=ssx3_native_sound_context_prepare_world_buffers(sound);if(error)goto done;
 error=audio46_select_deep(sound);if(error)goto done;
 sequence=audio->music->current_sequence;if(!sequence||!sequence->song){error=ENODATA;goto done;}
 original=sequence->song;song=*original;song.delay_time=600;song.delay_count=2;song.delay_feedback=80;song.async_level=100;
 error=ssx3_native_sound_gameplay_frame(sound);if(error)goto done;
 if(!(sound->gameplay_sound_user_gain>0.0f)){error=ENODATA;goto done;}
 error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto done;sequence->song=&song;
 error=ssx3_native_audio_actor_unlock(clock->actor);if(error)goto done;
 if(!ssx3_native_game_audio_start_music_loop(audio,&native)){error=native?native:EIO;goto done;}started=1;
 uint32_t queued_tick=0;int32_t first_remaining=0;double deadline=active_draw_time()+20.0;
 while(!queued){
  error=active_draw_pump(f);if(error)goto done;error=ssx3_sound_loader_update(&sound->inherited.loader);if(error)goto done;
  error=atomic_load(&sound->process->device.tick.error);if(error)goto done;
  error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto done;
  unsigned count=0,first=0,second=0;for(unsigned i=0;i<48;i++){struct ssx3_sound_clock_entry *e=&clock->entries[i];
   if(e->active&&e->callback==ssx3_sound_player_delayed_cue&&e->target==sound&&e->payload_owner==&sound->gameplay_sound_user_gain&&e->payload[0]==sequence->resource_index){
    if(e->selector==600&&e->payload[2]==50){instrument=e->payload[1];volume=e->payload[2];first_remaining=e->remaining;first++;}
    if(e->selector==1200&&e->payload[2]==40)second++;count++;
   }}
  if(count==2&&first==1&&second==1){queued=1;queued_tick=clock->ticks;}
  int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(unlock){error=unlock;goto done;}
  if(!queued){if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL)){error=errno;goto done;}}
 }
 while(!ssx3_native_game_audio_stop_music_loop(audio,&native)){if(native!=EBUSY&&native!=EAGAIN){error=native?native:EIO;goto done;}error=active_draw_pump(f);if(error)goto done;if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}}started=0;
 deadline=active_draw_time()+5.0;
 while(!played){
  error=active_draw_pump(f);if(error)goto done;error=atomic_load(&sound->process->device.tick.error);if(error)goto done;
  error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto done;
  for(unsigned i=0;i<64;i++){struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[i];
   if(m->mode!=1||m->instrument!=instrument||m->volume!=volume||m->volume_control!=&sound->gameplay_sound_user_gain||m->handle<0)continue;
   struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(sound->process->device.tick.pool,(uint32_t)m->handle);
   if(v&&audio46_effect_pcm_visible(sound->process->device.tick.pool,v)&&clock->ticks>queued_tick){if((int64_t)(uint32_t)(clock->ticks-queued_tick)*10<(int64_t)first_remaining-10)error=EIO;else played=1;break;}}
  int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(unlock){error=unlock;goto done;}
  if(!played){if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL)){error=errno;goto done;}}
 }
 error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto done;
 unsigned pending=0;for(unsigned i=0;i<48;i++)if(clock->entries[i].active&&clock->entries[i].callback==ssx3_sound_player_delayed_cue&&clock->entries[i].target==sound)pending++;
 int completed=0;if(!pending)error=ENODATA;
 if(!error)error=ssx3_sound_clock_cancel_callback_attempt(clock,ssx3_sound_player_delayed_cue,sound,&completed);
 if(!error&&!completed)error=EBUSY;
 int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;
 if(!error)fprintf(stderr,"AUDIO46_POSITIVE_DELAY_PASS constructed_song=1 real_music_beat=1 generic_effect_payload=1 real_clock=1 mixed_pcm=1 pending_cancel=1\n");
 done:
 if(error)fprintf(stderr,"AUDIO46_POSITIVE_DELAY_STOP error=%d tick=%d started=%d sequence=%d queued=%d played=%d instrument=%d volume=%d\n",error,atomic_load(&sound->process->device.tick.error),started,sequence!=NULL,queued,played,instrument,volume);
 if(started){int e=0;ssx3_native_game_audio_stop_music_loop(audio,&e);if(!error)error=e;}
 {int completed=0;int e=ssx3_sound_clock_cancel_callback_attempt(clock,ssx3_sound_player_delayed_cue,sound,&completed);if(!error&&(e||!completed))error=e?e:EBUSY;}
 if(sequence&&original){int e=ssx3_native_audio_actor_lock(clock->actor);if(!e){sequence->song=original;e=ssx3_native_audio_actor_unlock(clock->actor);}if(!error)error=e;}
 if(audio->music->current_sequence){int e=audio46_music_stop(f);if(!error)error=e;}
 if(provider){struct ssx3_native_file_request unmount={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=*f->live_priority,.input.unmount={provider}};int e=group_file_job(sound->files,&unmount);if(!error)error=e;if(unmount.input.unmount.provider)return error?error:EBUSY;}
 return error;
}
