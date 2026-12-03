#include "native_sound_gameplay_mode.h"
#include "native_sound_countdown_music.h"
#include "native_frontend_sequence.h"

static int audio46_ambient_records(const char *path,struct ssx3_scene_setting_channels *channels,const struct ssx3_scene_setting_record **a,const struct ssx3_scene_setting_record **b)
{
 if(!path||!*path||!channels||!a||!b)return EINVAL;
 FILE *file=fopen(path,"rb");if(!file)return errno?errno:ENOENT;
 int e=0;if(fseek(file,0,SEEK_END))e=errno?errno:EIO;long size=e?-1:ftell(file);
 if(!e&&(size<=0||size>8*1024*1024))e=ERANGE;if(!e&&fseek(file,0,SEEK_SET))e=errno?errno:EIO;
 uint8_t *bytes=NULL;if(!e){bytes=malloc((size_t)size);if(!bytes)e=ENOMEM;}
 if(!e&&fread(bytes,1,(size_t)size,file)!=(size_t)size)e=ferror(file)?EIO:ENODATA;
 if(fclose(file)&&!e)e=errno?errno:EIO;
 if(!e&&!ssx3_scene_setting_channels_open(channels,bytes,(size_t)size))e=EINVAL;free(bytes);
 if(e)return e;if(channels->count<=2||!channels->channels[2])return ENODATA;
 const struct ssx3_scene_setting_asset *asset=channels->channels[2];
 if(!asset->opened||!asset->layer.map)return ENODATA;
 for(size_t i=0;i<asset->record_count;i++){const struct ssx3_scene_setting_record *r=&asset->records[i];
  if(r->kind!=2||!r->valid)continue;
  if(asset->layer.map->outside_index!=(int32_t)i&&!audio46_setting_used(asset->layer.map->root,(int32_t)i,0))continue;
  if(r->sound_pair[0]==31&&!*a)*a=r;if(r->sound_pair[0]==32&&!*b)*b=r;
 }
 return 0;
}
static int audio46_ambient_call(struct player_speech_fixture *f,struct ssx3_player *player,const struct ssx3_scene_setting_record *record)
{
 struct ssx3_sound_spatial_value v={{record->sound_pair[0],record->sound_pair[0]},{record->sound_pair[1],record->sound_pair[1]}};
 double deadline=active_draw_time()+20.0;int e=0,done=0;
 do{e=ssx3_sound_scene_alternate(f->sound,player,&v,&done);if(done||e!=EBUSY)break;e=active_draw_pump(f);if(e)break;}while(active_draw_time()<deadline);
 return e?e:done?0:ETIMEDOUT;
}
static int audio46_ambient_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_player *player=NULL;struct ssx3_sound_spatial_value ignored={0};
 struct ssx3_scene_setting_channels records[2]={{0}},scenes[2]={{0}};const struct ssx3_scene_setting_record *entry=NULL,*exit_record=NULL,*marker=NULL;const struct ssx3_scene_setting_record *a=NULL,*b=NULL;
 const char *stage="original records";int first=0,e=0,done=0,changed=0;int32_t oldmode=s->settings.output_mode;uint32_t oldvoice=UINT32_MAX;
 const char *path=getenv("SSX3_NATIVE_TEST_AUDIO46_ALT_RECORD"),*path2=getenv("SSX3_NATIVE_TEST_AUDIO46_ALT_RECORD2");
 if(!f->game.replay||f->game.replay->state!=11||oldmode==2)return ENODATA;
 e=audio46_scene18_selected(f,&player,&ignored);if(e)return e;
 e=audio46_ambient_records(path,&records[0],&a,&b);if(e)goto done;
 if((!a||!b)&&path2&&*path2){e=audio46_ambient_records(path2,&records[1],&a,&b);if(e)goto done;}
 e=audio46_scene11_record(path,11,1,&scenes[0],&entry);if(e)goto done;
 e=audio46_scene_record(scenes[0].channels[0],-1,0,0,&exit_record);if(e)goto done;
 e=audio46_scene11_record(getenv("SSX3_NATIVE_TEST_AUDIO46_SCENE13_RECORD"),13,3,&scenes[1],&marker);if(e)goto done;
 if(!a||!b||a!=&records[0].channels[2]->records[0]||!records[1].channels||
    b!=&records[1].channels[2]->records[0]){e=ENODATA;goto done;}
 double deadline=active_draw_time()+20.0;
 do{e=audio46_countdown_wscript(f,deadline);if(e)goto done;
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
 }while(f->world_scripts.event_count||f->world_scripts.mission_frame.active||f->world_scripts.frame_transition);
 stage="retire previous music before World buffers";e=audio46_music_stop(f);if(e)goto done;
 stage="real World fixed buffers";e=ssx3_native_sound_context_prepare_world_buffers(s);if(e)goto done;
 if(s->world_buffer_stage!=2||s->inherited.effects.count<=12||s->inherited.effects.states[12].mode!=1||!s->inherited.effects.states[12].mode1_buffer){e=ENODATA;goto done;}
 fprintf(stderr,"AUDIO46_AMBIENT_WORLD_BUFFERS actual_10A4FE_10A518 slot12_mode1=1\n");
 stage="output mode2";struct ssx3_sound_gameplay_mode_op mode={0};deadline=active_draw_time()+20.0;
 do{e=ssx3_sound_gameplay_set_output_mode(s,&mode,2,&done);changed=s->settings.output_mode==2;
  if(done||e!=EBUSY)break;e=active_draw_pump(f);if(e)break;}while(active_draw_time()<deadline);
 if(e||!done){if(!e)e=ETIMEDOUT;goto done;}
 for(unsigned i=0;i<3;i++){const struct ssx3_scene_setting_record *r=i%2? a:b;int32_t value=r->sound_pair[0]==31?101:102;
  stage="alternate loader";e=audio46_ambient_call(f,player,r);if(e)goto done;
  struct ssx3_sound_sequence *seq=s->music.current_sequence;
  if(!seq||seq->last_value!=value||!seq->flag_50||seq->flag_51||!s->stream_volume_enabled||s->settings.output_mode!=2){e=EIO;goto done;}
  if(oldvoice!=UINT32_MAX){e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)goto done;
   int live=audio46_scene11_voice_live(s,oldvoice);
   int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(unlock){e=unlock;goto done;}if(live){e=EBUSY;goto done;}}
  struct ssx3_sound_sequence *same=seq;e=audio46_ambient_call(f,player,r);if(e||s->music.current_sequence!=same){if(!e)e=EIO;goto done;}
  stage="ambient scene11";uint32_t voice=UINT32_MAX;e=audio46_scene11_cycle(f,player,entry,exit_record,marker,&voice);if(e)goto done;oldvoice=voice;
  fprintf(stderr,"AUDIO46_AMBIENT_METHOD record=%d value=%d real_PCM=1 duplicate_suppressed=1\n",r->sound_pair[0],value);
 }
done:
 first=e;
 if(first){int events_done=0,music_done=0;deadline=active_draw_time()+20.0;
  while(!events_done||!music_done){int x=0;
   if(!events_done){x=ssx3_sound_gameplay_events_cancel(s,&events_done);if(x&&x!=EBUSY&&!first)first=x;}
   if(events_done&&!music_done){x=ssx3_sound_gameplay_pending_music_abort(s,&music_done);if(x&&x!=EBUSY&&!first)first=x;}
   if(events_done&&music_done)break;
   if(x&&x!=EBUSY)goto out;
   x=active_draw_pump(f);if(x||active_draw_time()>deadline)goto out;
  }
 }
 if(s->countdown_one.stage){int retired=0,x=ssx3_sound_countdown_music_one_abort(s,&retired);if((x||!retired)&&!first)first=x?x:EBUSY;if(!retired)goto out;}
 if(changed){struct ssx3_sound_gameplay_mode_op restore={0};int complete=0;deadline=active_draw_time()+20.0;
  do{int x=ssx3_sound_gameplay_set_output_mode(s,&restore,oldmode,&complete);if(complete||x!=EBUSY){if(x&&!first)first=x;break;}
   x=active_draw_pump(f);if(x){if(!first)first=x;break;}if(active_draw_time()>deadline){if(!first)first=ETIMEDOUT;break;}
  }while(1);if(!complete&&!first)first=EBUSY;}
 if(changed&&!first&&oldvoice!=UINT32_MAX){int lock=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(lock)first=lock;
  else {int live=audio46_scene11_voice_live(s,oldvoice);
   int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(unlock)first=unlock;else if(live)first=EBUSY;}}
 if(!first){stage="restored audible scene11";uint32_t voice=UINT32_MAX;
  if(ssx3_native_float_equal(s->settings.values[2].requested,0.0f))first=ENODATA;
  else for(unsigned i=0;i<2;i++){int x=audio46_scene11_cycle(f,player,entry,exit_record,marker,&voice);if(x){first=x;break;}}
  if(!first)fprintf(stderr,"AUDIO46_SCENE11_PASS restored_mode=%d two_audible_speech_and_music_cycles=1\n",oldmode);
 }
out:
 ssx3_scene_setting_channels_close(&scenes[1]);ssx3_scene_setting_channels_close(&scenes[0]);
 ssx3_scene_setting_channels_close(&records[1]);ssx3_scene_setting_channels_close(&records[0]);
 if(first)fprintf(stderr,"AUDIO46_AMBIENT_STOP error=%d mode=%d stage=%s loader=%u DJ=%g\n",first,s->settings.output_mode,stage,s->countdown_one.stage,(double)s->settings.values[2].requested);
 else fprintf(stderr,"AUDIO46_AMBIENT_PASS Replay11 real_10DBA0_source_gate original_channel2_records31_32 real_Amb_PCM reuse mode_restored=1\n");
 return first;
}
