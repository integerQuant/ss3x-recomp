#include "physics/sound_player_finish.h"
static int audio46_scene_marker_wait(struct player_speech_fixture *f,double deadline,uint32_t first_event,uint32_t second_event,uint32_t previous_track,uint32_t *last_track)
{
 struct ssx3_native_sound_context *s=f->sound;uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);int first_pcm=!first_event,second_pcm=!second_event;uint32_t first_voice=0,second_voice=0;
 while(active_draw_time()<deadline){int e=active_draw_pump(f);if(e)return e;uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);if(now==tick)continue;tick=now;
  e=audio46_scene11_soundframe(f,deadline);if(e)return e;e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
  struct ssx3_audio_stream_query_result tracks={0};e=ssx3_sound_streams_query(&s->streams,0,&tracks);int busy=tracks.active_tracks||s->speech.play_in_progress||s->speech.update_in_progress||s->process->speech_schedule.dispatch.selected_count||s->finish_dispatch.active;
  for(unsigned i=0;i<13;i++)busy|=s->speech.pending_actions[i];
  for(unsigned i=0;i<10;i++)busy|=s->speech.timers[i].active;
  for(unsigned i=0;i<16;i++)busy|=s->process->speech_schedule.pending[i].active;
  uint32_t event=s->process->speech_schedule.previous_event[0];struct ssx3_native_music_voice_gain_snapshot voice={0};
  struct ssx3_audio_track_query_result current={0};if(!e&&tracks.active_tracks)e=ssx3_sound_streams_track_query(&s->streams,0,(int32_t)tracks.first_track_handle,&current);
  int x=ssx3_sound_speech_first_category_gain(&s->speech,10,&voice);
  if(!x&&tracks.active_tracks&&current.state==2&&tracks.first_track_handle!=previous_track&&voice.playing&&voice.amplitude>0.0f&&isfinite(voice.decoded_sample)&&voice.decoded_sample!=0.0f){
   if(event==first_event){first_pcm=1;first_voice=voice.handle;if(last_track)*last_track=tracks.first_track_handle;}if(event==second_event){second_pcm=1;second_voice=voice.handle;if(last_track)*last_track=tracks.first_track_handle;}}
  if(x&&x!=ENODATA&&x!=EBUSY&&!e)e=x;
  int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);if(!e)e=unlock;if(e)return e;
  if(!busy&&first_pcm&&second_pcm){fprintf(stderr,"AUDIO46_SCENE_CUE_PCM event=%08x voice=%u event2=%08x voice2=%u track=%u retired=1\n",first_event,first_voice,second_event,second_voice,last_track?*last_track:UINT32_MAX);return 0;}
 }
 fprintf(stderr,"AUDIO46_SCENE_CUE_STOP first=%08x/%d second=%08x/%d previous=%08x\n",first_event,first_pcm,second_event,second_pcm,s->process->speech_schedule.previous_event[0]);return ETIMEDOUT;
}
static int audio46_scene_marker_first_pcm(struct player_speech_fixture *f,uint32_t event,double deadline,uint32_t previous_track,uint32_t *new_track)
{
 struct ssx3_native_sound_context *s=f->sound;int seen=0;uint32_t handle=0,tick=atomic_load(&s->process->callbacks->elapsed_ticks);
 while(active_draw_time()<deadline){int e=active_draw_pump(f);if(e)return e;
  uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
  if(!seen&&now!=tick){tick=now;e=audio46_scene11_soundframe(f,deadline);if(e)return e;}
  e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
  struct ssx3_audio_stream_query_result tracks={0};e=ssx3_sound_streams_query(&s->streams,0,&tracks);
  struct ssx3_audio_track_query_result current={0};if(!e&&tracks.active_tracks)e=ssx3_sound_streams_track_query(&s->streams,0,(int32_t)tracks.first_track_handle,&current);
  struct ssx3_native_music_voice_gain_snapshot voice={0};int x=ssx3_sound_speech_first_category_gain(&s->speech,10,&voice);
  int pcm=!e&&tracks.active_tracks&&current.state==2&&tracks.first_track_handle!=previous_track&&!x&&s->process->speech_schedule.previous_event[0]==event&&voice.playing&&voice.amplitude>0.0f&&isfinite(voice.decoded_sample)&&voice.decoded_sample!=0.0f;
  if(pcm&&!seen){seen=1;handle=voice.handle;*new_track=tracks.first_track_handle;}
  int finished=0;if(seen&&!e){struct ssx3_audio_track_query_result ended={0};e=ssx3_sound_streams_track_query(&s->streams,0,(int32_t)*new_track,&ended);
   if(e==EBUSY)e=0;else if(!e)finished=ended.state==3||ended.game_result<0;}
  int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);if(e)return e;if(unlock)return unlock;if(x&&x!=ENODATA&&x!=EBUSY)return x;
  if(finished){fprintf(stderr,"AUDIO46_SCENE_FIRST_PCM event=%08x track=%u voice=%u retired=1\n",event,*new_track,handle);return 0;}
 }
 fprintf(stderr,"AUDIO46_SCENE_FIRST_STOP event=%08x seen=%d previous=%08x pending0=%u dispatch=%u/%u\n",event,seen,s->process->speech_schedule.previous_event[0],s->speech.pending_actions[0],s->process->speech_schedule.dispatch.selected_count,s->process->speech_schedule.dispatch.request_count);return ETIMEDOUT;
}
static int audio46_scene_marker_probe(struct player_speech_fixture *f,struct ssx3_player *p)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_scene_setting_channels a={0},b={0};const struct ssx3_scene_setting_record *r[5]={0};
 const char *path=ssx3_test_path("SSX3_NATIVE_TEST_AUDIO46_SCENE13_RECORD"),*other=ssx3_test_path("SSX3_NATIVE_TEST_AUDIO46_SCENE17_RECORD");
 int e=audio46_scene11_record(path,13,3,&a,&r[0]);if(!e)e=audio46_scene_record(a.channels[0],0,14,1,&r[1]);
 if(!e)e=audio46_scene_record(a.channels[0],0,15,1,&r[2]);if(!e)e=audio46_scene_record(a.channels[0],0,16,1,&r[3]);
 if(!e)e=audio46_scene11_record(other,17,1,&b,&r[4]);
 int32_t old=mode->selection.course,course[2]={-1,-1};int native=0,changed=0;
 for(int32_t i=0;i<23;i++){if(mode->map_catalog.course_id[i]==17)course[0]=i;if(mode->map_catalog.course_id[i]==18)course[1]=i;}
 if(!e&&(course[0]<0||course[1]<0||mode->selection.event>=6&&mode->selection.event<=11||!s->music.current_sequence||!s->music.current_sequence->loaded||!s->music.playlist_enabled||ssx3_native_float_equal(s->settings.values[2].requested,0.0f)))e=ENODATA;
 uint32_t last_track=UINT32_MAX;double deadline=active_draw_time()+25.0;if(!e)e=audio46_scene_marker_wait(f,deadline,0,0,last_track,NULL);
 if(!e&&s->gameplay_marker_5e4c==13){e=audio46_scene11_call(f,p,r[1],deadline);if(!e)e=audio46_scene_marker_wait(f,deadline,0,0,last_track,NULL);}
 for(unsigned step=0;!e&&step<6;step++){unsigned i=step==5?0:step;unsigned pass=step==5;
  deadline=active_draw_time()+25.0;e=audio46_scene_marker_wait(f,deadline,0,0,last_track,NULL);if(e)break;
  struct ssx3_audio_stream_query_result before={0};e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)break;
  e=ssx3_sound_streams_query(&s->streams,0,&before);int preunlock=ssx3_native_audio_actor_unlock(s->settings.actor);if(!e)e=preunlock;if(e)break;if(before.active_tracks){e=EBUSY;break;}
  deadline=active_draw_time()+25.0;int32_t target=course[i==4];if(!ssx3_game_services_mode_course(s->process->services,target,&native)){e=native?native:EIO;break;}changed=1;
  e=audio46_scene11_call(f,p,r[i],deadline);if(e)break;
  e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)break;
  int32_t value=(int32_t)i+13;uint32_t played=s->finish_dj.played;
  if(s->gameplay_marker_5e4c!=value||s->spatial_music_kind_5e20||s->spatial_music_value_5e24!=value||
    (i==0?!s->speech.pending_actions[3]:(!s->speech.pending_actions[5]||!s->speech.pending_actions[0]||s->finish_dj.scene_value!=value)))e=EIO;
  if(!e)e=audio46_scene_call(s,p,r[i]);
  if(!e&&((i==0&&!s->speech.pending_actions[3])||(i!=0&&(!s->speech.pending_actions[5]||!s->speech.pending_actions[0]))))e=EIO;
  int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);if(!e)e=unlock;if(e)break;
  uint32_t previous=s->process->speech_schedule.previous_event[0];e=ssx3_sound_finish_dispatch_pending(s);if(e)break;
  if(i==0){if(s->speech.pending_actions[3]||s->finish_dj.played==played){e=EIO;break;}}
  else {int mapping=0,queued=0;uint32_t mask=i==1?1u:i==2?64u:i==3?512u:4096u;
   for(unsigned j=0;j<10;j++)if(s->speech.timers[j].active&&s->speech.timers[j].event==0x20cc)mapping=1;
   for(unsigned j=0;j<16;j++){struct ssx3_speech_pending_event *q=&s->process->speech_schedule.pending[j];if(q->active&&q->request.event_id==UINT32_C(0x010020cc)&&q->request.parameter_count==3&&(uint32_t)q->request.parameters[1]==mask&&q->request.parameters[2]==3)queued=1;}
   if(!mapping||!queued||s->speech.pending_actions[5]||!s->speech.pending_actions[0]){e=ENODATA;break;}
  }
  uint32_t event=i?UINT32_C(0x010020cc):s->process->speech_schedule.previous_event[0];
  if(!i&&(event==previous||event>>24!=1)){e=ENODATA;break;}
  uint32_t first_track=UINT32_MAX;e=audio46_scene_marker_first_pcm(f,event,deadline,last_track,&first_track);if(e)break;
  last_track=first_track;deadline=active_draw_time()+25.0;e=audio46_scene_marker_wait(f,deadline,i?UINT32_C(0x010020e6):0,0,first_track,&last_track);if(!e)fprintf(stderr,"AUDIO46_SCENE_MARKER value=%d pass=%u authored_consumer=1 duplicate=1 retired=1\n",value,pass);
 }
 if(e){int done=0,x=ssx3_sound_scene18_cancel(s,&done);if(!done)goto out;
  if(s->finish_dispatch.error){done=0;x=ssx3_sound_finish_dispatch_cancel(s,&done);if(!done)goto out;}
  (void)x;
 }
 if(changed&&!ssx3_game_services_mode_course(s->process->services,old,&native)&&!e)e=native?native:EIO;
out:
 ssx3_scene_setting_channels_close(&b);ssx3_scene_setting_channels_close(&a);
 if(e)fprintf(stderr,"AUDIO46_SCENE_MARKER_STOP error=%d marker=%d dispatch=%d loans=%u\n",e,s->gameplay_marker_5e4c,s->finish_dispatch.error,f->game.players->sound_start_borrowers);
 else fprintf(stderr,"AUDIO46_SCENE_MARKER_PASS values=13_14_15_16_17 DJ13_reuse\n");return e;
}
