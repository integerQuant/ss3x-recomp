#include "native_scene_setting_world.h"
#include "native_scene_setting_channels.h"
#include "native_scene_setting_map.h"
#include "native_gameplay_world.h"
#include "native_sound_scene_consumers.h"
#include "native_sound_sequence.h"

static int audio46_setting_used(const struct ssx3_scene_setting_map_node *node,int32_t index,unsigned depth)
{
 if(!node||depth>64)return 0;if(!node->branch)return node->value.index==index;
 for(unsigned i=0;i<4;i++)if(audio46_setting_used(node->value.child[i],index,depth+1))return 1;
 return 0;
}
static int audio46_scene_record(const struct ssx3_scene_setting_asset *asset,int32_t kind,int32_t value,int match,const struct ssx3_scene_setting_record **out)
{
 if(!asset||!asset->opened||!asset->layer.map||!out)return ENODATA;
 for(size_t i=0;i<asset->record_count;i++){
  const struct ssx3_scene_setting_record *r=&asset->records[i];
  if(r->kind||!r->valid||r->sound_pair[0]!=kind||(match&&r->sound_pair[1]!=value))continue;
  if(asset->layer.map->outside_index!=(int32_t)i&&!audio46_setting_used(asset->layer.map->root,(int32_t)i,0))continue;
  *out=r;return 0;
 }
 return ENODATA;
}
static int audio46_scene_call(struct ssx3_native_sound_context *s,struct ssx3_player *p,const struct ssx3_scene_setting_record *r)
{
 struct ssx3_sound_spatial_value v={{r->sound_pair[0],r->sound_pair[0]},{r->sound_pair[1],r->sound_pair[1]}};
 int done=0,e=ssx3_sound_scene_music(s,p,&v,&done);return e?e:(done?0:EBUSY);
}
static int audio46_scene_consume(struct player_speech_fixture *f,uint32_t program,uint32_t *handle)
{
 struct ssx3_native_sound_context *s=f->sound;double deadline=active_draw_time()+10.0;int pcm=0;int32_t sample=-1;uint32_t voice=0;if(!handle)return EINVAL;
 for(;;){int e=active_draw_pump(f);if(e)return e;pcm=0;
  e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
  unsigned queued=0;e=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,program,&queued);
  if(!e){int x=ssx3_native_sound_sequence_primary_sample(s->process->sequence_players,&sample);if(x&&x!=ENODATA&&x!=EBUSY)e=x;}
  int32_t low=-1;if(!e){int x=ssx3_native_sound_sequence_primary_stream(s->process->sequence_players,&low);
   if(!x){struct ssx3_native_music_voice_gain_snapshot v={0};x=ssx3_audio_stream_live_gain(s->process->device.stream_registry,low,&v);
    if(!x&&v.playing&&v.amplitude>0.0f&&isfinite(v.decoded_sample)&&v.decoded_sample!=0.0f){pcm=1;voice=v.handle;}}
   if(x&&x!=ENODATA&&x!=EBUSY)e=x;}
  int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(!e)e=unlock;if(e)return e;
  if(!queued&&pcm&&sample>=0){*handle=voice;fprintf(stderr,"AUDIO46_SCENE_PROGRAM_CONSUMED program=%u sample=%d voice=%u actual_PCM=1\n",program,sample,voice);return 0;}if(active_draw_time()>=deadline)return ETIMEDOUT;
  struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL))return errno;
 }
}
static int audio46_scene_42_method(struct player_speech_fixture *f,const char *path,struct ssx3_player *p,uint32_t *handle)
{
 if(!path||!*path)return ENODATA;FILE *file=fopen(path,"rb");if(!file)return errno?errno:ENOENT;
 int e=0;if(fseek(file,0,SEEK_END))e=errno?errno:EIO;long size=e?-1:ftell(file);
 if(!e&&(size<=0||size>8*1024*1024))e=ERANGE;
 if(!e&&fseek(file,0,SEEK_SET))e=errno?errno:EIO;
 uint8_t *bytes=NULL;if(!e){bytes=malloc((size_t)size);if(!bytes)e=ENOMEM;}
 if(!e&&fread(bytes,1,(size_t)size,file)!=(size_t)size)e=ferror(file)?EIO:ENODATA;
 if(fclose(file)&&!e)e=errno?errno:EIO;
 struct ssx3_scene_setting_channels settings={0};
 if(!e&&!ssx3_scene_setting_channels_open(&settings,bytes,(size_t)size))e=EINVAL;
 free(bytes);
 const struct ssx3_scene_setting_record *record=NULL;
 if(!e&&(settings.count<1||!settings.channels[0]))e=ENODATA;
 if(!e)e=audio46_scene_record(settings.channels[0],0,42,1,&record);
 if(!e&&(settings.channels[0]->record_count<=4||record!=&settings.channels[0]->records[4]))e=ENODATA;
 struct ssx3_native_sound_context *s=f->sound;unsigned before=0,after=0;
 if(!e){e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);
  if(!e){e=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,42,&before);
   if(!e)e=audio46_scene_call(s,p,record);
   if(!e)e=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,42,&after);
   if(!e&&after<=before)e=EIO;
   int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(!e)e=unlock;}}
 if(!e)e=audio46_scene_consume(f,42,handle);
 ssx3_scene_setting_channels_close(&settings);
 if(!e)fprintf(stderr,"AUDIO46_SCENE42_METHOD original_group22_record6008_entry4 actual_program_consumed_live_PCM\n");
 return e;
}
#include "player_audio46_scene11_probe.inc"
#include "player_audio46_scene13_17_probe.inc"
static int audio46_scene_independent_probe(struct player_speech_fixture *f,uint32_t *handle)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_scene_setting_world *w=f->game.world?f->game.world->light_settings:NULL;
 if(!w||!w->layers||w->current_layer>=w->layer_count)return ENODATA;
 const struct ssx3_scene_setting_world_layer *l=&w->layers[w->current_layer];
 if(l->kind!=3||!l->channels||!l->channel_capacity||!l->channels[0])return ENODATA;
 const struct ssx3_scene_setting_asset *a=l->channels[0];const struct ssx3_scene_setting_record *enter=NULL,*leave=NULL,*exit_record=NULL;
 int e=audio46_scene_record(a,-1,0,0,&exit_record);if(e)return e;
 for(size_t i=0;i<a->record_count;i++){const struct ssx3_scene_setting_record *r=&a->records[i];int32_t value=r->sound_pair[1];
  if(r->kind||!r->valid||r->sound_pair[0]!=1||value<=0||value>9||s->music.active_playlist==(uint32_t)value)continue;
  if(a->layer.map->outside_index!=(int32_t)i&&!audio46_setting_used(a->layer.map->root,(int32_t)i,0))continue;
  if(!audio46_scene_record(a,2,value,1,&leave)){enter=r;break;}
 }
 if(!enter||!leave)return ENODATA;
 struct ssx3_player *p=NULL;struct ssx3_sound_spatial_value current={0};e=audio46_scene18_selected(f,&p,&current);if(e)return e;
 if(!s->music.playlist_enabled||!s->music.current_sequence||!s->music.current_sequence->loaded||s->music.current_sequence->selection_blocked||s->gameplay_music_marker!=-1||s->gameplay_scene_music_selector_5dfc||s->challenge_sequence_active||s->challenge_music_flag)return EBUSY;
 struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;
 for(unsigned cycle=0;cycle<2;cycle++){
  unsigned before=0,after=0;e=ssx3_native_audio_actor_lock(actor);if(e)return e;
  e=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,(uint32_t)enter->sound_pair[1],&before);
  if(!e)e=audio46_scene_call(s,p,enter);
  if(!e)e=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,(uint32_t)enter->sound_pair[1],&after);
  if(!e&&(after<=before||s->gameplay_music_marker!=p->selection_index||s->gameplay_scene_music_selector_5dfc!=enter->sound_pair[1]))e=EIO;
  int unlock=ssx3_native_audio_actor_unlock(actor);if(!e)e=unlock;if(e)return e;
  e=audio46_scene_consume(f,(uint32_t)enter->sound_pair[1],handle);if(e)return e;
  e=ssx3_native_audio_actor_lock(actor);if(e)return e;
  e=audio46_scene_call(s,p,leave);
  if(!e&&s->gameplay_music_counter[0]!=leave->sound_pair[1])e=EIO;
  if(!e)e=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,(uint32_t)enter->sound_pair[1]+1u,&before);
  if(!e)e=audio46_scene_call(s,p,exit_record);
  if(!e)e=ssx3_native_sound_sequence_queued_program(s->process->sequence_players,(uint32_t)enter->sound_pair[1]+1u,&after);
  if(!e&&(after<=before||s->gameplay_music_marker!=-1||s->gameplay_scene_music_selector_5dfc!=0))e=EIO;
  unlock=ssx3_native_audio_actor_unlock(actor);if(!e)e=unlock;if(e)return e;
  e=audio46_scene_consume(f,(uint32_t)enter->sound_pair[1]+1u,handle);if(e)return e;
 }
 const char *scene42=getenv("SSX3_NATIVE_TEST_AUDIO46_SCENE42_RECORD");if(scene42&&*scene42){e=audio46_scene_42_method(f,scene42,p,handle);if(e)return e;}
 const char *markers=getenv("SSX3_NATIVE_TEST_AUDIO46_SCENE17_RECORD");if(markers&&*markers){e=audio46_scene_marker_probe(f,p);if(e)return e;}
 const char *scene11=getenv("SSX3_NATIVE_TEST_AUDIO46_SCENE11_RECORD");if(scene11&&*scene11){e=audio46_scene11_probe(f,p,handle);if(e)return e;}
 fprintf(stderr,"AUDIO46_SCENE_INDEPENDENT_METHOD records=loaded_world_channel0 selection=%d cycles=2 actual_programs_consumed_live_PCM\n",enter->sound_pair[1]);return 0;
}
