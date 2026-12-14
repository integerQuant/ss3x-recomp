#include "audio/gameplay/sound_player_special.h"
#include "audio/mixer/voice_pool.h"
#include "scripts/sound/script_sound_bank.h"
static int player_audio46_speech_cue_inner(struct player_speech_fixture *f,struct ssx3_player *player,unsigned lifetime,int speech_slot,int32_t speech_handle)
{
 struct ssx3_native_sound_context *sound=f->sound;
 struct ssx3_sound_clock *clock=&sound->inherited.clock;
 if(!f->transition_context||!f->transition_context->started||!player||!player->view_icon_class||!player->animation_events_enabled)return ENODATA;
 if(!sound->inherited.effects.count||sound->inherited.effects.states[0].state!=1)return ENODATA;
 int32_t old_handles[64];unsigned old_count=0;int queued=0,delivered=0,error;
 error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
 int32_t bank_slot=sound->inherited.effects.states[0].bank_slot;
 struct ssx3_script_sound_registry *banks=&sound->process->device.banks;
 if(bank_slot<0||(size_t)bank_slot>=banks->capacity||!banks->slots[bank_slot].bank){ssx3_native_audio_actor_unlock(clock->actor);return ENODATA;}
 int decode=0;struct ssx3_script_sound_instrument *instrument=ssx3_script_sound_bank_instrument(banks->slots[bank_slot].bank,114,&decode);
 if(!instrument||!instrument->ranges.count){ssx3_native_audio_actor_unlock(clock->actor);return decode?decode:ENODATA;}
 for(size_t i=0;i<instrument->ranges.count;i++){
  const struct ssx3_audio_sample_description *sample=&instrument->ranges.layers[i].sample;
  fprintf(stderr,"AUDIO46_FF810_SAMPLE layer=%zu frames=%u rate=%u codec=%u channels=%u\n",i,sample->frames,sample->sample_rate,sample->codec,sample->channels);
 }
 for(unsigned i=0;i<64;i++){
  const struct ssx3_sound_bank_monitor *monitor=&sound->inherited.monitors[i];
  if(monitor->mode==1&&monitor->instrument==114)old_handles[old_count++]=monitor->handle;
 }
 error=ssx3_sound_player_peer_deferred(sound,player);
 if(!error)for(unsigned i=0;i<48;i++){
  const struct ssx3_sound_clock_entry *entry=&clock->entries[i];
  if(entry->active&&entry->callback==ssx3_sound_player_delayed_cue&&entry->target==sound&&
     entry->selector==250&&entry->payload_owner==&sound->settings.values[9].effective&&
     entry->payload[0]==0&&entry->payload[1]==114&&entry->payload[2]==127&&entry->payload[3]==0)queued=1;
 }
 {int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;}
 if(error||!queued)return error?error:ENODATA;
 double deadline=active_draw_time()+5.0;
 while(!delivered){
  int native=0;if(!ssx3_native_file_pump_actor(sound->files,&native))return native?native:EIO;
  error=atomic_load(&sound->process->device.tick.error);if(error)return error;
  error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
  int live=0;
  for(unsigned i=0;i<48;i++){
   const struct ssx3_sound_clock_entry *entry=&clock->entries[i];
   if(entry->active&&entry->callback==ssx3_sound_player_delayed_cue&&entry->target==sound&&entry->payload[1]==114)live=1;
  }
  if(!live)for(unsigned i=0;i<64;i++){
   const struct ssx3_sound_bank_monitor *monitor=&sound->inherited.monitors[i];
   if(monitor->mode!=1||monitor->instrument!=114||monitor->handle<0||
      monitor->volume_control!=&sound->settings.values[9].effective||
      monitor->bank_slot!=sound->inherited.effects.states[0].bank_slot)continue;
   int old=0;for(unsigned n=0;n<old_count;n++)if(old_handles[n]==monitor->handle)old=1;
   if(!old&&ssx3_audio_voice_pool_lookup(sound->process->device.tick.pool,(uint32_t)monitor->handle)){delivered=1;break;}
  }
  {int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(unlock)return unlock;}
  if(!delivered){if(active_draw_time()>deadline)return ETIMEDOUT;
   struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL))return errno;}
 }
 if(sound->delayed_special.launch_active||sound->delayed_reservation_active)return EBUSY;
 if(speech_slot<0||speech_slot>=64)return ENODATA;
 struct ssx3_sound_bank_monitor *speech=&sound->inherited.monitors[speech_slot];
 if(speech->mode!=3||speech->handle!=speech_handle||!speech->stream)return ENODATA;
 struct ssx3_audio_track_query_result status={0};
 error=ssx3_sound_stream_track_query(speech->stream,speech_handle,&status);if(error)return error;
 if(status.state!=2||status.elapsed_ms<=0)return ENODATA;
 error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
 int prior=0;for(unsigned i=0;i<48;i++){
  const struct ssx3_sound_clock_entry *entry=&clock->entries[i];
  if(entry->active&&entry->callback==ssx3_sound_player_delayed_cue&&entry->target==sound)++prior;
 }
 if(prior)error=EBUSY;
 if(!error)error=ssx3_sound_player_peer_deferred(sound,player);
 int scheduled=0;if(!error)for(unsigned i=0;i<48;i++){
  const struct ssx3_sound_clock_entry *entry=&clock->entries[i];
  if(entry->active&&entry->callback==ssx3_sound_player_delayed_cue&&entry->target==sound&&entry->payload[1]==114)++scheduled;
 }
 if(!error&&scheduled!=1)error=ENODATA;
 int canceled=0;if(!error)error=ssx3_sound_clock_cancel_callback_attempt(clock,ssx3_sound_player_delayed_cue,sound,&canceled);
 if(!error&&!canceled)error=EBUSY;
 if(!error)for(unsigned i=0;i<48;i++){
  const struct ssx3_sound_clock_entry *entry=&clock->entries[i];
  if(entry->active&&entry->callback==ssx3_sound_player_delayed_cue&&entry->target==sound)error=EIO;
 }
 {int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;}
 if(error)return error;
 fprintf(stderr,"AUDIO46_FF810_CANCEL cycle=%u producer=113590 cancellation=102A50 real_pending_entry=1\n",lifetime);
 const char *capacity_option=getenv("SSX3_NATIVE_TEST_AUDIO46_CAPACITY");
 if(capacity_option&&!strcmp(capacity_option,"1")){
  unsigned free_before=0,free_after=0;
  error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
  for(unsigned i=0;i<48;i++)if(clock->entries[i].selector==-1)++free_before;
  if(!free_before)error=ENOSPC;
  for(unsigned i=0;!error&&i<=free_before;i++)error=ssx3_sound_player_peer_deferred(sound,player);
  for(unsigned i=0;i<48;i++)if(clock->entries[i].selector==-1)++free_after;
  {int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;}
  if(error)return error;if(free_after)return EIO;
  deadline=active_draw_time()+10.0;
  for(;;){
   int native=0;if(!ssx3_native_file_pump_actor(sound->files,&native))return native?native:EIO;
   error=atomic_load(&sound->process->device.tick.error);if(error)return error;
   error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
   int pending=0;for(unsigned i=0;i<48;i++){
    const struct ssx3_sound_clock_entry *entry=&clock->entries[i];
    if(entry->active&&entry->callback==ssx3_sound_player_delayed_cue&&entry->target==sound&&entry->payload[1]==114)pending=1;
   }
   {int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(unlock)return unlock;}
   if(!pending)break;if(active_draw_time()>deadline)return ETIMEDOUT;
   struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL))return errno;
  }
  fprintf(stderr,"AUDIO46_FF810_CAPACITY cycle=%u queued=%u exhausted=1 real_audio_drain=1\n",lifetime,free_before);
 }
 fprintf(stderr,"AUDIO46_FF810_SPEECH cycle=%u producer=113590 instrument=114 live_voice=1 setting9=1 real_audio_tick=1\n",lifetime);
 return 0;
}
static int player_audio46_speech_cue(struct player_speech_fixture *f,struct ssx3_player *player,unsigned lifetime,int speech_slot,int32_t speech_handle)
{
 struct ssx3_sound_context *context=&f->sound->inherited.context;
 int32_t original=context->depth;int error=0;
 if(original< -1||original>=3)return EBUSY;
 while(context->depth<3){error=ssx3_sound_context_push(context);if(error)goto done;}
 if(ssx3_sound_context_push(context)!=EINVAL){error=EIO;goto done;}
 error=ssx3_sound_context_pop(context);if(error)goto done;
 error=player_audio46_speech_cue_inner(f,player,lifetime,speech_slot,speech_handle);
 if(!error&&context->depth!=2)error=EIO;
 done:
 if(f->sound->delayed_special.launch_active||f->sound->delayed_reservation_active){
  int completed=0;int e=ssx3_sound_delayed_cue_abort(f->sound,&completed);
  if(!error&&e)error=e;if(!completed)return error?error:EBUSY;
 }
 while(context->depth>original){int e=ssx3_sound_context_pop(context);if(e){if(!error)error=e;break;}}
 if(!error&&context->depth!=original)error=EIO;
 if(!error)fprintf(stderr,"AUDIO46_FF810_CONTEXT cycle=%u push_limit_refusal=1 callback_at_depth2=1 original_depth=%d restored=1\n",lifetime,original);
 return error;
}
static int audio46_first_lifetime_closed,audio46_retirement_observed;
static int audio46_cancel_pending_slot=-1;
static int audio46_first_lifetime_cue(struct ssx3_native_sound_context *sound,struct ssx3_player *player)
{
 if(!sound||!player||!player->view_icon_class||!player->animation_events_enabled||!sound->inherited.effects.count||sound->inherited.effects.states[0].state!=1)return ENODATA;
 struct ssx3_sound_clock *clock=&sound->inherited.clock;
 int error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
 int32_t old[64];unsigned count=0;
 for(unsigned i=0;i<64;i++){const struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[i];
  if(m->mode==1&&m->instrument==114)old[count++]=m->handle;}
 error=ssx3_sound_player_peer_deferred(sound,player);
 int pending=0;
 if(!error)for(unsigned i=0;i<48;i++){const struct ssx3_sound_clock_entry *e=&clock->entries[i];
  if(e->active&&e->target==sound&&e->callback==ssx3_sound_player_delayed_cue&&e->selector==250&&e->payload_owner==&sound->settings.values[9].effective&&e->payload[0]==0&&e->payload[1]==114&&e->payload[2]==127)pending=1;}
 {int e=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=e;}
 if(error||!pending)return error?error:ENODATA;
 double deadline=active_draw_time()+5.0;
 for(;;){
  int native=0;if(!ssx3_native_file_pump_actor(sound->files,&native))return native?native:EIO;
  error=atomic_load(&sound->process->device.tick.error);if(error)return error;
  error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
  int live=0,actual=0;
  for(unsigned i=0;i<48;i++){const struct ssx3_sound_clock_entry *e=&clock->entries[i];
   if(e->active&&e->target==sound&&e->callback==ssx3_sound_player_delayed_cue&&e->payload[1]==114)live=1;}
  if(!live)for(unsigned i=0;i<64;i++){const struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[i];
   if(m->mode!=1||m->instrument!=114||m->handle<0||m->bank_slot!=sound->inherited.effects.states[0].bank_slot||m->volume_control!=&sound->settings.values[9].effective)continue;
   int found=0;for(unsigned j=0;j<count;j++)if(old[j]==m->handle)found=1;
   if(!found&&ssx3_audio_voice_pool_lookup(sound->process->device.tick.pool,(uint32_t)m->handle)){actual=1;break;}}
  {int e=ssx3_native_audio_actor_unlock(clock->actor);if(e)return e;}
  if(actual)break;if(active_draw_time()>deadline)return ETIMEDOUT;
  struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL))return errno;
 }
 fprintf(stderr,"AUDIO46_FIRST_SOUND_CUE actual_113590 live_voice=1 real_audio_tick=1\n");return 0;
}
static int audio46_queue_for_stop(struct ssx3_native_sound_context *sound,struct ssx3_player *player)
{
 if(!sound||!player||!player->view_icon_class||!player->animation_events_enabled)return ENODATA;
 struct ssx3_sound_clock *clock=&sound->inherited.clock;
 int error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
 for(unsigned i=0;i<48;i++){const struct ssx3_sound_clock_entry *e=&clock->entries[i];
  if(e->active&&e->target==sound&&e->callback==ssx3_sound_player_delayed_cue){error=EBUSY;break;}}
 if(!error)error=ssx3_sound_player_peer_deferred(sound,player);
 if(!error)for(unsigned i=0;i<48;i++){const struct ssx3_sound_clock_entry *e=&clock->entries[i];
  if(e->active&&e->target==sound&&e->callback==ssx3_sound_player_delayed_cue&&e->payload[1]==114){audio46_cancel_pending_slot=(int)i;break;}}
 if(!error&&audio46_cancel_pending_slot<0)error=ENODATA;
 int unlock=ssx3_native_audio_actor_unlock(clock->actor);return error?error:unlock;
}
static int audio46_first_state_stop_with_pending(struct ssx3_native_sound_context *sound)
{
 if(!sound||audio46_cancel_pending_slot<0)return EINVAL;
 struct ssx3_sound_clock *clock=&sound->inherited.clock;
 int error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
 struct ssx3_sound_clock_entry *entry=&clock->entries[audio46_cancel_pending_slot];
 int32_t remaining=entry->remaining;uint32_t before=clock->ticks;
 int refused=atomic_load(&sound->process->device.tick.error)==EINVAL&&entry->callback_pending&&clock->resume_pending;
 int consumed=atomic_load(&sound->process->device.tick.error)==EINVAL&&!entry->active&&entry->selector==-1&&!entry->callback_pending&&!entry->payload_owner&&clock->resume_pending&&clock->resume_index==(uint32_t)audio46_cancel_pending_slot;
 if((!entry->active&&!consumed)||entry->target!=sound||entry->callback!=ssx3_sound_player_delayed_cue||entry->payload[1]!=114)error=ENODATA;
 {int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;}
 int stop=ssx3_native_sound_context_first_state_stop(sound);if(!error)error=stop;
 int lock=ssx3_native_audio_actor_lock(clock->actor);if(lock)return error?error:lock;
 uint32_t elapsed=clock->ticks-before;
 if(!error&&((!refused&&!consumed&&(int64_t)remaining-(int64_t)elapsed*10<5)||
    ((refused||consumed)&&atomic_load(&sound->process->device.tick.error)!=EINVAL)||entry->active||entry->selector!=-1||entry->callback_pending||entry->payload_owner||
    clock->resume_pending||clock->resume_faulted||clock->resume_index))error=ENODATA;
 if(error)fprintf(stderr,"AUDIO46_SOUND_STOP_FAILURE error=%d remaining=%d elapsed_ticks=%u refused=%d consumed=%d active=%u selector=%d callback_pending=%u resume=%u/%u/%u tick_error=%d\n",error,remaining,elapsed,refused,consumed,entry->active,entry->selector,entry->callback_pending,clock->resume_pending,clock->resume_faulted,clock->resume_index,atomic_load(&sound->process->device.tick.error));
 int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;
 if(!error){audio46_cancel_pending_slot=-1;audio46_retirement_observed=1;fprintf(stderr,"AUDIO46_SOUND_STOP pending_113590_first_state_stop_payload_retired=1 elapsed_ticks=%u refused=%d\n",elapsed,refused);}
 return error;
}
static int audio46_real_callback_failure(struct ssx3_native_sound_context *sound,struct ssx3_player *player)
{
 if(!sound||!player||!player->view_icon_class||!player->animation_events_enabled)return EINVAL;
 struct ssx3_sound_context *context=&sound->inherited.context;
 struct ssx3_sound_clock *clock=&sound->inherited.clock;
 int32_t original=context->depth;int error=0;
 if(original< -1||original>=3||audio46_cancel_pending_slot>=0)return EBUSY;
 while(context->depth<3){error=ssx3_sound_context_push(context);if(error)goto cleanup;}
 error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto cleanup;
 for(unsigned i=0;i<48;i++){const struct ssx3_sound_clock_entry *entry=&clock->entries[i];
  if(entry->active&&entry->target==sound&&entry->callback==ssx3_sound_player_delayed_cue){error=EBUSY;break;}}
 if(!error)error=ssx3_sound_player_peer_deferred(sound,player);
 if(!error)for(unsigned i=0;i<48;i++){
  const struct ssx3_sound_clock_entry *entry=&clock->entries[i];
  if(entry->active&&entry->target==sound&&entry->callback==ssx3_sound_player_delayed_cue&&entry->payload[1]==114){audio46_cancel_pending_slot=(int)i;break;}
 }
 if(!error&&audio46_cancel_pending_slot<0)error=ENODATA;
 {int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;}
 if(error)goto cleanup;
 double deadline=active_draw_time()+5.0;
 while(!atomic_load(&sound->process->device.tick.error)){
  int native=0;if(!ssx3_native_file_pump_actor(sound->files,&native)){error=native?native:EIO;break;}
  if(active_draw_time()>deadline){error=ETIMEDOUT;break;}
  struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL)){error=errno;break;}
 }
 if(!error){
  error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto cleanup;
  const struct ssx3_sound_clock_entry *entry=&clock->entries[audio46_cancel_pending_slot];
  if(atomic_load(&sound->process->device.tick.error)!=EINVAL||!entry->active||!entry->callback_pending||
     entry->target!=sound||entry->callback!=ssx3_sound_player_delayed_cue||
     entry->payload_owner!=&sound->settings.values[9].effective||!clock->resume_pending||
     sound->delayed_special.launch_active||sound->delayed_special.launch_frame_active||sound->delayed_reservation_active)error=EIO;
  int completed=0;int abort_error=ssx3_sound_delayed_cue_abort(sound,&completed);
  if(!completed||abort_error||sound->delayed_special.launch_active)error=EIO;
  int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;
 }
 cleanup:
 if(error&&audio46_cancel_pending_slot>=0){
  int completed=0;int e=ssx3_sound_clock_cancel_callback_attempt(clock,ssx3_sound_player_delayed_cue,sound,&completed);
  if(!completed)return error?error:e?e:EBUSY;audio46_cancel_pending_slot=-1;
 }
 while(context->depth>original){int e=ssx3_sound_context_pop(context);if(e){if(!error)error=e;break;}}
 if(!error&&(context->depth!=original||atomic_load(&sound->process->device.tick.error)!=EINVAL))error=EIO;
 if(!error)fprintf(stderr,"AUDIO46_CALLBACK_REFUSAL actual_tick=1 shared_context_limit=EINVAL entry_retained=1 carrier_never_started=1 error_preserved=1\n");
 return error;
}
static int audio46_delayed_postvoice_failure(struct ssx3_native_sound_context *sound,struct ssx3_player *player)
{
 if(!sound||!player||!player->view_icon_class||!player->animation_events_enabled)return EINVAL;
 struct ssx3_sound_clock *clock=&sound->inherited.clock;
 int error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
 for(unsigned i=0;i<48;i++)if(clock->entries[i].active&&clock->entries[i].callback==ssx3_sound_player_delayed_cue&&clock->entries[i].target==sound)error=EBUSY;
 if(!error){sound->delayed_special.test_post_voice_error=EINVAL;error=ssx3_sound_player_peer_deferred(sound,player);}
 if(!error)for(unsigned i=0;i<48;i++)if(clock->entries[i].active&&clock->entries[i].callback==ssx3_sound_player_delayed_cue&&clock->entries[i].target==sound){audio46_cancel_pending_slot=(int)i;break;}
 if(!error&&audio46_cancel_pending_slot<0)error=ENODATA;
 int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;if(error)return error;
 double deadline=active_draw_time()+5.0;
 while(!atomic_load(&sound->process->device.tick.error)){
  int native=0;if(!ssx3_native_file_pump_actor(sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(sound->process->callbacks,0);native=atomic_load(&sound->process->callbacks->error);if(native)return native;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL))return errno;
 }
 error=ssx3_native_audio_actor_lock(clock->actor);if(error)return error;
 struct ssx3_sound_player_special *launch=&sound->delayed_special;
 const struct ssx3_sound_clock_entry *entry=&clock->entries[audio46_cancel_pending_slot];int32_t published_handle=launch->launch_handle;
 if(atomic_load(&sound->process->device.tick.error)!=EINVAL||entry->active||entry->selector!=-1||entry->callback_pending||entry->payload_owner||entry->target!=sound||entry->callback!=ssx3_sound_player_delayed_cue||!clock->resume_pending||clock->resume_index!=(uint32_t)audio46_cancel_pending_slot||
    !launch->launch_active||!launch->launch_frame_active||!launch->launch_started||launch->launch_error!=EINVAL||launch->launch_handle<0||
    launch->test_post_voice_error||!ssx3_audio_voice_pool_lookup(sound->process->device.tick.pool,(uint32_t)launch->launch_handle))error=EIO;
 int completed=0;int aborted=ssx3_sound_delayed_cue_abort(sound,&completed);
 if(aborted!=EINVAL||!completed||launch->launch_active||launch->launch_frame_active||sound->delayed_reservation_active||entry->active||entry->selector!=-1||entry->callback_pending||entry->payload_owner||ssx3_audio_voice_pool_lookup(sound->process->device.tick.pool,(uint32_t)published_handle)||atomic_load(&sound->process->device.tick.error)!=EINVAL)error=EIO;
 if(error)fprintf(stderr,"AUDIO46_DELAYED_POSTVOICE_STOP error=%d tick=%d abort=%d completed=%d active=%u frame=%u reservation=%u pending=%u resume=%u\n",error,atomic_load(&sound->process->device.tick.error),aborted,completed,launch->launch_active,launch->launch_frame_active,sound->delayed_reservation_active,entry->callback_pending,clock->resume_pending);
 unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;
 if(!error)fprintf(stderr,"AUDIO46_DELAYED_POSTVOICE_PASS constructed_fault=EINVAL real_tick=1 published_voice=1 retained=1 abort=1 first_error_preserved=1\n");
 return error;
}
