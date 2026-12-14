#include "audio/music/context.h"
#include "audio/banks/config_parser.h"
#include "services/io/async_file_load.h"
#include "audio/sequence/frontend_sequence.h"
#include "audio/sequence/sound_sequence.h"
#include "audio/music/voice.h"
#include "services/numeric/renderer_numeric.h"
#include <math.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
int ssx3_native_music_context_beat_remaining(struct ssx3_native_music_context *music,
 struct ssx3_audio_channel_actor *actor,uint8_t *enabled,float *remaining)
{
 if(!music||!actor||!enabled||!remaining)return EINVAL;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 *enabled=music->playlist_enabled;
 if(!*enabled)*remaining=0.0f;
 else {
  struct ssx3_sound_sequence *sequence=music->current_sequence;
  if(!sequence||sequence->music!=music||sequence->actor!=actor||!sequence->players||!sequence->song)error=ENODATA;
  else if(sequence->closing)error=EBUSY;
  else {
   float period=ssx3_native_pc24_div_store(60.0,sequence->song->bpm);
   period=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(period,1000.0f));
   int32_t elapsed=0;error=ssx3_native_sound_sequence_primary_elapsed(sequence->players,&elapsed);
   if(!error){
    float current=ssx3_native_original_i32_f32(elapsed);
    float remainder=ssx3_native_pc24_store_extended(fmod((double)current,(double)period));
    period=ssx3_native_pc24_div_store(60.0,sequence->song->bpm);
    period=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(period,1000.0f));
    *remaining=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers((double)period,(double)remainder));
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(actor);return error?error:unlock;
}
static int file_error(const struct ssx3_native_file_result *result)
{
 if(result->native_error)return result->native_error;
 switch(result->status){
 case SSX3_NATIVE_FILE_NOT_FOUND:return ENOENT;
 case SSX3_NATIVE_FILE_INVALID:case SSX3_NATIVE_FILE_PRIORITY:return EINVAL;
 case SSX3_NATIVE_FILE_UNSUPPORTED:return ENOTSUP;
 case SSX3_NATIVE_FILE_STOPPED:case SSX3_NATIVE_FILE_CANCELLED:return ECANCELED;
 default:return EIO;
 }
}
static int song_key(struct ssx3_native_music_context *owner,struct ssx3_native_music_entry *entry,
 struct ssx3_audio_config_parser *p,const char *key,size_t length)
{
 struct ssx3_native_music_song *s=entry->song;int32_t v;int e;
 if(ssx3_audio_config_equal(key,length,"TITLE"))return ssx3_audio_config_quoted(p,entry->title,sizeof entry->title);
 if(ssx3_audio_config_equal(key,length,"ARTIST"))return ssx3_audio_config_quoted(p,entry->artist,sizeof entry->artist);
 if(ssx3_audio_config_equal(key,length,"ALBUM"))return ssx3_audio_config_quoted(p,entry->album,sizeof entry->album);
 if(ssx3_audio_config_equal(key,length,"PATHDATA"))return ssx3_audio_config_quoted(p,s->path_data,sizeof s->path_data);
 if(ssx3_audio_config_equal(key,length,"MUSDATA"))return ssx3_audio_config_quoted(p,s->music_data,sizeof s->music_data);
 if(ssx3_audio_config_equal(key,length,"LOOPDATA")){
  if(s->loop_count!=0)return ERANGE;
  e=ssx3_audio_config_quoted(p,s->loop_data,sizeof s->loop_data);if(!e)++s->loop_count;return e;
 }
 if(ssx3_audio_config_equal(key,length,"BPM"))return ssx3_audio_config_float_value(p,&s->bpm);
 if(ssx3_audio_config_equal(key,length,"ADDTOFE")){e=ssx3_audio_config_integer_value(p,&v);if(!e&&v==1)++owner->frontend_count;return e;}
 if(ssx3_audio_config_equal(key,length,"CATEGORY")){
  e=ssx3_audio_config_integer_value(p,&v);if(e)return e;
  if(v<0)return ERANGE;if(v<5)entry->categories[v]=1;return 0;
 }
 struct {const char *name;int32_t *field;} values[]={
  {"BeatsPerMeasure",&s->beats_per_measure},{"MeasuresPerBar",&s->measures_per_bar},
  {"PhrasesPerBank",&s->phrases_per_bank},{"BeatsPerPhrase",&s->beats_per_phrase},
  {"PhraseAlign",&s->phrase_align},{"DelayCount",&s->delay_count},
  {"DelayFeedback",&s->delay_feedback},{"DelayTime",&s->delay_time},
  {"DelayLevel",&s->delay_level},{"Pathlevel",&s->path_level},
  {"Asynclevel",&s->async_level},{"SEDVALUE",&s->sed_value},
  {"LOWPASS",&s->low_pass},{"DUCKTOLOOPS",&s->duck_to_loops},
  {"PREVIEW",&s->preview},{"SONGBIG",&s->song_big}
 };
 for(size_t i=0;i<sizeof values/sizeof values[0];i++)
  if(ssx3_audio_config_equal(key,length,values[i].name))return ssx3_audio_config_integer_value(p,values[i].field);
 return 0;
}
int ssx3_native_music_context_open(struct ssx3_native_music_context *owner,struct ssx3_native_music_context **process_slot,struct ssx3_native_file_channel *channel,const int *live_priority)
{
 if(!owner||!process_slot||*process_slot||!channel||!live_priority||owner->started||owner->input.channel)return 0;
 owner->started=1;
 owner->channel=channel;owner->live_priority=live_priority;
 /* 103D10 publishes the one real process music owner before its buffer
  * allocation and config file operations; failure retains the same owner. */
 owner->process_slot=process_slot;*process_slot=owner;
 /* 103D1A publishes the actual 0x6400 sequence-data allocation before the
  * music.inf parser runs. It is not a whole-file replacement or a fixture. */
 owner->sequence_buffer=malloc(0x6400);
 if(!owner->sequence_buffer){owner->native_error=ENOMEM;return 0;}
 if(!ssx3_native_music_config_file_open(&owner->input,channel,live_priority)){
  owner->native_error=file_error(&owner->input.result);return 0;
 }
 /* 103C10 immediately passes the parser to 1021D0, which dereferences its
  * cursor. A zero-size / missing file leaves that cursor NULL; do not claim
  * a successfully constructed empty music owner for that input. */
 if(!owner->input.bytes){
  owner->native_error=owner->input.result.status==SSX3_NATIVE_FILE_OK&&!owner->input.result.native_error?
   ENODATA:file_error(&owner->input.result);
  return 0;
 }
 struct ssx3_audio_config_parser p={owner->input.bytes,owner->input.bytes+owner->input.length};
 const char *name;size_t length;int found;
 /* GLOBAL is scanned separately and then the source cursor is rewound. */
 while((found=ssx3_audio_config_section(&p,&name,&length))>0)if(ssx3_audio_config_equal(name,length,"GLOBAL")){
  const char *key;size_t n;
  while(ssx3_audio_config_token(&p,&key,&n))if(ssx3_audio_config_equal(key,n,"BASEPATH")){
   int e=ssx3_audio_config_quoted(&p,owner->base_path,sizeof owner->base_path);if(e){owner->native_error=e;return 0;}
  }
  break;
 }
 if(found<0){owner->native_error=EINVAL;return 0;}
 p.p=owner->input.bytes;
 while(owner->count<64&&(found=ssx3_audio_config_section(&p,&name,&length))>0){
  if(ssx3_audio_config_equal(name,length,"GLOBAL"))continue;
  if(length>=sizeof owner->entries[0].section){owner->native_error=ERANGE;return 0;}
  struct ssx3_native_music_entry *entry=&owner->entries[owner->count];
  owner->available|=UINT64_C(1)<<owner->count;
  memcpy(entry->section,name,length);entry->section[length]=0;
  entry->title[0]=entry->artist[0]=entry->album[0]=0;
  memset(entry->categories,0,sizeof entry->categories);
  entry->song=ssx3_native_music_song_create();
  if(!entry->song){owner->native_error=ENOMEM;return 0;}
  owner->owned_entries=owner->count+1;
  const char *key;size_t n;
  while(ssx3_audio_config_token(&p,&key,&n)){
   int e=song_key(owner,entry,&p,key,n);if(e){owner->native_error=e;return 0;}
  }
  ++owner->count;
 }
 if(found<0){owner->native_error=EINVAL;return 0;}
 /* 1034561 destroys the temporary 101E60 parser after construction. */
 ssx3_native_music_config_file_release_bytes(&owner->input);
 return 1;
}
int ssx3_native_music_context_close(struct ssx3_native_music_context *owner)
{
 if(!owner)return 0;
 if(owner->process_slot&&*owner->process_slot!=owner){owner->native_error=EBUSY;return 0;}
 /* Source teardown follows actual sequence stop/join. Retain the buffer if
  * its reader or selected sequence is still live. */
 if(owner->sequence_load||owner->current_sequence){owner->native_error=EBUSY;return 0;}
 if(owner->sequence_file&&!ssx3_scene_sync_close(owner->channel,owner->sequence_priority,
      &owner->sequence_file,&owner->sequence_result)){
  owner->native_error=file_error(&owner->sequence_result);return 0;
 }
 if(!ssx3_native_music_config_file_close(&owner->input)){
  owner->native_error=file_error(&owner->input.result);return 0;
 }
 for(size_t i=0;i<owner->owned_entries;i++)ssx3_native_music_song_destroy(&owner->entries[i].song);
 free(owner->sequence_path);
 free(owner->sequence_buffer);
 if(owner->process_slot)*owner->process_slot=NULL;
 memset(owner,0,sizeof *owner);return 1;
}
int ssx3_native_music_context_stop_load(struct ssx3_native_music_context *owner)
{
 if(!owner)return 0;
 owner->native_error=0;
 if(owner->sequence_load){
  int e=0;if(!ssx3_native_async_file_stop(owner->sequence_load,&e)){owner->native_error=e?e:EIO;return 0;}
  size_t bytes=0;
  int joined=ssx3_native_async_file_join(owner->sequence_load,&bytes,&owner->sequence_result);
  struct ssx3_native_file_result joined_result=owner->sequence_result;
  int closed=ssx3_native_async_file_close(&owner->sequence_load,&owner->sequence_result);
  if(!owner->sequence_load){free(owner->sequence_path);owner->sequence_path=NULL;}
  /* A stopped child can report source cancellation after it actually retires.
   * It is not an I/O completion; close must really consume its owner. */
  int cancelled=joined_result.cancelled&&!joined_result.native_error&&
   (joined_result.status==SSX3_NATIVE_FILE_CANCELLED||joined_result.status==SSX3_NATIVE_FILE_OK);
  if((!joined&&!cancelled)||(!closed&&owner->sequence_load)||
     (!closed&&!cancelled)){
   owner->native_error=joined_result.native_error?joined_result.native_error:
    owner->sequence_result.native_error?owner->sequence_result.native_error:EIO;
   if(!joined&&!cancelled)owner->sequence_result=joined_result;
   return 0;
  }
 }
 if(owner->sequence_file&&!ssx3_scene_sync_close(owner->channel,owner->sequence_priority,
      &owner->sequence_file,&owner->sequence_result)){
  owner->native_error=file_error(&owner->sequence_result);return 0;
 }
 return 1;
}
int ssx3_native_music_context_load_sequence(struct ssx3_native_music_context *owner,const char *path,uint8_t synchronous)
{
 if(!owner||!owner->channel||!owner->live_priority||!owner->sequence_buffer||!path)return 0;
 owner->native_error=0;
 /* 1893E0 publishes this backing in its live bank table. Until the real
  * unload or a native owned-copy transfer joins, it cannot be overwritten. */
 if(owner->current_sequence){owner->native_error=EBUSY;return 0;}
 if(!ssx3_native_music_context_stop_load(owner))return 0;
 if(owner->sequence_file){owner->native_error=EBUSY;return 0;}
 owner->sequence_bytes=0;owner->sequence_sync_completed=0;
 if(!synchronous){
  size_t length=strlen(path);
  if(length==SIZE_MAX){owner->native_error=EOVERFLOW;return 0;}
  owner->sequence_path=malloc(length+1);
  if(!owner->sequence_path){owner->native_error=ENOMEM;return 0;}
  memcpy(owner->sequence_path,path,length+1);
  if(!ssx3_native_async_file_start(&owner->sequence_load,owner->channel,owner->sequence_path,owner->sequence_buffer,0x6400,&owner->sequence_result)){
   if(!owner->sequence_load){free(owner->sequence_path);owner->sequence_path=NULL;}
   owner->native_error=file_error(&owner->sequence_result);return 0;
  }
  return 1;
 }
 int priority=*owner->live_priority;owner->sequence_priority=priority;
 if(!ssx3_scene_sync_read_eof_attempt(owner->channel,path,owner->sequence_buffer,0x6400,priority,
       &owner->sequence_file,&owner->sequence_result)||owner->sequence_result.status!=SSX3_NATIVE_FILE_OK||owner->sequence_result.native_error){
  owner->native_error=file_error(&owner->sequence_result);return 0;
 }
 owner->sequence_bytes=owner->sequence_result.transferred;owner->sequence_sync_completed=1;return 1;
}
int ssx3_native_music_context_sequence_ready(struct ssx3_native_music_context *owner,uint8_t synchronous)
{
 if(!owner)return 0;
 /* Original's synchronous branch is reached after its blocking 176630
  * operation; native admission requires that actual operation to have
  * completed before exposing that branch. */
 if(synchronous)return owner->sequence_sync_completed!=0;
 if(!owner->sequence_load)return 0;
 int ready=0;
 int error=ssx3_native_async_file_poll(owner->sequence_load,&ready,&owner->sequence_result);
 if(error){owner->native_error=error;return 0;}
 return ready;
}
int ssx3_native_music_context_sequence_data(struct ssx3_native_music_context *owner,const unsigned char **data,size_t *length)
{
 if(!owner||!data||!length||!owner->sequence_buffer)return 0;
 if(owner->sequence_load){
  if(!ssx3_native_async_file_is_done(owner->sequence_load)||
     !ssx3_native_async_file_can_publish(owner->sequence_load))return 0;
  if(!ssx3_native_async_file_join(owner->sequence_load,&owner->sequence_bytes,&owner->sequence_result)){
   owner->native_error=file_error(&owner->sequence_result);return 0;
  }
 }
 if(!owner->sequence_load&&!owner->sequence_sync_completed)return 0;
 *data=owner->sequence_buffer;*length=owner->sequence_bytes;return 1;
}
