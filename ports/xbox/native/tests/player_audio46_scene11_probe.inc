static int audio46_scene11_record(const char *path,int32_t value,unsigned entry,struct ssx3_scene_setting_channels *channels,const struct ssx3_scene_setting_record **record)
{
 if(!path||!*path||!channels||!record)return EINVAL;FILE *file=fopen(path,"rb");if(!file)return errno?errno:ENOENT;
 int e=0;if(fseek(file,0,SEEK_END))e=errno?errno:EIO;long size=e?-1:ftell(file);
 if(!e&&(size<=0||size>8*1024*1024))e=ERANGE;if(!e&&fseek(file,0,SEEK_SET))e=errno?errno:EIO;
 uint8_t *bytes=NULL;if(!e){bytes=malloc((size_t)size);if(!bytes)e=ENOMEM;}
 if(!e&&fread(bytes,1,(size_t)size,file)!=(size_t)size)e=ferror(file)?EIO:ENODATA;
 if(fclose(file)&&!e)e=errno?errno:EIO;
 if(!e&&!ssx3_scene_setting_channels_open(channels,bytes,(size_t)size))e=EINVAL;free(bytes);
 if(e)return e;if(!channels->count||!channels->channels[0])return ENODATA;
 e=audio46_scene_record(channels->channels[0],0,value,1,record);if(e)return e;
 return channels->channels[0]->record_count>entry&&*record==&channels->channels[0]->records[entry]?0:ENODATA;
}
static int audio46_scene11_soundframe(struct player_speech_fixture *f,double deadline)
{
 struct ssx3_native_sound_context *s=f->sound;int e=0;
 do{e=ssx3_native_sound_context_update_initial(s);if(e==EBUSY&&s->source_update_active)e=active_draw_pump(f);else break;}while(s->source_update_active&&active_draw_time()<deadline);
 return e?e:s->source_update_active?ETIMEDOUT:0;
}
static int audio46_scene11_drain(struct player_speech_fixture *f,double deadline)
{
 struct ssx3_native_sound_context *s=f->sound;uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);unsigned stable=0;
 while(active_draw_time()<deadline){int e=active_draw_pump(f);if(e)return e;uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);if(now==tick)continue;tick=now;
  e=audio46_scene11_soundframe(f,deadline);if(e)return e;e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
  struct ssx3_audio_stream_query_result state={0};e=ssx3_sound_streams_query(&s->streams,0,&state);int mapping=0;
  for(unsigned i=0;i<10;i++)if(s->speech.timers[i].active&&s->speech.timers[i].event==0x20e5)mapping=1;
  int queued=0;for(unsigned i=0;i<16;i++)if(s->process->speech_schedule.pending[i].active&&s->process->speech_schedule.pending[i].request.event_id==UINT32_C(0x010020e5))queued=1;
  int busy=state.active_tracks||mapping||queued||s->speech.play_in_progress||s->speech.update_in_progress||s->process->speech_schedule.dispatch.selected_count;
  int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(!e)e=unlock;if(e)return e;
  if(!busy)++stable;else stable=0;if(stable>=2)return 0;
 }
 return ETIMEDOUT;
}
static int audio46_scene11_call(struct player_speech_fixture *f,struct ssx3_player *p,const struct ssx3_scene_setting_record *record,double deadline)
{
 int e=0;do{e=audio46_scene_call(f->sound,p,record);if(e!=EBUSY)break;e=active_draw_pump(f);if(e)break;}while(active_draw_time()<deadline);
 return e==EBUSY&&active_draw_time()>=deadline?ETIMEDOUT:e;
}
static int audio46_scene11_voice_live(struct ssx3_native_sound_context *s,uint32_t handle)
{
 return ssx3_native_music_voice_lookup_locked(s->inherited.clock.actor,handle)!=NULL||ssx3_audio_voice_pool_lookup(s->process->device.tick.pool,handle)!=NULL;
}
static int audio46_scene11_manual_pcm(struct ssx3_native_sound_context *s,uint32_t *handle)
{
 if(!s->music.current_sequence)return 0;
 int index=s->music.current_sequence->resource_index;if(index<0||(size_t)index>=s->inherited.effects.count)return 0;
 int32_t bank=s->inherited.effects.states[index].bank_slot;
 for(unsigned i=0;i<24;i++){struct ssx3_high_stream *stream=s->process->high_streams.slots[i];
  if(!stream||!stream->manual||!stream->tracks||!stream->track_count||stream->tracks[0].handle<0)continue;
  struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(s->process->device.tick.pool,(uint32_t)stream->tracks[0].handle);
  if(!voice||voice->bank_slot!=bank||voice->stopped||!voice->mixer_ready||voice->source_amplitude<=0.0f||voice->event_volume_q16<=0||!voice->rate[0].source_position)continue;
  if(isfinite(voice->component[0].last_sample)&&voice->component[0].last_sample!=0.0f&&voice->component[0].mono_gain!=0.0f){*handle=voice->handle;return 1;}
  for(unsigned j=0;j<28;j++)if(isfinite(voice->voice.channel[0].pending[j])&&voice->voice.channel[0].pending[j]!=0.0f){*handle=voice->handle;return 1;}
 }
 return 0;
}
static void audio46_scene11_snapshot(struct ssx3_native_sound_context *s,unsigned snapshot)
{
 struct ssx3_sound_sequence *seq=s->music.current_sequence;unsigned queued=0;int q=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,11,&queued),sample=-1;
 int primary=ssx3_native_sound_sequence_primary_sample(s->process->sequence_players,&sample);int index=seq?seq->resource_index:-1;
 struct ssx3_script_sound_effect *effect=index>=0&&(size_t)index<s->inherited.effects.count?&s->inherited.effects.states[index]:NULL;
 fprintf(stderr,"AUDIO46_AMBIENT_STATE n=%u seq=%d loaded=%u phase=%u pending=%d transition=%d flag50=%u bankpublished=%u loopphase=%u primary=%d/%d program11=%d/%u effect=%d/%d loader=%d\n",snapshot,seq?seq->last_value:-1,seq?seq->loaded:0,seq?seq->start_phase:0,seq?seq->pending_selection:-1,seq?seq->transition_state:-1,seq?seq->flag_50:0,seq?seq->bank_published:0,seq?seq->loop_effect_phase:0,primary,sample,q,queued,effect?effect->state:-1,effect?effect->bank_slot:-1,s->inherited.loader.active);
 for(unsigned i=0;i<24;i++){struct ssx3_high_stream *stream=s->process->high_streams.slots[i];if(!stream)continue;
  int32_t handle=stream->tracks&&stream->track_count?stream->tracks[0].handle:-1;
  struct ssx3_audio_voice_group *voice=handle>=0?ssx3_audio_voice_pool_lookup(s->process->device.tick.pool,(uint32_t)handle):NULL;
  fprintf(stderr,"AUDIO46_AMBIENT_STREAM n=%u slot=%u manual=%u tracks=%zu handle=%d low=%d instrument=%d status=%d finished=%d bank=%d ready=%u stopped=%u gain=%g volume=%d position=%u last=%g\n",snapshot,i,stream->manual,stream->track_count,handle,stream->low_handle,stream->second_handle,stream->status,stream->finished,voice?voice->bank_slot:-1,voice?voice->mixer_ready:0,voice?voice->stopped:0,voice?voice->source_amplitude:0.0,voice?voice->event_volume_q16:0,voice?voice->rate[0].source_position:0,voice?voice->component[0].last_sample:0.0);
 }
 for(unsigned i=0;i<24;i++){struct ssx3_manual_stream_event *v=&s->process->manual_events.slots[i];if(v->stream_handle>=0)fprintf(stderr,"AUDIO46_AMBIENT_MAPPING n=%u slot=%u stream=%d key=%d bank=%d enabled=%d\n",snapshot,i,v->stream_handle,v->key,v->bank_handle,v->enabled);}
}
static int audio46_scene11_cycle(struct player_speech_fixture *f,struct ssx3_player *p,const struct ssx3_scene_setting_record *entry,const struct ssx3_scene_setting_record *exit_record,const struct ssx3_scene_setting_record *marker,uint32_t *music_voice)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_sound_clock *clock=&s->inherited.clock;
 struct ssx3_native_game_process_context *g=ssx3_native_game_process_current();if(!g||!music_voice)return EINVAL;
 if(g->game_mode.selection.event>=6&&g->game_mode.selection.event<=11)return ENOTSUP;
 if(!s->finish_dj.initialized||!s->music.playlist_enabled||!s->music.current_sequence)return ENODATA;
 int expect_speech=!ssx3_native_float_equal(s->settings.values[2].requested,0.0f);
 double deadline=active_draw_time()+25.0;int e=audio46_scene11_drain(f,deadline);if(e)return e;
 if(s->gameplay_marker_5e4c==11){e=audio46_scene11_call(f,p,marker,deadline);if(e)return e;e=audio46_scene11_drain(f,deadline);if(e)return e;}
 e=audio46_scene11_call(f,p,exit_record,deadline);if(e)return e;
 if(!s->spatial_music_pending_5e2c||s->gameplay_marker_5e4c==11)return ENODATA;
 e=ssx3_native_audio_actor_lock(clock->actor);if(e)return e;
 unsigned before=0,after=0;int speech_slot=-1,music_slot=-1;struct ssx3_sound_sequence *initial=s->music.current_sequence;
 e=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,11,&before);
 if(!e)e=audio46_scene_call(s,p,entry);
 if(!e)e=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,11,&after);
 for(unsigned i=0;!e&&i<48;i++){struct ssx3_sound_clock_entry *q=&clock->entries[i];
  if(ssx3_sound_gameplay_scene11_timer(s,q)){if(speech_slot>=0)e=EIO;else speech_slot=(int)i;}
  if(ssx3_sound_script_music_scene11_timer(s,q)){if(music_slot>=0)e=EIO;else music_slot=(int)i;}}
 if(!e&&((after<=before&&initial->pending_selection!=11)||speech_slot<0||music_slot<0||s->gameplay_marker_5e4c!=11||s->spatial_music_pending_5e2c||
    clock->entries[speech_slot].payload[1]!=(s->finish_dj.initialized?1:0)||clock->entries[music_slot].payload[1]!=(s->settings.secondary_enabled?1:0)))e=EIO;
 if(!e)e=audio46_scene_call(s,p,entry);
 if(!e){unsigned repeat=0;e=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,11,&repeat);if(!e&&(repeat!=after||(initial->pending_selection!=-1&&initial->pending_selection!=11)))e=EIO;
  if(!e&&(!ssx3_sound_gameplay_scene11_timer(s,&clock->entries[speech_slot])||!ssx3_sound_script_music_scene11_timer(s,&clock->entries[music_slot])))e=EIO;}
 int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!e)e=unlock;if(e)return e;
 double diagnostic_next=active_draw_time();unsigned snapshots=0;
 uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks),speech_handle=UINT32_MAX;int speech_pcm=0,music_pcm=0,speech_done=0,music_done=0,declined=0,stopped=0,payload_seen=0;
 while(active_draw_time()<deadline){e=active_draw_pump(f);if(e)return e;uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
  if(now!=tick){tick=now;e=audio46_scene11_soundframe(f,deadline);if(e)return e;}
  e=ssx3_native_audio_actor_lock(clock->actor);if(e)return e;
  if(snapshots<4&&active_draw_time()>=diagnostic_next){audio46_scene11_snapshot(s,snapshots++);diagnostic_next=active_draw_time()+1.0;}
  if(!ssx3_sound_gameplay_scene11_timer(s,&clock->entries[speech_slot]))speech_done=1;
  if(!ssx3_sound_script_music_scene11_timer(s,&clock->entries[music_slot]))music_done=1;
  if(speech_done&&expect_speech){struct ssx3_native_music_voice_gain_snapshot v={0};int x=ssx3_sound_speech_first_category_gain(&s->speech,10,&v);
   if(!x&&v.playing&&v.amplitude>0.0f&&isfinite(v.decoded_sample)&&v.decoded_sample!=0.0f){speech_pcm=1;speech_handle=v.handle;}
   if(x&&x!=ENODATA&&x!=EBUSY)e=x;}
  if(!music_done&&clock->entries[music_slot].remaining<=0&&!clock->dispatch_depth&&!clock->entries[music_slot].callback_pending&&!s->spatial_music_flag_5e2d)declined=1;
  if(!music_done&&s->music.current_sequence==initial&&audio46_scene11_manual_pcm(s,music_voice))music_pcm=1;
  if(!music_done&&s->music.current_sequence==initial){unsigned queued=0;int x=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,11,&queued);
   if(!x&&!queued){int32_t low=-1,sample=-1;x=ssx3_native_sound_sequence_primary_sample(s->process->sequence_players,&sample);
    if(!x)x=ssx3_native_sound_sequence_primary_stream(s->process->sequence_players,&low);
    if(!x){struct ssx3_native_music_voice_gain_snapshot v={0};x=ssx3_audio_stream_live_gain(s->process->device.stream_registry,low,&v);
     if(!x&&sample>=0&&v.playing&&v.amplitude>0.0f&&isfinite(v.decoded_sample)&&v.decoded_sample!=0.0f){music_pcm=1;*music_voice=v.handle;}}
   }if(x&&x!=ENODATA&&x!=EBUSY)e=x;}
  int consumed=music_done&&!s->spatial_music_flag_5e2d&&!s->script_music.consuming;
  if(speech_done&&s->startgate_music_sed==1)payload_seen=1;
  unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!e)e=unlock;if(e)return e;
  if(declined&&music_pcm&&!stopped){e=audio46_music_stop(f);if(e)return e;stopped=1;}
  if(speech_done&&consumed&&(!expect_speech||speech_pcm)&&music_pcm&&payload_seen){
   fprintf(stderr,"AUDIO46_SCENE11_CYCLE actual_timers=1500_2000 speech_voice=%u music_voice=%u speech_expected=%d speech_PCM=%d declined=%d real_stop=%d event4_payload=1 code4_consumed=1 duplicate_suppressed=1\n",speech_handle,*music_voice,expect_speech,speech_pcm,declined,stopped);return 0;}
 }
 fprintf(stderr,"AUDIO46_SCENE11_STOP speech_timer=%d music_timer=%d speech_pcm=%d music_pcm=%d flag=%u consuming=%u secondary=%u\n",speech_done,music_done,speech_pcm,music_pcm,s->spatial_music_flag_5e2d,s->script_music.consuming,s->settings.secondary_enabled);return ETIMEDOUT;
}
static int audio46_scene11_probe(struct player_speech_fixture *f,struct ssx3_player *p,uint32_t *handle)
{
 const char *path=getenv("SSX3_NATIVE_TEST_AUDIO46_SCENE11_RECORD"),*other=getenv("SSX3_NATIVE_TEST_AUDIO46_SCENE13_RECORD");
 struct ssx3_scene_setting_channels a={0},b={0};const struct ssx3_scene_setting_record *entry=NULL,*marker=NULL,*exit_record=NULL;
 int e=audio46_scene11_record(path,11,1,&a,&entry);if(!e)e=audio46_scene_record(a.channels[0],-1,0,0,&exit_record);
 if(!e)e=audio46_scene11_record(other,13,3,&b,&marker);
 if(!e)for(unsigned i=0;i<2;i++){e=audio46_scene11_cycle(f,p,entry,exit_record,marker,handle);if(e)break;}
 ssx3_scene_setting_channels_close(&b);ssx3_scene_setting_channels_close(&a);
 if(!e)fprintf(stderr,"AUDIO46_SCENE11_PASS original_group109_record527_entry1 original_group2_record1204_entry3 two_real_cycles\n");return e;
}
