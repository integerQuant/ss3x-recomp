#include "gameplay/gameplay_course.h"
#include "audio/sound_process.h"
#include "audio/sound_gameplay_events.h"
#include "physics/sound_player_finish.h"
#include "audio/sound_gameplay_queries.h"
#include "audio/sound_scene_consumers.h"
#include "audio/sound_gameplay_frame.h"
#include "audio/sound_script_music.h"
#include "audio/sound_countdown_music.h"
#include "audio/sound_startgate.h"
#include "audio/sound_startgate_speech.h"
#include "audio/sound_object_records.h"
#include "physics/sound_player_jump.h"
#include "player/player_reset.h"
#include "player/player_manager.h"
#include "player/player_lifecycle.h"
#include "gameplay/gameplay_owner.h"
#include "frontend/ui_engine.h"
#include "frontend/ui_context_lookup.h"
#include "frontend/fe_ui_context.h"
#include "audio/sound_gameplay_begin_tail.h"
#include "audio/world_audio_group.h"
#include "audio/world_audio_event.h"
#include "audio/world_audio_triggers.h"
#include "physics/sound_player_queue.h"
#include "audio/audio_output_owner.h"
#include "audio/audio_config_parser.h"
#include "services/renderer_numeric.h"
#include "services/game_services.h"
#include "services/game_configuration.h"
#include "services/process_callbacks.h"
#include "audio/speech_selection.h"
#include "audio/audio_stream_registry.h"
#include "rendering/renderer_owner.h"
#include "rendering/renderer_source.h"
#include "services/game_process_context.h"
#include "audio/audio_voice_pool.h"
#include "audio/audio_voice_pool_actor.h"
#include "audio/audio_event.h"
#include "audio/frontend_sequence.h"
#include "audio/sound_sequence.h"
#include "services/strm_owner.h"
#include "services/async_file_load.h"
#include "services/game_scheduler.h"
#include <limits.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static void retain_cancel_result(int *operation_error,int *cleanup_error,const struct ssx3_sound_cancel_outcome *out)
{
 if(out->operation_error&&!*operation_error)*operation_error=out->operation_error;
 if(out->cleanup_error&&!*cleanup_error)*cleanup_error=out->cleanup_error;
}

static int update_music_sequence(void *context)
{
 struct ssx3_native_sound_context *owner=context;
 struct ssx3_sound_sequence *sequence=owner->music.current_sequence;
 if(!sequence)return 0;
 int ready=0,error=0;
 if(!ssx3_frontend_sequence_start(sequence,&ready,&error))return error?error:EIO;
 sequence=owner->music.current_sequence;
 if(!sequence)return EFAULT;
 if(sequence->flag_50&&!ssx3_frontend_sequence_transition(sequence,&error))return error?error:EIO;
 return 0;
}

static int config_size_error(const struct ssx3_native_file_result *result)
{
 if(result->native_error)return result->native_error;
 return result->status==SSX3_NATIVE_FILE_OK||result->status==SSX3_NATIVE_FILE_NOT_FOUND||
  result->status==SSX3_NATIVE_FILE_IO?ENODATA:EIO;
}

/* 1097F0: optional playlist file existence, then the real 101E60 read and
 * ordered section-name publication. The file owner survives a failed close. */
static int load_playlist_names(struct ssx3_native_sound_context *owner,struct ssx3_native_file_channel *channel,const int *live_priority)
{
 static const char path[]="data/config/playlist.inf";
 struct ssx3_native_music_config_file *input=&owner->playlist_input;
 uint32_t size=0;struct ssx3_native_file_result info={0};
 if(!ssx3_native_file_path_info(channel,NULL,path,&size,&info)){
  if(!info.native_error&&(info.status==SSX3_NATIVE_FILE_NOT_FOUND||info.status==SSX3_NATIVE_FILE_IO))return 0;
  return info.native_error?info.native_error:EIO;
 }
 input->channel=channel;size=0;
 (void)ssx3_native_file_path_info(channel,NULL,path,&size,&input->result);
 if(!size)return config_size_error(&input->result);
 int priority=*live_priority;input->priority=priority;
 if(size>=(uint32_t)INT32_MAX||priority<=0||priority>255)return EINVAL;
 input->bytes=malloc((size_t)size+1);if(!input->bytes)return ENOMEM;
 input->length=size;
 if(!ssx3_scene_sync_config_read(channel,path,input->bytes,(size_t)size+1,size,priority,&input->file,&input->result))return input->result.native_error?input->result.native_error:EIO;
 input->bytes[size]=0;
 char *nul=memchr(input->bytes,0,input->length);if(nul)input->length=(size_t)(nul-input->bytes);
 struct ssx3_audio_config_parser parser={input->bytes,input->bytes+input->length};
 const char *name;size_t length;int found=0;
 while(owner->playlist_count<20&&(found=ssx3_audio_config_section(&parser,&name,&length))>0){
  if(length>=sizeof owner->playlist_names[0])return ERANGE;
  memcpy(owner->playlist_names[owner->playlist_count],name,length);
  owner->playlist_names[owner->playlist_count++][length]=0;
 }
 if(found<0)return EINVAL;
 ssx3_native_music_config_file_release_bytes(input);
 return 0;
}
/* 10B610 resets the current song selection, seeks the named playlist with
 * 102220's two-way substring rule, and adds matching live music entries. */
static int load_playlist_selection(struct ssx3_native_sound_context *owner,struct ssx3_native_file_channel *channel,const int *live_priority,const char *selected)
{
 static const char path[]="data/config/playlist.inf";
 struct ssx3_native_music_config_file *input=&owner->playlist_selection_input;
 owner->playlist_current=0;owner->playlist_song_count=0;
 memset(owner->playlist_category_count,0,sizeof owner->playlist_category_count);
 input->channel=channel;uint32_t size=0;(void)ssx3_native_file_path_info(channel,NULL,path,&size,&input->result);
 if(!size)return config_size_error(&input->result);
 int priority=*live_priority;input->priority=priority;
 if(size>=(uint32_t)INT32_MAX||priority<=0||priority>255)return EINVAL;
 input->bytes=malloc((size_t)size+1);if(!input->bytes)return ENOMEM;input->length=size;
 if(!ssx3_scene_sync_config_read(channel,path,input->bytes,(size_t)size+1,size,priority,&input->file,&input->result))return input->result.native_error?input->result.native_error:EIO;
 input->bytes[size]=0;char *nul=memchr(input->bytes,0,input->length);if(nul)input->length=(size_t)(nul-input->bytes);
 struct ssx3_audio_config_parser parser={input->bytes,input->bytes+input->length};
 const char *name,*key;size_t length,keylen;int found=0;
 while((found=ssx3_audio_config_section(&parser,&name,&length))>0){
  if(length>=64)return ERANGE;char section[64];memcpy(section,name,length);section[length]=0;
  if(!strstr(selected,section)&&!strstr(section,selected))continue;
  while(ssx3_audio_config_token(&parser,&key,&keylen))if(ssx3_audio_config_equal(key,keylen,"SONG")){
   char song[64];int error=ssx3_audio_config_quoted(&parser,song,sizeof song);if(error)return error;
   if(owner->playlist_song_count>=64)continue;
   for(size_t i=0;i<owner->music.count;i++)if(strstr(owner->music.entries[i].section,song)){
    owner->playlist_current|=UINT64_C(1)<<i;++owner->playlist_song_count;
    for(unsigned j=0;j<5;j++)if(owner->music.entries[i].categories[j])++owner->playlist_category_count[j];
    break;
   }
  }
  break;
 }
 if(found<0)return EINVAL;
 owner->playlist_selected=20;
 for(unsigned i=0;i<20;i++)if(!strcmp(owner->playlist_names[i],selected)){owner->playlist_selected=(int32_t)i;break;}
 owner->playlist_saved=owner->playlist_current;
 ssx3_native_music_config_file_release_bytes(input);
 return 0;
}
/* 10B610 changes the real live playlist. Source owns its mutations and
 * pins the Sound context while the real file worker/callbacks run. */
int ssx3_native_sound_context_select_playlist(struct ssx3_native_sound_context *owner,unsigned index,const int *priority)
{
 if(!owner||!owner->process||!owner->files||!priority||index>=owner->playlist_count)return EINVAL;
 if(owner->process->published!=owner||!owner->process->callbacks||!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 if(owner->source_stopped||owner->process->retiring||owner->source_executing||owner->countdown_one.stage||owner->playlist_selection_input.file||owner->playlist_selection_input.bytes)return EBUSY;
 owner->source_executing=1;
 int error=load_playlist_selection(owner,owner->files,priority,owner->playlist_names[index]);
 owner->source_executing=0;return error;
}
/* 10AB10 initializes every real mix before scanning at most 25 sections. */
int ssx3_native_sound_context_load_mix(struct ssx3_native_sound_context *owner,struct ssx3_native_file_channel *channel,const int *live_priority)
{
 static const char path[]="data/config/mix.inf";
 static const char *const keys[]={"MUSIC","DJ","PA","CHARACTER","BOARD","COLLISION","AMBIENT","ARCADESFX","ARCADESPEECH","TIME"};
 struct ssx3_native_music_config_file *input=&owner->mix_input;uint32_t size=0;
 input->channel=channel;(void)ssx3_native_file_path_info(channel,NULL,path,&size,&input->result);
 for(unsigned i=0;i<25;i++){
  owner->mixes[i].music=owner->mixes[i].dj=owner->mixes[i].pa=100;
  owner->mixes[i].character=owner->mixes[i].board=owner->mixes[i].collision=100;
  owner->mixes[i].ambient=owner->mixes[i].arcade_sfx=owner->mixes[i].arcade_speech=100;
  owner->mixes[i].seconds=0.0f;
 }
 if(!size)return config_size_error(&input->result);
 int priority=*live_priority;input->priority=priority;
 if(size>=(uint32_t)INT32_MAX||priority<=0||priority>255)return EINVAL;
 input->bytes=malloc((size_t)size+1);if(!input->bytes)return ENOMEM;input->length=size;
 if(!ssx3_scene_sync_config_read(channel,path,input->bytes,(size_t)size+1,size,priority,&input->file,&input->result))return input->result.native_error?input->result.native_error:EIO;
 input->bytes[size]=0;char *nul=memchr(input->bytes,0,input->length);if(nul)input->length=(size_t)(nul-input->bytes);
 struct ssx3_audio_config_parser parser={input->bytes,input->bytes+input->length};
 const char *name,*key;size_t length,keylen;int found=0;
 while(owner->mix_count<25&&(found=ssx3_audio_config_section(&parser,&name,&length))>0){
  size_t i=owner->mix_count;
  while(ssx3_audio_config_token(&parser,&key,&keylen)){
   for(unsigned j=0;j<10;j++)if(ssx3_audio_config_equal(key,keylen,keys[j])){
    int32_t value;int error=ssx3_audio_config_integer_value(&parser,&value);if(error)return error;
    switch(j){case 0:owner->mixes[i].music=value;break;case 1:owner->mixes[i].dj=value;break;
     case 2:owner->mixes[i].pa=value;break;case 3:owner->mixes[i].character=value;break;
     case 4:owner->mixes[i].board=value;break;case 5:owner->mixes[i].collision=value;break;
     case 6:owner->mixes[i].ambient=value;break;case 7:owner->mixes[i].arcade_sfx=value;break;
     case 8:owner->mixes[i].arcade_speech=value;break;default:
      owner->mixes[i].seconds=ssx3_native_original_div_f32(ssx3_native_original_i32_f32(value),1000.0f);break;}
    break;
   }
  }
  ++owner->mix_count;
 }
 if(found<0)return EINVAL;
 ssx3_native_music_config_file_release_bytes(input);
 return 0;
}
/* 10B780 handles only reason 3, whose current concrete 1098B0 target
 * returns without touching its argument or the published context. */
static void high_level_bank_listener(void *context,const struct ssx3_audio_bank_notification *event)
{(void)context;(void)event;}
/* The request storage is retained until its actual completion and retirement.
 * Capture the real provider transfer even if a later wait reports an error. */
static int finish_language_request(struct ssx3_native_sound_context *owner)
{
 if(!owner->language_request_live)return 0;
 int error=0;int waited=ssx3_native_file_wait(owner->files,&owner->language_request,&error);
 if(!ssx3_native_file_retire(owner->files,&owner->language_request))return error?error:EBUSY;
 owner->language_request_live=0;
 struct ssx3_native_file_request *request=&owner->language_request;
 if(request->job==SSX3_NATIVE_FILE_MOUNT_BIGF&&request->result.provider)
  owner->language_archive=request->result.provider;
 else if(request->job==SSX3_NATIVE_FILE_UNMOUNT&&!request->input.unmount.provider)
  owner->language_archive=NULL;
 if(!waited)return error?error:EIO;
 if(request->result.native_error)return request->result.native_error;
 if(request->result.status==SSX3_NATIVE_FILE_RESOURCE||request->result.status==SSX3_NATIVE_FILE_UNSUPPORTED||
    request->result.status==SSX3_NATIVE_FILE_STOPPED||request->result.status==SSX3_NATIVE_FILE_PRIORITY)return EIO;
 return 0;
}
static int retire_language_error(struct ssx3_native_sound_context *owner,int error,int *consumed_error)
{
 if(!error)return 0;
 const struct ssx3_native_file_request *request=&owner->language_request;
 if(owner->language_request_live)return error;
 /* MOUNT transfers any provider into language_archive on retirement. An
  * UNMOUNT consumes it only when retirement clears the input pointer. */
 if(request->job==SSX3_NATIVE_FILE_UNMOUNT){
  if(request->input.unmount.provider||owner->language_archive)return error;
 }else if(request->job==SSX3_NATIVE_FILE_MOUNT_BIGF){
  if(!owner->process->retirement_operation_error)owner->process->retirement_operation_error=error;return 0;
 }else return error;
 if(consumed_error&&!*consumed_error)*consumed_error=error;
 if(!owner->process->retirement_error)owner->process->retirement_error=error;
 return 0;
}
static int close_language_archive_impl(struct ssx3_native_sound_context *owner,int *consumed_error)
{
 int error=retire_language_error(owner,finish_language_request(owner),consumed_error);
 if(error)return error;
 if(!owner->language_archive)return 0;
 memset(&owner->language_request,0,sizeof owner->language_request);
 owner->language_request.job=SSX3_NATIVE_FILE_UNMOUNT;owner->language_request.priority=100;
 owner->language_request.input.unmount.provider=owner->language_archive;
 if(!ssx3_native_file_submit(owner->files,&owner->language_request))
  return owner->language_request.result.native_error?owner->language_request.result.native_error:EIO;
 owner->language_request_live=1;error=retire_language_error(owner,finish_language_request(owner),consumed_error);
 if(error)return error;
 return owner->language_archive?EIO:0;
}
static int close_language_archive(struct ssx3_native_sound_context *owner)
{return close_language_archive_impl(owner,NULL);}
/* 1194B0, constructor's false reload argument: resolve the live Source
 * configuration, then check/mount its real language archive at priority 100. */
static int initialize_language_archive(struct ssx3_native_sound_context *owner)
{
 struct ssx3_game_configuration *configuration=NULL;int error=0;
 if(!ssx3_game_services_configuration(owner->process->services,&configuration,&error))return error?error:EIO;
 if(!configuration)return EINVAL;
 unsigned language=(configuration->current.flags>>22)&7u;
 int32_t kind=language==1?2:language==2?4:language==3?8:1;
 if(owner->language==kind)return 0;
 if(owner->language_archive||owner->language_request_live)return EBUSY;
 const char *path=kind==2?"data/audio/french.big":kind==4?"data/audio/german.big":
  kind==8?"data/audio/spanish.big":"data/audio/english.big";
 uint32_t size=0;struct ssx3_native_file_result info={0};
 int exists=ssx3_native_file_path_info(owner->files,NULL,path,&size,&info);
 if(!exists&&(info.native_error||(info.status!=SSX3_NATIVE_FILE_NOT_FOUND&&info.status!=SSX3_NATIVE_FILE_IO)))return info.native_error?info.native_error:EIO;
 if(exists){
  memset(&owner->language_request,0,sizeof owner->language_request);
  owner->language_request.job=SSX3_NATIVE_FILE_MOUNT_BIGF;owner->language_request.priority=100;
  /* 175670/179FD0 retains the real archive path as the provider name;
   * 178980 compares it to the selector preceding '|'. */
  owner->language_request.input.mount.path=path;owner->language_request.input.mount.prefix=path;
  if(!ssx3_native_file_submit(owner->files,&owner->language_request))return owner->language_request.result.native_error?owner->language_request.result.native_error:EIO;
  owner->language_request_live=1;
  error=finish_language_request(owner);if(error)return error;
  /* Source ignores a completed mount failure, then records the language. */
 }
 owner->language=kind;return 0;
}
/* 1194B0: only a real language change consumes the existing speech and
 * archive owners. Committed substeps stay attached to this real owner. */
int ssx3_native_sound_context_reload_language_attempt(struct ssx3_native_sound_context *owner,int *timer_wait)
{
 if(timer_wait)*timer_wait=0;
 if(!owner||!owner->process||!owner->process->services)return EINVAL;
 struct ssx3_native_sound_process *process=owner->process;int error=0;
 if(!process->callbacks||!ssx3_process_callbacks_is_actor(process->callbacks))return EPERM;
 if(process->published!=owner||process->closing||owner->source_stopped)return EBUSY;
 struct ssx3_game_configuration *configuration=NULL;
 if(!ssx3_game_services_configuration(process->services,&configuration,&error))return error?error:EIO;
 unsigned language=(configuration->current.flags>>22)&7u;
 int32_t kind=language==1?2:language==2?4:language==3?8:1;
 if(!owner->speech_reload_active&&owner->language==kind)return 0;
 owner->speech_reload_active=1;
 if(!owner->speech_reload_phase){error=ssx3_speech_schedule_release_failed_borrow(&process->speech_schedule);if(error)return error;
  struct ssx3_sound_cancel_outcome child={0};error=ssx3_sound_speech_retire_voices_continue(&owner->speech,timer_wait,&child);
  retain_cancel_result(&process->retirement_operation_error,&process->retirement_error,&child);
  if((child.operation_error||child.cleanup_error)&&!owner->speech_reload_error)owner->speech_reload_error=child.operation_error?child.operation_error:child.cleanup_error;
  if(!child.completed)return error?error:EBUSY;owner->speech_reload_phase=1;}
 if(owner->speech_reload_phase==1){error=ssx3_speech_schedule_stop(&process->speech_schedule);if(error)return error;owner->speech_reload_phase=2;}
 if(owner->speech_reload_phase==2){ssx3_speech_events_reset(&process->speech_events);owner->speech_reload_phase=3;}
 if(owner->speech_reload_phase==3){error=ssx3_speech_banks_close(&process->speech_banks);if(error)return error;owner->speech_reload_phase=4;}
 if(owner->speech_reload_phase==4){struct ssx3_sound_cancel_outcome child={0};error=ssx3_sound_speech_release_voices_continue(&owner->speech,&child);
  retain_cancel_result(&process->retirement_operation_error,&process->retirement_error,&child);
  if((child.operation_error||child.cleanup_error)&&!owner->speech_reload_error)owner->speech_reload_error=child.operation_error?child.operation_error:child.cleanup_error;
  if(!child.completed)return error?error:EBUSY;owner->speech_reload_phase=5;}
 if(owner->speech_reload_phase==5){error=close_language_archive_impl(owner,&owner->speech_reload_error);if(error)return error;owner->speech_reload_phase=6;}
 if(owner->speech_reload_phase==6){error=initialize_language_archive(owner);if(error)return error;owner->speech_reload_phase=7;}
 if(owner->speech_reload_phase==7){error=ssx3_speech_schedule_start(&process->speech_schedule,process->callbacks,&process->speech_events,process->random);if(error)return error;owner->speech_reload_phase=8;}
 if(owner->speech_reload_phase==8){error=ssx3_speech_banks_open(&process->speech_banks);if(error)return error;owner->speech_reload_phase=9;}
 if(owner->speech_reload_phase==9){error=ssx3_sound_speech_construct_char(&owner->speech,&owner->inherited.context,&owner->streams,process->device.stream_registry,owner->files,owner->music.live_priority,&process->speech_events,&process->speech_banks,&process->speech_schedule.bank_selector,&owner->settings.effect_gains[0]);
  if(error&&!(error==ENOMEM&&!owner->speech.constructing_voice))return error;owner->speech_reload_phase=owner->speech_reload_active=0;
  error=owner->speech_reload_error;owner->speech_reload_error=0;return error;}
 return 0;
}
int ssx3_native_sound_context_reload_language(struct ssx3_native_sound_context *owner)
{return ssx3_native_sound_context_reload_language_attempt(owner,NULL);}
/* 10B2A0's mode-zero branch, following the constructor's index-zero call. */
static int default_channel_settings(struct ssx3_sound_master_settings *settings)
{
 static const unsigned indices[]={1,5,2,3,4,6,7,8,9,10};
 const uint32_t bits=0x3f68ba2fu;float value;memcpy(&value,&bits,sizeof value);
 for(unsigned i=0;i<sizeof indices/sizeof indices[0];i++){
  int error=ssx3_sound_gain_settings_set_channel(settings,indices[i],value);
  if(error)return error;
 }
 return ssx3_sound_settings_extra(settings,1);
}
static int sound_process_construct_operation(struct ssx3_native_sound_process *process,struct ssx3_process_callbacks *callbacks,struct ssx3_process_exit_callbacks *exits,struct ssx3_native_file_channel *files,struct ssx3_game_services_owner *services,struct ssx3_game_random *random,const int *priority,const ssx3_native_output_settings *output,int32_t constructor_mode)
{
 if(!process||!callbacks||!exits||!files||!services||!random||!priority||!output)return EINVAL;
 if(process->closing)return EBUSY;
 if(process->published){
  if(!process->callbacks||!ssx3_process_callbacks_is_actor(process->callbacks))return EPERM;
  return ssx3_sound_clock_register(&process->published->inherited.clock,&process->device.tick);
 }
 if(process->constructing)return EBUSY;
 struct ssx3_native_sound_context *owner=calloc(1,sizeof *owner);if(!owner)return ENOMEM;
 owner->game_audio.music=&owner->music;owner->game_audio.owner=owner;owner->game_audio.map_effect_handle=-1;
 owner->world_resource_bank[0].category=owner->world_resource_bank[1].category=-1;owner->source_5b94=-1;
 owner->metric_special_handle=-1; /* 10BB24 */
 owner->player_mode_previous_53f4=-1; /* 10BACC */
 owner->spatial_mix_index_6014=-1; /* 10BBA0 */
 owner->script_sound_active_5e14=0; /* 10BB4E */
 owner->gameplay_music_previous_song=-1; /* 10BB76: Source +5E54 */
 owner->countdown_music_enabled=1; /* 10BB54 */
 owner->startgate_first_speech=1; /* 10BAB9 */
 owner->intro_voice_available=1; /* 10BBEC, consumed by 109AB0. */
 owner->process=process;owner->files=files;owner->language=-1;owner->constructor_mode=constructor_mode;process->services=services;process->random=random;process->callbacks=callbacks;process->constructing=owner;
 int error=ssx3_sound_device_begin(&process->device,callbacks,exits,files,output);if(error)return error;
 struct ssx3_audio_channel_actor *actor=ssx3_audio_output_owner_actor(process->device.output);
 struct ssx3_audio_voice_pool *voices=ssx3_audio_output_owner_voice_pool(process->device.output);
 if(!actor||!voices)return EINVAL;
 /* 10C8F0 supplies the actual 27 effect slots and three stream slots. */
 error=ssx3_sound_inherited_construct(&owner->inherited,&process->inherited,
  ssx3_sound_device_banks(&process->device),voices,ssx3_sound_device_notifications(&process->device),27);
 if(error)return error;
 owner->inherited.owner=owner;
 owner->delayed_context_started=1;error=ssx3_sound_context_construct(&owner->delayed_context);if(error)return error;
 error=ssx3_sound_clock_bind_actor(&owner->inherited.clock,actor);if(error)return error;owner->phase=1;
 error=ssx3_sound_streams_construct(&owner->streams,3);if(error)return error;owner->phase=2;
 error=ssx3_sound_event_owner_construct(&owner->events,&process->events,&process->device.tick,&owner->inherited.clock);
 if(error)return error;owner->phase=3;
 error=ssx3_sound_midi_tick_bind(&owner->events.midi_tick,&process->device,&process->midi_generation,&process->midi_channel_cursor);if(error)return error;
 if(!ssx3_native_music_context_open(&owner->music,&process->music,files,priority))return owner->music.native_error?owner->music.native_error:EIO;
 owner->phase=4;
 error=ssx3_sound_speech_construct(&owner->speech,&process->speech);if(error)return error;owner->phase=5;
 owner->sound_handle_ring.capacity=200;
 owner->sound_handle_ring.entries=malloc(owner->sound_handle_ring.capacity*sizeof *owner->sound_handle_ring.entries);
 if(!owner->sound_handle_ring.entries)return ENOMEM;
 owner->duck_phase=1;
 error=ssx3_sound_master_settings_construct(&owner->settings,actor,&ssx3_process_sound_gain_globals,&owner->music);
 if(error)return error;
 owner->settings.music_update=update_music_sequence;owner->settings.music_update_context=owner;owner->phase=6;
 /* constructor_mode is the separate original +5E60 value. Settings'
  * conditional mode is +5C4C, initialized to zero by 10BB36; do not copy
  * the device/output selection into those later secondary-channel tests. */
 owner->finish_summary.rank=owner->finish_summary.course=-1;
 /* 1169D0(0) leaves +53E4 intact; the Sound allocation starts zeroed. */
 owner->finish_summary.last_type=0;
 owner->finish_summary.threshold=23;
 ssx3_sound_gameplay_events_initialize(&owner->gameplay_events);
 owner->finish_dj.forced=-1;owner->finish_dj.parameter=1;owner->finish_dj.initialized=1;
 owner->speech.clock=&owner->inherited.clock;owner->speech.settings=&owner->settings;
 owner->speech.inherited=&owner->inherited;owner->speech.services=services;owner->speech.sound_owner=owner;
 owner->speech.dj_monitor_seconds=&process->speech_dj_monitor_seconds;
 owner->speech.dj_monitor_target=&process->speech_dj_monitor_target;
 error=default_channel_settings(&owner->settings);if(error)return error;owner->phase=7;
 error=load_playlist_names(owner,files,priority);if(error)return error;owner->phase=8;
 error=load_playlist_selection(owner,files,priority,owner->playlist_names[0]);if(error)return error;owner->phase=9;
 error=ssx3_native_sound_context_load_mix(owner,files,priority);if(error)return error;owner->phase=10;
 error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 int added=ssx3_audio_bank_notify_add_locked(&process->device.notifications,high_level_bank_listener,process);
 if(!added)owner->bank_listener_installed=1;
 int unlock=ssx3_native_audio_actor_unlock(actor);if(unlock)return unlock;
 /* Original 190A50 does not check capacity; native full admission declines. */
 if(added)return added;owner->phase=11;
 /* 10F8C0 clears six switch bytes. 1169D0(1) resets its live selection
  * fields and retains the original category 23. */
 memset(owner->source_switches,0,sizeof owner->source_switches);
 owner->selection.active=owner->selection.queued=0;
 owner->selection.elapsed=owner->selection.remaining=0;
 owner->selection.selected=owner->selection.previous=owner->selection.pending=-1;
 owner->selection.category=23;
 error=initialize_language_archive(owner);if(error)return error;owner->phase=12;
 /* 108690 initializes 1A0160 before allocating/publishing its bank table. */
 error=ssx3_speech_schedule_start(&process->speech_schedule,callbacks,&process->speech_events,random);if(error)return error;
 error=ssx3_speech_banks_open(&process->speech_banks);if(error)return error;owner->phase=13;
 error=ssx3_sound_speech_construct_char(&owner->speech,&owner->inherited.context,&owner->streams,process->device.stream_registry,files,priority,&process->speech_events,&process->speech_banks,&process->speech_schedule.bank_selector,&owner->settings.effect_gains[0]);
 /* 1085C0 stores NULL when the voice allocation itself fails, and 10B940
  * continues to 10D370. A partially constructed voice remains a real
  * native failure and owner for its matching cleanup. */
 if(error&&!(error==ENOMEM&&!owner->speech.constructing_voice))return error;
 owner->phase=14;
 {int loaded=0,native_error=0;
  if(!ssx3_script_sound_effects_attach_file(&owner->inherited.effects,13,"data/audio/audio.big|data\\audio\\LoadingScreen.bnk",files,*priority,&loaded,&native_error))return native_error?native_error:EIO;
 }
 owner->phase=15;
 /* 10C8F0 publishes the completed 10B940 object, then 102860 installs
  * the real 102850 clock callback. Registration may have committed before
  * a native unlock error; the published owner retains that effect. */
 process->published=owner;process->constructing=NULL;
 return ssx3_sound_clock_register(&owner->inherited.clock,&process->device.tick);
}
int ssx3_native_sound_process_construct(struct ssx3_native_sound_process *process,struct ssx3_process_callbacks *callbacks,struct ssx3_process_exit_callbacks *exits,struct ssx3_native_file_channel *files,struct ssx3_game_services_owner *services,struct ssx3_game_random *random,const int *priority,const ssx3_native_output_settings *output,int32_t constructor_mode)
{
 if(!process||!callbacks||!exits||!files||!services||!random||!priority||!output)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(callbacks))return EPERM;
 if(process->closing||process->retiring||process->constructing_active||
    (process->published&&process->published->source_stopped))return EBUSY;
 if(!process->speech_tuning_initialized){
  const uint32_t bits[2]={UINT32_C(0x42c80000),UINT32_C(0x41effb51)};
  memcpy(process->speech_default_range,bits,sizeof bits);
  const uint32_t dj_bits[2]={UINT32_C(0x3f7ff99c),UINT32_C(0x3f26665c)};
  memcpy(&process->speech_dj_monitor_seconds,&dj_bits[0],4);
  memcpy(&process->speech_dj_monitor_target,&dj_bits[1],4);
  static const float curve[10]={200.0f,400.0f,550.0f,800.0f,800.0f,33.0f,70.0f,100.0f,127.0f,127.0f};
  memcpy(process->object_collision_curve,curve,sizeof curve);
  process->speech_tuning_initialized=1;
 }
 process->constructing_active=1;
 int error=sound_process_construct_operation(process,callbacks,exits,files,services,random,priority,output,constructor_mode);
 process->constructing_active=0;
 return error;
}
/* 10A0F0's WORLD/MAIN and WORLD/CROWD branches. This operation does not install
 * 10A559's gameplay group caller; its real file and slot remain owned across
 * failures and the normal process retirement. */
static int world_effect_bank(struct ssx3_native_sound_context *owner,int *loaded,unsigned slot,const char *key)
{
 if(!owner||!loaded||!owner->process||owner->process->published!=owner||
    !owner->files||!owner->music.live_priority||!owner->process->callbacks)return EINVAL;
 *loaded=0;if(!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 if(owner->source_stopped||owner->process->retiring)return EBUSY;
 struct ssx3_audio_banks_config *config=&owner->world_crowd_banks;
 if(owner->world_crowd_phase&&owner->world_bank_slot!=slot)return EBUSY;
 if(owner->world_crowd_error)return owner->world_crowd_error;
 if(owner->world_crowd_phase==0){
  owner->world_bank_slot=slot;
  owner->world_crowd_phase=1;
  if(!ssx3_audio_banks_config_open_world(config,owner->files,*owner->music.live_priority))
   return owner->world_crowd_error=config->result.native_error?config->result.native_error:EIO;
 }
 while(owner->world_crowd_phase==1){
  if(!config->bytes)return ENODATA;
  if(!owner->world_crowd_name){int e=ssx3_audio_banks_config_world_next(config,key,&owner->world_crowd_cursor,&owner->world_crowd_in_world,&owner->world_crowd_seen_world,&owner->world_crowd_name);if(e)return e;}
  if(owner->world_crowd_seen_world){
   if(!config->base_path)return ENODATA;
   if(!owner->effect_base_path||strcmp(owner->effect_base_path,config->base_path)){
    size_t n=strlen(config->base_path);char *base=malloc(n+1);if(!base)return ENOMEM;
    memcpy(base,config->base_path,n+1);free(owner->effect_base_path);owner->effect_base_path=base;
   }
   owner->effect_base_loaded=1;owner->world_crowd_base_published=1;
   continue;
  }
  if(owner->world_crowd_name){
   if(!config->base_path)return ENODATA;
   size_t a=strlen(config->base_path),b=strlen(owner->world_crowd_name);
   if(a>SIZE_MAX-b-6)return EOVERFLOW;
   char *path=malloc(a+b+6);if(!path)return ENOMEM;
   memcpy(path,"data/",5);memcpy(path+5,config->base_path,a);memcpy(path+5+a,owner->world_crowd_name,b+1);
   int admitted=0;
   int error=ssx3_sound_loader_load_effect_file(&owner->inherited.loader,&owner->inherited.effects,owner->files,slot,path,*owner->music.live_priority,0,1,&admitted);
   free(path);
   if(admitted)owner->world_crowd_loaded=(unsigned)admitted;
   if(error){if(admitted){free(owner->world_crowd_name);owner->world_crowd_name=NULL;}return error;}
   free(owner->world_crowd_name);owner->world_crowd_name=NULL;
   continue;
  }
  owner->world_crowd_phase=2;
 }
 if(owner->world_crowd_phase==2){
  if(!ssx3_audio_banks_config_close(config))return config->result.native_error?config->result.native_error:EIO;
  free(owner->world_crowd_name);owner->world_crowd_name=NULL;owner->world_crowd_phase=0;owner->world_crowd_cursor=0;owner->world_crowd_in_world=0;owner->world_crowd_seen_world=0;owner->world_crowd_base_published=0;
  *loaded=(int)owner->world_crowd_loaded;owner->world_crowd_loaded=0;
 }
 return 0;
}
int ssx3_native_sound_context_world_crowd(struct ssx3_native_sound_context *owner,int *loaded)
{return world_effect_bank(owner,loaded,5,"CROWD");}
int ssx3_native_sound_context_world_main(struct ssx3_native_sound_context *owner,int *loaded)
{return world_effect_bank(owner,loaded,0,"MAIN");}
/* 10A1AB..10A20D: the actual WORLD/BOARD descriptor owns effect slot one. */
int ssx3_native_sound_context_world_board(struct ssx3_native_sound_context *owner,int *loaded)
{return world_effect_bank(owner,loaded,1,"BOARD");}
int ssx3_native_sound_context_world_land(struct ssx3_native_sound_context *owner,int *loaded)
{return world_effect_bank(owner,loaded,10,"LAND");}
int ssx3_native_sound_context_world_mountain(struct ssx3_native_sound_context *owner,int *loaded)
{return world_effect_bank(owner,loaded,2,"MOUNTAIN");}
/* Retire a partial config operation without discarding a committed bank. */
int ssx3_native_sound_context_world_crowd_cancel(struct ssx3_native_sound_context *owner,int *consumed)
{
 if(!owner||!consumed||!owner->process||owner->process->published!=owner||!owner->process->callbacks)return EINVAL;
 *consumed=0;if(!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 int error=owner->world_crowd_error;
 struct ssx3_audio_banks_config *config=&owner->world_crowd_banks;
 if(config->channel){struct ssx3_native_file *before=config->file;
  if(!ssx3_audio_banks_config_close(config)){
   int e=config->result.native_error?config->result.native_error:EIO;
   if(!error)error=e;if(!before||config->file)return error;
   if(!ssx3_audio_banks_config_close(config))return error;
  }
 }
 free(owner->world_crowd_name);owner->world_crowd_name=NULL;
 owner->world_crowd_phase=owner->world_crowd_loaded=owner->world_crowd_base_published=0;
 owner->world_crowd_cursor=0;owner->world_crowd_error=owner->world_crowd_in_world=owner->world_crowd_seen_world=0;
 *consumed=1;return error;
}
/* 10A4FE/10A518: exact ordered portion of the original 109F80 loader.
 * The caller reaches it after its actual WORLD scan. This does not qualify
 * the surrounding CC990 caller or 10A559 continuation. */
int ssx3_native_sound_context_prepare_world_buffers(struct ssx3_native_sound_context *o)
{
 if(!o||!o->process||o->process->published!=o||!o->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->source_stopped||o->process->retiring||o->world_crowd_phase)return EBUSY;
 if(!o->effect_base_loaded)return ENODATA;
 if(o->world_buffer_error)return o->world_buffer_error;
 if(o->world_buffer_stage==2)return 0;
 int e;
 if(o->world_buffer_stage==0){e=ssx3_script_sound_effects_prepare_mode1(&o->inherited.effects,3,0x19000);
  if(e)return o->world_buffer_error=e;o->world_buffer_stage=1;}
 if(o->world_buffer_stage==1){e=ssx3_script_sound_effects_prepare_mode1(&o->inherited.effects,12,0x6a400);
  if(e)return o->world_buffer_error=e;o->world_buffer_stage=2;}
 return 0;
}
/* 114230 owns the remembered name through the real asynchronous slot-3
 * load; an admitted request remains owned by the existing sound loader. */
int ssx3_native_sound_context_world_bank(struct ssx3_native_sound_context *owner,const char *name,int *game_result)
{
 if(!owner||!owner->process||owner->process->published!=owner||!name||!game_result||
    !owner->files||!owner->music.live_priority||owner->inherited.effects.count<=3)return EINVAL;
 if(!owner->process->callbacks||!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 if(owner->source_stopped||owner->process->retiring)return EBUSY;
 if(owner->world_buffer_stage!=2)return ENODATA; /* actual 10A4FE/10A518 producer */
 *game_result=-1;size_t n=strlen(name);if(n>=sizeof owner->world_named_bank)return EINVAL;
 struct ssx3_script_sound_effect *effect=&owner->inherited.effects.states[3];
 if(effect->publish_error)return effect->publish_error;
 if(strcmp(owner->world_named_bank,name)){
  if(effect->state==2)return 0;
  if(effect->state==1){int error=0;
   owner->world_named_bank[0]=0;
   int done=0;error=ssx3_script_sound_effects_reset_continue(&owner->inherited.effects,3,&done);
   if(effect->reset_error&&!effect->publish_error)effect->publish_error=effect->reset_error;
   if(!done)return effect->publish_error?effect->publish_error:error?error:EBUSY;
   if(error){effect->publish_error=error;return error;}
  }
 }
 if(effect->state==1){*game_result=1;return 0;}
 if(effect->state!=0)return 0;
 if(!owner->effect_base_path)return ENODATA;
 size_t base=strlen(owner->effect_base_path);
 if(base>SIZE_MAX-n-10)return EOVERFLOW;
 char *path=malloc(base+n+10);if(!path)return ENOMEM;
 memcpy(owner->world_named_bank,name,n+1);
 memcpy(path,"data/",5);memcpy(path+5,owner->effect_base_path,base);
 memcpy(path+5+base,name,n);memcpy(path+5+base+n,".bnk",5);
 int admitted=0;
 int error=ssx3_sound_loader_load_effect_file(&owner->inherited.loader,&owner->inherited.effects,
   owner->files,3,path,*owner->music.live_priority,256,0,&admitted);
 free(path);return error;
}
/* 109F80. Every admitted file and group remains in the real owner on failure;
 * 10A590 below joins those resources before allowing a new invocation. */
struct world_sound_source_call {struct ssx3_native_sound_context *sound;unsigned index;int error;};
static void world_sound_multipliers_on_source(void *context)
{
 struct world_sound_source_call *c=context;struct ssx3_native_sound_context *o=c->sound;
  /* 109648..1096E0: exact 32-bit stores at 2FFC50..2FFC9C. */
  static const uint32_t bits[20]={0x3f4ccccd,0x3f800000,0x3f4ccccd,0x3f0ccccd,0x3edc28f6,
   0x3f400000,0x3f4ccccd,0x3f000000,0x3f400000,0x3f400000,
   0x3f666666,0x3f666666,0x3f666666,0x3f666666,0x3f4ccccd,
   0x3f59999a,0x3f666666,0x3f800000,0x3f800000,0x3f733333};
  memcpy(o->settings.globals->multipliers,bits,10*sizeof *bits);
  memcpy(o->settings.globals->effect_multipliers,bits+10,10*sizeof *bits);
  o->world_start.load_stage=1;
}
static void world_sound_gain_on_source(void *context)
{
 struct world_sound_source_call *c=context;
 c->error=ssx3_sound_gain_settings_set_channel(&c->sound->settings,c->index,c->sound->settings.values[c->index].requested);
}
static void world_sound_cache_on_source(void *context)
{struct world_sound_source_call *c=context;c->sound->world_named_bank[0]=0;c->sound->world_sound_5450=0;}
static int world_sound_source(struct ssx3_native_sound_context *o,unsigned index,void (*operation)(void *))
{
 struct world_sound_source_call call={o,index,0};int native=0;
 if(ssx3_process_callbacks_is_actor(o->process->callbacks))operation(&call);
 else{
  if(!o->process->world||!o->process->world->renderer)return ENODATA;
  if(!ssx3_renderer_source_call(o->process->world->renderer,operation,&call,&native))return native?native:EIO;
 }
 return call.error;
}
int ssx3_native_sound_context_load_world(struct ssx3_native_sound_context *o,const struct ssx3_player_reset_services *reset)
{
 if(!o||!o->process||o->process->published!=o||!o->process->callbacks||!o->files||!o->music.live_priority||!reset||!reset->module||!reset->module->process||!reset->players)return EINVAL;
 struct ssx3_native_gameplay_state *g=reset->module;
 if(g->loading_prefix&&g->loading_prefix->worker_task){
  if(!ssx3_gameplay_prefix_is_worker(g))return EPERM;
 }else if(!ssx3_process_callbacks_is_actor(o->process->callbacks)||!ssx3_native_file_is_designated_actor(o->files))return EPERM;
 if(!g->published||ssx3_native_game_process_current()!=g->process||g->process->gameplay!=g||
    g->process->callbacks!=o->process->callbacks||g->players!=reset->players||
    !g->players->constructed||g->players->gameplay!=g||!g->players->owned_humans[0]||
    !o->process->services||o->process->music!=&o->music||
    o->inherited.publication!=&o->process->inherited||o->events.publication!=&o->process->events||
    !o->settings.globals)return ENODATA;
 /* The first live Human retains the actual Sound, service and file parents. */
 struct ssx3_player_lifecycle_inputs parents={0};
 int binding=ssx3_player_human_lifecycle_inputs_borrow(g->players->owned_humans[0],&parents);if(binding)return binding;
 if(parents.gameplay!=g||parents.sound!=o||parents.sound_process!=o->process||
    parents.services!=o->process->services||parents.characters!=reset->characters||parents.service_data!=reset->service_data)return ENODATA;
 struct ssx3_native_file_channel *files=NULL;const struct ssx3_player_reset_services *held_reset=NULL;
 binding=ssx3_player_human_load_inputs_borrow(g->players->owned_humans[0],&files,&held_reset);if(binding)return binding;
 if(files!=o->files||!held_reset||held_reset->module!=g||held_reset->players!=g->players||
    held_reset->characters!=reset->characters||held_reset->service_data!=reset->service_data)return ENODATA;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 binding=ssx3_game_services_player_state_borrow_marshaled(o->process->services,&characters,&data);if(binding)return binding;
 if(characters!=reset->characters||data!=reset->service_data)return ENODATA;
 if(o->source_stopped||o->process->retiring||o->world_start.retire_stage||o->world_crowd_phase)return EBUSY;
 if(o->world_start.error)return o->world_start.error;
 if(o->world_start.load_stage==11)return EBUSY;
 int e=0;
 if(!o->world_start.load_stage){
  if(o->world_buffer_error)return o->world_buffer_error;
  if(o->events.event_groups||o->events.crowd.initialized||o->world_buffer_stage)return EBUSY;
  e=world_sound_source(o,0,world_sound_multipliers_on_source);if(e)goto failed;
 }
 if(o->world_start.load_stage==1){
  while(o->world_start.gain_index<11){unsigned i=o->world_start.gain_index;
   e=world_sound_source(o,i,world_sound_gain_on_source);if(e)goto failed;
   ++o->world_start.gain_index;}
  /* FC5A0(0,0) does not allocate or change its stored pointer. */
  e=world_sound_source(o,0,world_sound_cache_on_source);if(e)goto failed;
  o->world_start.load_stage=2;
 }
 if(o->world_start.load_stage==2){
  if(!ssx3_audio_banks_config_open_world(&o->world_start.config,o->files,*o->music.live_priority)){
   e=o->world_start.config.result.native_error?o->world_start.config.result.native_error:EIO;goto failed;}
  o->world_start.load_stage=3;
 }
 if(o->world_start.load_stage==3){
  struct ssx3_audio_banks_config *c=&o->world_start.config;
  for(;;){
   if(!o->world_start.name){
    e=ssx3_audio_banks_config_world_ordered(c,&o->world_start.cursor,&o->world_start.in_world,&o->world_start.base,&o->world_start.name,&o->world_start.slot);if(e)goto failed;
    if(o->world_start.slot==-3){size_t n=strlen(o->world_start.base);char *base=malloc(n+1);if(!base){e=ENOMEM;goto failed;}memcpy(base,o->world_start.base,n+1);
     free(o->effect_base_path);o->effect_base_path=base;o->effect_base_loaded=1;continue;}
    if(!o->world_start.name)break;
   }
   if(o->world_start.slot>=0){
    if(!o->world_start.base){e=ENODATA;goto failed;}
    size_t a=strlen(o->world_start.base),b=strlen(o->world_start.name);
    if(a>SIZE_MAX-b-6){e=EOVERFLOW;goto failed;}
    char *path=malloc(a+b+6);if(!path){e=ENOMEM;goto failed;}
    memcpy(path,"data/",5);memcpy(path+5,o->world_start.base,a);memcpy(path+5+a,o->world_start.name,b+1);
    int admitted=0;e=ssx3_sound_loader_load_effect_file(&o->inherited.loader,&o->inherited.effects,o->files,(size_t)o->world_start.slot,path,*o->music.live_priority,0,1,&admitted);
    free(path);if(e)goto failed;
   }
   free(o->world_start.name);o->world_start.name=NULL;
  }
  o->world_start.load_stage=4;
 }
 if(o->world_start.load_stage==4){
  if(o->world_buffer_stage){e=EBUSY;goto failed;}
  e=ssx3_script_sound_effects_prepare_mode1(&o->inherited.effects,3,0x19000);if(e)goto failed;
  o->world_buffer_stage=1;o->world_start.load_stage=5;
 }
 if(o->world_start.load_stage==5){
  e=ssx3_script_sound_effects_prepare_mode1(&o->inherited.effects,12,0x6a400);if(e)goto failed;
  o->world_buffer_stage=2;o->world_start.load_stage=6;
 }
 if(o->world_start.load_stage==6){int present=0;e=ssx3_game_services_kind_access(o->process->services,0,&present);if(e)goto failed;
  (void)present;o->world_start.load_stage=7;}
 if(o->world_start.load_stage==7){
  int session=reset->module->process->game_mode.selection.session;
  e=ssx3_sound_event_owner_open_groups(&o->events,o,o->files,*o->music.live_priority,session==2?2:1,5,"WORLD");if(e)goto failed;
  o->world_start.load_stage=8;
 }
 if(o->world_start.load_stage==8){int loaded=0;e=ssx3_sound_player_grunt_banks(o,reset,&loaded);if(e)goto failed;
  o->countdown_music_enabled=1;o->world_start.load_stage=9;}
 if(o->world_start.load_stage==9){
  if(!ssx3_audio_banks_config_close(&o->world_start.config)){e=o->world_start.config.result.native_error?o->world_start.config.result.native_error:EIO;goto failed;}
  free(o->world_start.base);o->world_start.base=NULL;o->world_start.load_stage=11;
 }
 return 0;
failed:o->world_start.error=e?e:EIO;return o->world_start.error;
}

/* 10A590: group/cue retire, FCB40(1), slot resets except 13, fixed buffers,
 * FCCD0 scratch release, then 116530's repeated slots 14 and 15. */
static int world_retire_pending(struct ssx3_native_sound_context *o,int error)
{
 (void)o;if(!error)error=EIO;
 return error;
}
/* 10C2F0 is distinct from 10A590: World layers and the roster have
 * already retired at CC957. Its six setting queries retain their explicit
 * process parent, and every physical monitor retains its real backend. */
static int gameplay_retire_error(struct ssx3_native_sound_context *o,int e,int pending)
{
 if(!e)e=EBUSY;
 (void)o;(void)pending;return e;
}
static int retire_gameplay(struct ssx3_native_sound_context *o,int *consumed,struct ssx3_sound_cancel_outcome *finished)
{
 if(!o||!consumed||!o->process||o->process->published!=o||!o->process->callbacks)return EINVAL;
 *consumed=0;if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(!o->gameplay_retire.stage){
  if(o->scene_music_error&&!o->gameplay_retire.operation_error)o->gameplay_retire.operation_error=o->scene_music_error;
  if(o->transition_music.stage){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_gameplay_transition_music_abort_continue(o,&child);
   retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);if(!child.completed)return e?e:EBUSY;}
  if(o->chartune.stage){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_chartune_abort_continue(o,&child);
   retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);if(!child.completed)return e?e:EBUSY;}
  if(o->contact_monitor.launch_active){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_contact_monitor_abort_continue(o,&child);
   retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);
   if(!child.completed)return e?e:EBUSY;}
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_gameplay_events_cancel_continue(o,&child);
  retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);if(!child.completed)return e?e:EBUSY;
  e=ssx3_sound_finish_dispatch_cancel_continue(o,&child);
  retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);if(!child.completed)return e?e:EBUSY;
  e=ssx3_sound_finish_rank_speech_cancel_continue(o,&child);
  retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);if(!child.completed)return e?e:EBUSY;
  if(o->gameplay_query_start.stage||o->gameplay_begin_tail.stage||o->gameplay_start.stage||o->finish_operation.stage||o->finish_deferred.active||
     o->inherited.monitor_update_executing)return EBUSY;
  o->gameplay_retire.stage=1;
 }
 int e=0;
 if(o->gameplay_retire.stage==1){
  if(o->low_pause_stage||o->low_pause_cleanup_stage||o->low_pause_error||
     (o->sound_pause_low_active&&!o->sound_pause.stage&&!o->music_pause_active)){
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_low_pause_abort_continue(o,&child);
   retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);if(!child.completed)return e?e:EBUSY;
  }
  if(o->sound_pause_owner||o->sound_pause.stage||o->music_pause_active||o->sound_pause_low_active){
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_gameplay_pause_abort_continue(o,&child);
   retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);if(!child.completed)return e?e:EBUSY;
  }
  o->gameplay_retire.stage=2;
 }
 if(o->gameplay_retire.stage==2){o->gameplay_music_state_601c=0;o->gameplay_retire.stage=3;} /* 108790(0) */
 if(o->gameplay_retire.stage==3){
  struct ssx3_sound_cancel_outcome child={0};int admitted=0;const void *caller=&o->gameplay_retire;
  if(o->game_audio.stop_owner==caller&&(o->game_audio.stop_resume_error||o->game_audio.stop_abort_active))
   e=ssx3_native_game_audio_stop_music_owned_abort_continue(&o->game_audio,caller,&child);
  else e=ssx3_native_game_audio_stop_music_owned_outcome_continue(&o->game_audio,caller,&admitted,&child);
  retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);
  if(!child.completed)return e?e:EBUSY;o->gameplay_retire.stage=4;
 }
 if(o->gameplay_retire.stage==4){ /* native partial cleanup, then 10FAF0(0) */
  if(o->surface.phase||o->surface.launch_active){int finished=0;
   e=ssx3_sound_surface_abort(o,&finished);
   if(o->surface.cleanup_error&&!o->gameplay_retire.cleanup_error)o->gameplay_retire.cleanup_error=o->surface.cleanup_error;
   if(!finished)return gameplay_retire_error(o,e,!e||e==EBUSY||e==EAGAIN);
   if(e&&!o->gameplay_retire.cleanup_error)o->gameplay_retire.cleanup_error=e;
  }
  struct ssx3_sound_monitor_outcome stopped={0};e=ssx3_sound_surface_stop_continue(o,0.0f,&stopped);
  if(stopped.consumed_error&&!o->gameplay_retire.cleanup_error)o->gameplay_retire.cleanup_error=stopped.consumed_error;
  if(!stopped.backend_completed)return gameplay_retire_error(o,e,!e||e==EBUSY||e==EAGAIN);
  if(e&&!o->gameplay_retire.cleanup_error)o->gameplay_retire.cleanup_error=e;
  o->gameplay_retire.stage=5;
 }
 if(o->gameplay_retire.stage==5){ /* 116970's fourteen exact event bytes. */
  memset(o->speech.pending_actions,0,sizeof o->speech.pending_actions);o->startgate_speech_sent=0;
  o->gameplay_retire.stage=6;
 }
 if(o->gameplay_retire.stage==6){ /* 116060, after actual Player destruction. */
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_gameplay_reset_continue(o,&child);
  retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);
  if(!child.completed)return gameplay_retire_error(o,e,(!e||e==EBUSY||e==EAGAIN)&&o->gameplay_reset.stage&&!o->gameplay_reset.error);
  o->gameplay_retire.stage=7;
 }
 if(o->gameplay_retire.stage==7){
  e=ssx3_sound_gameplay_queries_close(o);if(e)return gameplay_retire_error(o,e,0);
  o->gameplay_retire.stage=8;
 }
 if(o->gameplay_retire.stage==8){ /* 10FA80; real 30-cell order and FF2D0 effects. */
  struct ssx3_sound_cancel_outcome stopped={0};e=ssx3_sound_object_stop_abort_continue(o,&stopped);
  retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&stopped);if(!stopped.completed)return e?e:EBUSY;
  if(o->object_abort.active)return EBUSY;
  while(o->gameplay_retire.index<30){unsigned i=o->gameplay_retire.index;
   if(o->gameplay_active_sounds[i].active==1){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_object_retire_slot_continue(o,i,&child);
    retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);if(!child.completed)return e?e:EBUSY;
   }
   ++o->gameplay_retire.index;
  }
  o->gameplay_retire.index=0;o->gameplay_retire.stage=9;
 }
 if(o->gameplay_retire.stage==9){
  e=ssx3_sound_scene_apply_mix(o,0);if(e)return gameplay_retire_error(o,e,0);
  o->gameplay_retire.stage=10;
 }
 if(o->gameplay_retire.stage==10){
  int committed=0;e=ssx3_sound_clock_cancel_all_attempt(&o->inherited.clock,&committed);if(!committed)return e?e:EBUSY;
  if(e&&!o->gameplay_retire.cleanup_error)o->gameplay_retire.cleanup_error=e;o->gameplay_retire.stage=11;
 }
 if(o->gameplay_retire.stage==11){ /* inherited +8 = FF1A0 -> 64 FE8B0 cells. */
  /* An existing FF810 cue may have been dispatching after the earlier
   * 116060 reset. Clock cancellation has now joined it; retire a partial
   * native launch before releasing its context or monitor backing. */
  if(o->player_special.launch_active){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_player_special_reset_continue(o,&o->player_special,&child);
   retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);
   if(!child.completed)return gameplay_retire_error(o,e,e==EBUSY||e==EAGAIN);
  }
  {struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_delayed_cue_abort_continue(o,&child);
   retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);
   if(!child.completed)return gameplay_retire_error(o,e,e==EBUSY||e==EAGAIN);}
  if(!o->inherited.monitors)return gameplay_retire_error(o,ENODATA,0);
  while(o->gameplay_retire.index<64){struct ssx3_sound_monitor_outcome out={0};
   struct ssx3_sound_bank_monitor *m=&o->inherited.monitors[o->gameplay_retire.index];
   e=ssx3_sound_monitor_reset(&o->inherited,m,&out);
   if(out.consumed_error&&!o->gameplay_retire.cleanup_error)o->gameplay_retire.cleanup_error=out.consumed_error;
   if(!out.backend_completed)return gameplay_retire_error(o,e,(!e||e==EBUSY||e==EAGAIN)&&!m->retirement_error);
   ++o->gameplay_retire.index;
   if(e&&!o->gameplay_retire.cleanup_error)o->gameplay_retire.cleanup_error=e;
  }
  o->gameplay_retire.stage=12;
 }
 if(o->gameplay_retire.stage==12){ /* 106FC0(0), real speech/stream scheduler. */
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_speech_reset_voice_zero_continue(&o->speech,&child);
  retain_cancel_result(&o->gameplay_retire.operation_error,&o->gameplay_retire.cleanup_error,&child);if(!child.completed)return e?e:EBUSY;
  if(o->source_update_active&&(o->source_update_phase==8||(o->source_update_phase==3&&!o->music.current_sequence))){
   if(o->source_frame_error&&!o->gameplay_retire.operation_error)o->gameplay_retire.operation_error=o->source_frame_error;
   if(o->source_frame_cleanup_error&&!o->gameplay_retire.cleanup_error)o->gameplay_retire.cleanup_error=o->source_frame_cleanup_error;
  }
  *finished=(struct ssx3_sound_cancel_outcome){1,o->gameplay_retire.operation_error,o->gameplay_retire.cleanup_error};
  int first=o->gameplay_retire.cleanup_error;
  o->scene_music_error=0;memset(&o->gameplay_retire,0,sizeof o->gameplay_retire);
  /* This Sound owner survives the retired gameplay world. A failed native
   * 10BEB0 continuation must not be reused with the next Manager. */
  o->gameplay_frame_phase=o->gameplay_frame_index=o->gameplay_frame_pause_pending=0;o->gameplay_frame_error=0;
  if(o->source_update_active&&(o->source_update_phase==8||(o->source_update_phase==3&&!o->music.current_sequence))){
   o->source_update_active=o->source_update_phase=o->source_flash_state=o->source_ffeb0_started=0;o->source_frame_error=o->source_frame_cleanup_error=0;
  }
  *consumed=1;return first;
 }
 return EINVAL;
}
int ssx3_native_sound_context_retire_gameplay_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);int done=0,e=retire_gameplay(o,&done,out);
 if(done)return out->cleanup_error;
 if(o){out->operation_error=o->gameplay_retire.operation_error;out->cleanup_error=o->gameplay_retire.cleanup_error;}
 return e?e:EBUSY;
}
int ssx3_native_sound_context_retire_gameplay(struct ssx3_native_sound_context *o,int *consumed)
{
 if(!consumed)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_sound_context_retire_gameplay_continue(o,&out);
 *consumed=(int)out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
static int retire_world(struct ssx3_native_sound_context *o,int *consumed,struct ssx3_sound_cancel_outcome *finished)
{
 if(!o||!consumed||!o->process||o->process->published!=o||!o->process->callbacks)return EINVAL;
 *consumed=0;if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(!o->world_start.load_stage&&!o->world_start.retire_stage&&!o->world_buffer_stage){
  /* An unstarted Source request owns only its latched native failure. The
   * multipliers callback commits stage1 with its actual first mutation. */
  if(!o->world_start.error&&!o->world_buffer_error)return EINVAL;
  *finished=(struct ssx3_sound_cancel_outcome){1,o->world_start.error?o->world_start.error:o->world_buffer_error,0};memset(&o->world_start,0,sizeof o->world_start);
  o->world_buffer_error=0;o->player_grunt_error=0;*consumed=1;return 0;
 }
 if(!o->world_start.retire_stage){if(o->world_buffer_error&&!o->world_start.error)o->world_start.error=o->world_buffer_error;o->world_start.retire_stage=1;}
 int e=0;
 if(o->world_start.retire_stage==1){
  /* Native partial construction can retain the temporary parser. */
  struct ssx3_audio_banks_config *c=&o->world_start.config;
  if(c->channel){struct ssx3_native_file *before=c->file;
   if(!ssx3_audio_banks_config_close(c)){int error=c->result.native_error?c->result.native_error:EIO;
    if(!before||c->file)return world_retire_pending(o,error);
    if(!o->world_start.retire_error)o->world_start.retire_error=error;
    if(!ssx3_audio_banks_config_close(c))return world_retire_pending(o,c->result.native_error?c->result.native_error:EIO);
   }
  }
  free(o->world_start.base);o->world_start.base=NULL;free(o->world_start.name);o->world_start.name=NULL;
  o->world_start.retire_stage=2;
 }
 if(o->world_start.retire_stage==2){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_event_owner_close_groups_continue(&o->events,&child);
  retain_cancel_result(&o->world_start.error,&o->world_start.retire_error,&child);
  if(!child.completed)return world_retire_pending(o,e?e:EBUSY);o->world_start.retire_stage=3;}
 if(o->world_start.retire_stage==3){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_loader_quiesce_continue(&o->inherited.loader,&child);
  retain_cancel_result(&o->world_start.error,&o->world_start.retire_error,&child);
  if(!child.completed)return world_retire_pending(o,e?e:EBUSY);o->world_start.retire_stage=4;}
 if(o->world_start.retire_stage==4){
  while(o->world_start.retire_index<16){unsigned i=o->world_start.retire_index;
   if(i!=13){int done=0;e=ssx3_script_sound_effects_reset_continue(&o->inherited.effects,i,&done);
    if(o->inherited.effects.states[i].reset_error&&!o->world_start.retire_error)o->world_start.retire_error=o->inherited.effects.states[i].reset_error;
    if(!done)return world_retire_pending(o,e?e:EBUSY);if(e&&!o->world_start.retire_error)o->world_start.retire_error=e;}
   ++o->world_start.retire_index;}
  o->world_start.retire_stage=5;
 }
 if(o->world_start.retire_stage==5){int done=0;e=ssx3_script_sound_effects_release_mode1_continue(&o->inherited.effects,3,&done);
  if(o->inherited.effects.states[3].cleanup_error&&!o->world_start.retire_error)o->world_start.retire_error=o->inherited.effects.states[3].cleanup_error;
  if(!done)return world_retire_pending(o,e?e:EBUSY);if(e&&!o->world_start.retire_error)o->world_start.retire_error=e;o->world_start.retire_stage=6;}
 if(o->world_start.retire_stage==6){int done=0;e=ssx3_script_sound_effects_release_mode1_continue(&o->inherited.effects,12,&done);
  if(o->inherited.effects.states[12].cleanup_error&&!o->world_start.retire_error)o->world_start.retire_error=o->inherited.effects.states[12].cleanup_error;
  if(!done)return world_retire_pending(o,e?e:EBUSY);if(e&&!o->world_start.retire_error)o->world_start.retire_error=e;
  o->world_buffer_stage=0;o->world_buffer_error=0;o->world_start.retire_stage=7;}
 if(o->world_start.retire_stage==7){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_loader_retire_continue(&o->inherited.loader,&child);
  retain_cancel_result(&o->world_start.error,&o->world_start.retire_error,&child);
  if(!child.completed)return world_retire_pending(o,e?e:EBUSY);o->world_start.retire_stage=8;}
 if(o->world_start.retire_stage==8){int done=0;e=ssx3_script_sound_effects_reset_continue(&o->inherited.effects,14,&done);
  if(o->inherited.effects.states[14].reset_error&&!o->world_start.retire_error)o->world_start.retire_error=o->inherited.effects.states[14].reset_error;
  if(!done)return world_retire_pending(o,e?e:EBUSY);if(e&&!o->world_start.retire_error)o->world_start.retire_error=e;o->world_start.retire_stage=9;}
 if(o->world_start.retire_stage==9){int done=0;e=ssx3_script_sound_effects_reset_continue(&o->inherited.effects,15,&done);
  if(o->inherited.effects.states[15].reset_error&&!o->world_start.retire_error)o->world_start.retire_error=o->inherited.effects.states[15].reset_error;
  if(!done)return world_retire_pending(o,e?e:EBUSY);if(e&&!o->world_start.retire_error)o->world_start.retire_error=e;
  *finished=(struct ssx3_sound_cancel_outcome){1,o->world_start.error?o->world_start.error:o->world_buffer_error,o->world_start.retire_error};
  int first=o->world_start.retire_error;memset(&o->world_start,0,sizeof o->world_start);o->world_buffer_error=0;o->player_grunt_error=0;*consumed=1;return first;}
 return EBUSY;
}
int ssx3_native_sound_context_retire_world_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);int done=0,e=retire_world(o,&done,out);
 if(done)return out->cleanup_error;
 if(o){out->operation_error=o->world_start.error?o->world_start.error:o->world_buffer_error;out->cleanup_error=o->world_start.retire_error;}
 return e?e:EBUSY;
}
int ssx3_native_sound_context_retire_world(struct ssx3_native_sound_context *o,int *consumed)
{
 if(!consumed)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_sound_context_retire_world_continue(o,&out);
 *consumed=(int)out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_native_sound_context_first_state_load(struct ssx3_native_sound_context *owner)
{
 if(!owner||!owner->process||owner->process->published!=owner||!owner->process->callbacks||
    !owner->settings.globals||!owner->files||!owner->music.live_priority)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 if(owner->source_stopped||owner->process->retiring)return EBUSY;
 if(owner->first_state_load_error)return owner->first_state_load_error;
 if(owner->first_state_load_phase==14)return EBUSY;
 int error=0;
 if(owner->first_state_load_phase==0){
  /* 1095D0(0) writes the original process factors before replaying each
   * channel's live requested gain through the real 108940 owner. */
  for(unsigned i=0;i<10;i++)owner->settings.globals->multipliers[i]=1.0f;
  for(unsigned i=0;i<10;i++)owner->settings.globals->effect_multipliers[i]=1.0f;
  uint32_t bits=UINT32_C(0x3f19999a);
  memcpy(&owner->settings.globals->multipliers[2],&bits,sizeof bits);
  owner->effect_base_loaded=0;owner->first_state_gain_index=0;owner->first_state_load_phase=1;
 }
 if(owner->first_state_load_phase==1){
  while(owner->first_state_gain_index<11){
   unsigned index=owner->first_state_gain_index;
   error=ssx3_sound_gain_settings_set_channel(&owner->settings,index,owner->settings.values[index].requested);
   if(error)goto failed;
   ++owner->first_state_gain_index;
  }
  owner->first_state_active=1;owner->first_state_load_phase=2;
 }
 if(owner->first_state_load_phase==2){
  if(!ssx3_audio_banks_config_open(&owner->first_state_banks,owner->files,*owner->music.live_priority)){
   error=owner->first_state_banks.result.native_error?owner->first_state_banks.result.native_error:EIO;goto failed;
  }
  owner->first_state_load_phase=3;
 }
 if(owner->first_state_load_phase==3){
  struct ssx3_audio_banks_config *config=&owner->first_state_banks;
  if(!owner->effect_base_loaded){
   if(config->base_path){size_t length=strlen(config->base_path);char *path=malloc(length+1);
    if(!path){error=ENOMEM;goto failed;}memcpy(path,config->base_path,length+1);
    free(owner->effect_base_path);owner->effect_base_path=path;}
   owner->effect_base_loaded=1;
  }
  if(config->bank_count&&!config->base_path){error=ENODATA;goto failed;}
  while(owner->first_state_bank_index<config->bank_count){
   const char *name=config->front_end_banks[owner->first_state_bank_index];
   size_t a=strlen(config->base_path),b=strlen(name);
   if(a>SIZE_MAX-b-6){error=EOVERFLOW;goto failed;}
   char *path=malloc(a+b+6);if(!path){error=ENOMEM;goto failed;}
   memcpy(path,"data/",5);memcpy(path+5,config->base_path,a);memcpy(path+5+a,name,b+1);
   int admitted=0;
   error=ssx3_sound_loader_load_effect_file(&owner->inherited.loader,&owner->inherited.effects,
    owner->files,0,path,*owner->music.live_priority,0,1,&admitted);
   free(path);if(error)goto failed;
   ++owner->first_state_bank_index;
  }
  owner->first_state_load_phase=4;
 }
 if(owner->first_state_load_phase==4){
  ssx3_sound_settings_monitor(&owner->settings,3,ssx3_process_sound_monitor_release_seconds,1.0f);
  owner->first_state_load_phase=5;
 }
 if(owner->first_state_load_phase==5){
  owner->game_audio.playlist_ui_flag=0;
  error=ssx3_sound_context_push(&owner->inherited.context);if(error)goto failed;
  owner->first_state_context_active=1;owner->first_state_context_frame=owner->inherited.context.depth;
  owner->inherited.context.volume_control[owner->inherited.context.depth]=&owner->settings.values[1].effective;
  owner->first_state_load_phase=6;
 }
 if(owner->first_state_load_phase==6){
  struct ssx3_sound_cancel_outcome child={0};int admitted=0;
  error=ssx3_native_game_audio_stop_music_owned_outcome_continue(&owner->game_audio,&owner->first_state_load_phase,&admitted,&child);
  if(child.completed)owner->first_state_load_phase=7;
  if(child.operation_error||child.cleanup_error){error=child.operation_error?child.operation_error:child.cleanup_error;goto failed;}
  if(!child.completed){if(!admitted)return error?error:EBUSY;return error?error:EBUSY;}
 }
 if(owner->first_state_load_phase==7){
  struct ssx3_sound_context *context=&owner->inherited.context;
  int32_t level=context->base_volume[context->depth];
  uint8_t low=(uint8_t)level;memcpy(&owner->first_state_sequence_level,&low,sizeof low);
  error=ssx3_sound_context_scale_volume(context,*context->volume_control[context->depth]);if(error)goto failed;
  owner->first_state_load_phase=8;
 }
 if(owner->first_state_load_phase==8){
  struct ssx3_native_sound_process *process=owner->process;
  if(!process->scheduler||ssx3_native_game_scheduler_callbacks(process->scheduler)!=process->callbacks||!process->device.stream_registry){error=EINVAL;goto failed;}
  uint32_t frequency=ssx3_native_game_scheduler_frequency(process->scheduler);
  if(!frequency||frequency>INT32_MAX){error=EINVAL;goto failed;}
  if(!process->manual_initialized){
   ssx3_manual_stream_events_init(&process->manual_events);
   ssx3_manual_stream_use_owned_heap(&process->manual_events);
   process->high_streams.volume_enabled=&owner->stream_volume_enabled;
   process->manual_initialized=1;
  }
  if(!process->sequence_players&&!ssx3_native_sound_sequence_open(&process->sequence_players,process->scheduler,(int32_t)frequency,&error))goto failed;
  if(!process->sequence_bound){
   error=ssx3_native_sound_sequence_bind(process->sequence_players,process->device.tick.actor,
    process->device.stream_registry,&process->device.tick,&process->high_streams,&process->manual_events);
   if(error)goto failed;process->sequence_bound=1;
  }
  size_t index=0;error=ssx3_frontend_sequence_find_song(&owner->music,"charsel",&index);if(error)goto failed;
  /*105260 publishes the explicit-name index before real sequence construction. */
  owner->music.current_song=(int32_t)index;
  struct ssx3_sound_context *context=&owner->inherited.context;
  if(!ssx3_frontend_sequence_construct(&owner->first_state_constructing_sequence,&owner->music,
    owner->music.entries[index].song,process->sequence_players,process->device.tick.actor,
    process->scheduler,&owner->inherited,&context->current[context->depth],12,
    owner->first_state_sequence_level,1,&error))goto failed;
  error=ssx3_native_audio_actor_lock(process->device.tick.actor);if(error)goto failed;
  owner->music.current_sequence=owner->first_state_constructing_sequence;
  owner->first_state_constructing_sequence=NULL;owner->first_state_load_phase=9;
  error=ssx3_native_audio_actor_unlock(process->device.tick.actor);if(error)goto failed;
 }
 if(owner->first_state_load_phase==9){
  if(!ssx3_frontend_sequence_load_loop_effect(owner->music.current_sequence,owner->process->random,&error))goto failed;
  owner->music.active_playlist=UINT32_MAX;owner->music.playlist_enabled=1;owner->first_state_load_phase=10;
 }
 if(owner->first_state_load_phase==10){
  if(!owner->first_state_context_active||owner->inherited.context.depth!=owner->first_state_context_frame){error=EBUSY;goto failed;}
  error=ssx3_sound_context_pop(&owner->inherited.context);if(error)goto failed;
  owner->first_state_context_active=0;owner->first_state_load_phase=11;
 }
 if(owner->first_state_load_phase==11){
  if(ssx3_native_original_compare_f32(owner->settings.values[1].effective,0.0f)==SSX3_NUM_GREATER){
   struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
   if(!process){error=EFAULT;goto failed;}
   if(process->gameplay&&process->gameplay->ui){
    struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(process->gameplay->ui,(int32_t)ssx3_ui_name_id("hud"));
    if(hud){
     if(!hud->ops||!hud->ops->context_event){error=ENOTSUP;goto failed;}
     int32_t result=0;int native=0;
     if(!hud->ops->context_event(hud,5,0,&result,&native)){error=native?native:EIO;goto failed;}
    }
   }
  }
  owner->first_state_load_phase=12;
 }
 if(owner->first_state_load_phase==12){
  if(owner->music.playlist_enabled&&owner->music.current_sequence)owner->music.current_sequence->last_value=301;
  owner->first_state_saved_sound_mode=owner->settings.output_mode;
  owner->game_audio.game_music_mode=10;
  owner->first_state_load_phase=13;
 }
 if(owner->first_state_load_phase==13){
  if(owner->music_pause_active){int done=0;error=ssx3_sound_gameplay_pause(owner,0,&done);
   if(owner->sound_pause.error){error=owner->sound_pause.error;goto failed;}if(error)return error;if(!done)return EBUSY;}
  if(!ssx3_audio_banks_config_close(&owner->first_state_banks)){
   error=owner->first_state_banks.result.native_error?owner->first_state_banks.result.native_error:EIO;goto failed;}
  owner->first_state_load_phase=14;
 }
 return 0;
failed:
 owner->first_state_load_error=error?error:EIO;return owner->first_state_load_error;
}
static int first_state_stop(struct ssx3_native_sound_context *owner,int *done)
{
 *done=0;
 if(!owner->first_state_load_phase&&!owner->first_state_active&&!owner->first_state_stop_phase&&
    !owner->first_state_constructing_sequence&&!owner->first_state_context_active&&!owner->first_state_banks.channel){*done=1;return 0;}
 if(owner->source_stopped||owner->process->retiring)return EBUSY;
 struct ssx3_sound_cancel_outcome child={0};int error=0;
 if(owner->low_pause_stage||owner->low_pause_cleanup_stage||owner->low_pause_error||
    (owner->sound_pause_low_active&&!owner->sound_pause.stage&&!owner->music_pause_active)){
  error=ssx3_sound_low_pause_abort_continue(owner,&child);
  retain_cancel_result(&owner->first_state_stop_error,&owner->first_state_stop_cleanup_error,&child);if(!child.completed)return error?error:EBUSY;
 }
 if(owner->sound_pause_owner||owner->sound_pause.stage||owner->music_pause_active||owner->sound_pause_low_active){
  error=ssx3_sound_gameplay_pause_abort_continue(owner,&child);
  retain_cancel_result(&owner->first_state_stop_error,&owner->first_state_stop_cleanup_error,&child);if(!child.completed)return error?error:EBUSY;
 }
 if(owner->first_state_stop_phase==0){
  error=ssx3_native_game_audio_stop_music_owned_abort_continue(&owner->game_audio,&owner->first_state_load_phase,&child);
  retain_cancel_result(&owner->first_state_stop_error,&owner->first_state_stop_cleanup_error,&child);if(!child.completed)return error?error:EBUSY;
  if(owner->first_state_constructing_sequence){error=ssx3_frontend_sequence_close_continue(&owner->first_state_constructing_sequence,&child);
   retain_cancel_result(&owner->first_state_stop_error,&owner->first_state_stop_cleanup_error,&child);if(!child.completed)return error?error:EBUSY;}
  if(owner->first_state_context_active||owner->settings.output_mode==2||owner->first_state_saved_sound_mode==2){int admitted=0;
   if(owner->game_audio.stop_owner==&owner->first_state_stop_phase&&(owner->game_audio.stop_resume_error||owner->game_audio.stop_abort_active))
    error=ssx3_native_game_audio_stop_music_owned_abort_continue(&owner->game_audio,&owner->first_state_stop_phase,&child);
   else error=ssx3_native_game_audio_stop_music_owned_outcome_continue(&owner->game_audio,&owner->first_state_stop_phase,&admitted,&child);
   retain_cancel_result(&owner->first_state_stop_error,&owner->first_state_stop_cleanup_error,&child);
   if(!child.completed)return error?error:EBUSY;
  }else if(owner->music.playlist_enabled&&owner->music.current_sequence){
   error=ssx3_frontend_sequence_fade_continue(owner->music.current_sequence,1.0f,&child);
   retain_cancel_result(&owner->first_state_stop_error,&owner->first_state_stop_cleanup_error,&child);if(!child.completed)return error?error:EBUSY;
  }
  owner->first_state_stop_phase=1;
 }
 if(owner->first_state_stop_phase==1){
  if(owner->first_state_context_active){if(owner->inherited.context.depth!=owner->first_state_context_frame)return EBUSY;
   error=ssx3_sound_context_pop(&owner->inherited.context);if(error)return error;owner->first_state_context_active=0;}
  if(owner->first_state_banks.channel){struct ssx3_native_file *before=owner->first_state_banks.file;
   if(!ssx3_audio_banks_config_close(&owner->first_state_banks)){
    error=owner->first_state_banks.result.native_error?owner->first_state_banks.result.native_error:EIO;
    if(!before||owner->first_state_banks.file)return error;
    if(!owner->first_state_stop_cleanup_error)owner->first_state_stop_cleanup_error=error;
    if(!ssx3_audio_banks_config_close(&owner->first_state_banks))return owner->first_state_banks.result.native_error?owner->first_state_banks.result.native_error:EIO;
   }
  }
  owner->first_state_active=0;owner->first_state_stop_phase=2;
 }
 if(owner->first_state_stop_phase==2){
  error=ssx3_sound_gameplay_events_cancel_continue(owner,&child);
  retain_cancel_result(&owner->first_state_stop_error,&owner->first_state_stop_cleanup_error,&child);if(!child.completed)return error?error:EBUSY;
  error=ssx3_sound_finish_dispatch_cancel_continue(owner,&child);
  retain_cancel_result(&owner->first_state_stop_error,&owner->first_state_stop_cleanup_error,&child);if(!child.completed)return error?error:EBUSY;
  error=ssx3_sound_finish_rank_speech_cancel_continue(owner,&child);
  retain_cancel_result(&owner->first_state_stop_error,&owner->first_state_stop_cleanup_error,&child);if(!child.completed)return error?error:EBUSY;
  int committed=0;error=ssx3_sound_clock_cancel_all_attempt(&owner->inherited.clock,&committed);
  if(!committed)return error?error:EBUSY;
  if(error&&!owner->first_state_stop_cleanup_error)owner->first_state_stop_cleanup_error=error;owner->first_state_stop_phase=3;
 }
 if(owner->first_state_stop_phase==3){int committed=0;error=ssx3_sound_clock_advance(&owner->inherited.clock,&committed);
  if(!committed)return error?error:EBUSY;
  if(error&&!owner->first_state_stop_cleanup_error)owner->first_state_stop_cleanup_error=error;owner->first_state_stop_phase=4;
 }
 if(owner->first_state_stop_phase==4){
  if(!owner->inherited.effects.count)return EINVAL;
  struct ssx3_script_sound_effect *effect=&owner->inherited.effects.states[0];
  if(effect->state==1)owner->first_state_stop_reset_started=1;
  if(owner->first_state_stop_reset_started){int consumed=0;error=ssx3_script_sound_effects_reset_continue(&owner->inherited.effects,0,&consumed);
   if(effect->reset_error&&!owner->first_state_stop_cleanup_error)owner->first_state_stop_cleanup_error=effect->reset_error;
   if(!consumed)return error?error:EBUSY;if(error&&!owner->first_state_stop_cleanup_error)owner->first_state_stop_cleanup_error=error;}
  owner->first_state_stop_reset_started=0;owner->first_state_stop_phase=0;
  owner->first_state_load_phase=0;owner->first_state_gain_index=0;owner->first_state_bank_index=0;*done=1;return 0;
 }
 return EINVAL;
}
int ssx3_native_sound_context_first_state_stop_continue(struct ssx3_native_sound_context *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);
 if(!owner||!owner->process||owner->process->published!=owner||!owner->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 int done=0,error=first_state_stop(owner,&done);out->completed=(unsigned)done;
 out->operation_error=owner->first_state_load_error?owner->first_state_load_error:owner->first_state_stop_error;
 out->cleanup_error=owner->first_state_stop_cleanup_error;
 if(done){owner->first_state_load_error=owner->first_state_stop_error=owner->first_state_stop_cleanup_error=0;return out->cleanup_error;}
 return error?error:EBUSY;
}
int ssx3_native_sound_context_first_state_stop(struct ssx3_native_sound_context *owner)
{
 struct ssx3_sound_cancel_outcome out={0};int error=ssx3_native_sound_context_first_state_stop_continue(owner,&out);
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_native_sound_context_frame(struct ssx3_native_sound_context *owner,float elapsed)
{
 if(!owner||!owner->process||owner->process->published!=owner||!owner->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 if(owner->source_frame_aborting)return ECANCELED;
 if(owner->source_frame_error)return owner->source_frame_error;
 if(owner->finish_deferred.error)return owner->finish_deferred.error;
 if(owner->finish_dispatch.error){if(!owner->source_frame_error)owner->source_frame_error=owner->finish_dispatch.error;return owner->source_frame_error;}
 int event_status=0;int status_error=ssx3_sound_gameplay_events_status(owner,&event_status);if(status_error)return status_error;if(event_status)return event_status;
 if(owner->process->retiring||owner->source_stopped||owner->source_executing||owner->transition_music.stage||owner->low_pause_stage||owner->low_pause_cleanup_stage||owner->low_pause_error||
    (owner->sound_pause.stage&&!(owner->source_update_active&&owner->source_update_phase==8&&owner->gameplay_frame_phase==9))||
    (owner->countdown_one.stage&&!(owner->script_music.consuming==1&&owner->source_update_active&&owner->source_update_phase==8)))return EBUSY;
 owner->source_executing=1;
 if(!owner->source_update_active){owner->source_update_active=1;owner->source_update_phase=0;owner->source_update_elapsed=elapsed;}
 else if(memcmp(&owner->source_update_elapsed,&elapsed,sizeof elapsed))return owner->source_executing=0,EBUSY;
 int error=0;
 if(!owner->process->world){error=EINVAL;goto done;}
 if(!owner->source_flash_state)
  owner->source_flash_state=ssx3_render_flash_take_sound_trigger(owner->process->world)?1:2;
 if(owner->source_flash_state==1){
  struct ssx3_audio_voice_pool *pool=owner->process->device.tick.pool;
  struct ssx3_audio_channel_actor *actor=pool?pool->actor:NULL;
  if(!actor||!owner->inherited.monitors||owner->inherited.effects.count<=8){error=EINVAL;goto done;}
  /* 10FFE0 first checks the old handle. A matching mode-one monitor needs
   * its real FE390 timed retirement before its record may be reused. */
  error=ssx3_native_audio_actor_lock(actor);if(error)goto done;
  int live=owner->flash_handle>=0&&pool_lookup_locked(pool,(uint32_t)owner->flash_handle)!=NULL;
  int unlock=ssx3_native_audio_actor_unlock(actor);if(unlock){error=unlock;goto done;}
  if(live){error=ssx3_sound_inherited_stop_effect_monitor(&owner->inherited,owner->flash_handle);if(error)goto done;}
  error=ssx3_sound_context_push(&owner->inherited.context);if(error)goto done;
  owner->flash_frame_active=1;
  int32_t frame=owner->inherited.context.depth;owner->flash_frame=frame;
  owner->inherited.context.volume_control[frame]=&owner->settings.values[5].effective;
  int32_t original_volume=owner->inherited.context.base_volume[frame];
  error=ssx3_sound_context_scale_volume(&owner->inherited.context,*owner->inherited.context.volume_control[frame]);
  if(error){owner->source_flash_state=3;goto done;}
  struct ssx3_script_sound_effect *effect=&owner->inherited.effects.states[8];
  int32_t bank=effect->state==1?effect->bank_slot:-1;
  struct ssx3_audio_event_result result=ssx3_audio_event_start_owned(&owner->process->device.banks,pool,
   &owner->process->device.notifications,&owner->process->device.random,
   (int16_t)bank,16,&owner->inherited.context.current[frame],&owner->flash_retained);
  owner->flash_launch_started=1;
  owner->flash_launch_handle=result.game_result;
  /* Native failures and an accepted voice must never replay 18F130. */
  if(result.native_error||result.partial){owner->source_flash_state=3;error=result.native_error?result.native_error:EIO;goto done;}
  if(result.game_result>=0){
   owner->source_flash_state=3;
   struct ssx3_sound_bank_monitor *monitor=NULL;
   error=ssx3_sound_monitor_open_effect(&owner->inherited,result.game_result,-1,16,original_volume,&monitor);
   owner->flash_monitor=monitor;if(error)goto done;
   if(monitor){
    /* FF870 reloads the actual effect slot after FEF30's operations. */
    effect=&owner->inherited.effects.states[8];
    monitor->bank_slot=effect->state==1?effect->bank_slot:-1;
   }
  }
  error=ssx3_sound_context_pop(&owner->inherited.context);if(error){owner->source_flash_state=3;goto done;}
  owner->flash_frame_active=0;owner->flash_handle=result.game_result;owner->flash_launch_started=0;owner->flash_monitor=NULL;owner->source_flash_state=2;
 }
 if(owner->source_flash_state==3){error=ENOTSUP;goto done;}
 /* FFEB0's initial Source path: FD000, 101A60, the monitor callback,
  * 104F10, 107AF0, then 11B950. Active loader, event groups, sequence,
  * and scheduled callbacks require their actual later consumers. */
 if(owner->source_update_phase==0){owner->source_ffeb0_started=1;struct ssx3_sound_loader *loader=&owner->inherited.loader;
  error=ssx3_sound_loader_update(loader);
  int terminal=loader->operation_error?loader->operation_error:loader->cleanup_error?loader->cleanup_error:loader->start_error?loader->start_error:loader->prepare_error?loader->prepare_error:loader->finish_error;
  if(loader->request&&!terminal){struct ssx3_native_async_file_retirement status={0};(void)ssx3_native_async_file_retirement_status(loader->request,&status);terminal=status.operation_error?status.operation_error:status.cleanup_error;}
  if(terminal){if(!owner->source_frame_error)owner->source_frame_error=terminal;error=terminal;}
  if(error)goto done;owner->source_update_phase=1;
 }
 if(owner->source_update_phase==1){
  if(owner->events.event_group_count<0||(!owner->events.event_groups&&owner->events.event_group_count)){error=EINVAL;goto done;}
  while(owner->group_update_cursor<(size_t)owner->events.event_group_count){
   error=ssx3_world_audio_group_update(owner->events.event_groups,(unsigned)owner->group_update_cursor);
   if(error)goto done;++owner->group_update_cursor;
  }
  owner->group_update_cursor=0;owner->source_update_phase=2;
 }
 if(owner->source_update_phase==2){
  /* FFEB0 virtual +10 is FFF60; 806B9 supplies the actual 0.02f
   * argument, and the live high-level pause selector can replace it by 0. */
  elapsed=owner->source_update_elapsed;
  if(owner->monitor_pause_selector)elapsed=0.0f;
  error=ssx3_sound_inherited_update_monitors(&owner->inherited,elapsed);if(error)goto done;
  owner->source_update_phase=3;
 }
 if(owner->source_update_phase==3){error=update_music_sequence(owner);if(error)goto done;owner->source_update_phase=4;}
 if(owner->source_update_phase==4){error=owner->speech_reload_active?0:ssx3_sound_speech_update_initial(&owner->speech,&owner->process->speech_schedule,&owner->process->speech_banks,&ssx3_process_speech_selection_flag);if(error)goto done;owner->source_update_phase=5;}
 if(owner->source_update_phase==5){
  struct ssx3_audio_channel_actor *actor=owner->inherited.clock.actor;
  error=actor?ssx3_native_audio_actor_lock(actor):EINVAL;if(error)goto done;
  struct ssx3_native_strm_retirement child={0};error=ssx3_sound_streams_update_continue(&owner->streams,&child);
  if(child.completed)owner->source_update_phase=6;
  int terminal=child.operation_error?child.operation_error:child.cleanup_error;
  if(terminal&&!owner->source_frame_error)owner->source_frame_error=terminal;
  int unlock=ssx3_native_audio_actor_unlock(actor);if(unlock&&!owner->source_frame_error)owner->source_frame_error=unlock;
  if(!error)error=unlock;if(owner->source_frame_error){error=owner->source_frame_error;goto done;}
  if(error)goto done;if(!child.completed){error=EBUSY;goto done;}
 }
 if(owner->source_update_phase==6){
  struct ssx3_sound_master_settings *settings=&owner->settings;
  if(settings->monitored_stream!=3){
   int32_t index=settings->monitored_stream;
   if(index<0||(size_t)index>=owner->streams.count){error=EINVAL;goto done;}
   struct ssx3_audio_track_query_result track;
   error=ssx3_sound_streams_first_track_query(&owner->streams,(size_t)index,&track);if(error)goto done;
   if(!settings->monitor_seen){if(track.state==2)settings->monitor_seen=1;}
   else if(track.state!=2)
    ssx3_sound_settings_monitor(settings,3,ssx3_process_sound_monitor_release_seconds,1.0f);
  }
  owner->source_update_phase=7;
 }
 if(owner->source_update_phase==7){
  ssx3_sound_settings_update_fade(&owner->settings);
  ssx3_sound_settings_update_factors(&owner->settings);
  owner->source_update_phase=8;
 }
 if(owner->source_update_phase==8){
  struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
  /* A published GameModule is direct backing for Source's +74 test.
   * The startup empty-slot proof is required only to classify NULL. */
  if(!process||(!process->gameplay&&!process->state_slots_initialized)){error=EINVAL;goto done;}
  if(process->gameplay){error=ssx3_native_sound_gameplay_ordered_prefix(owner);if(error)goto done;}
  owner->source_update_phase=9;
 }
 if(owner->source_update_phase==9){
  /* 10B7A0: its enabled sample-table branch needs the source game-loop
   * time/producer; its constructor initializes the branch disabled. */
  if(owner->duck_active){error=ENOTSUP;goto done;}
  if(owner->duck_phase<1){
   int32_t next=(int32_t)((uint32_t)owner->duck_phase+1u);
   float value=next==1?owner->duck_target:
    ssx3_native_original_add_f32(owner->duck_step,owner->duck_from);
   if(next!=1)owner->duck_from=value;
   if(!ssx3_native_float_equal(owner->duck_value,value)){
    ssx3_sound_settings_fade(&owner->settings,1,value,0.0f);owner->duck_value=value;
   }
   owner->duck_phase=next;
  }
  owner->source_update_active=owner->source_update_phase=owner->source_flash_state=owner->source_ffeb0_started=0;
 }
done:owner->source_executing=0;if(owner->finish_dispatch.error&&!owner->source_frame_error)owner->source_frame_error=owner->finish_dispatch.error;
 if(error&&error!=EBUSY&&error!=EAGAIN){
  fprintf(stderr,"SOUND_FRAME_FAILURE error=%d phase=%u flash=%u group=%zu gameplay_phase=%u duck=%u deferred=%d dispatch=%d latched=%d\n",
   error,owner->source_update_phase,owner->source_flash_state,owner->group_update_cursor,
   owner->gameplay_frame_phase,owner->duck_active,owner->finish_deferred.error,owner->finish_dispatch.error,owner->source_frame_error);
  if(!owner->source_frame_error)owner->source_frame_error=error;
 }
 return owner->source_frame_error?owner->source_frame_error:error;
}
int ssx3_native_sound_context_update_initial(struct ssx3_native_sound_context *owner)
{
 const uint32_t bits=UINT32_C(0x3ca3d70a);float elapsed;memcpy(&elapsed,&bits,sizeof elapsed);
 return ssx3_native_sound_context_frame(owner,elapsed);
}
int ssx3_native_sound_world_frame(struct ssx3_native_sound_context *owner)
{
 if(!owner||!owner->process||owner->process->published!=owner||!owner->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 if(owner->source_update_active||owner->source_executing||owner->low_pause_stage||owner->low_pause_cleanup_stage||owner->low_pause_error||owner->sound_pause.stage)return EBUSY;
 if(!owner->process->world_audio)return ENODATA;
 if(owner->world_frame_error)return owner->world_frame_error;
 int e=ssx3_world_audio_group_tick(owner,owner->process->world_audio,owner->sound_pause_low_active);
 if(e){struct ssx3_world_audio_process *w=owner->process->world_audio;fprintf(stderr,"SOUND_WORLD_FRAME_FAILURE error=%d tick=%u cursor=%u published=%d paused=%u context_depth=%d latched=%d\n",e,w->tick_active,w->tick_cursor,w->published!=NULL,owner->sound_pause_low_active,owner->inherited.context.depth,owner->world_frame_error);}if(e&&e!=EBUSY&&e!=EAGAIN)owner->world_frame_error=e;return e;
}
static int sound_frame_abort(struct ssx3_native_sound_context *owner,int *done)
{
 *done=0;if(owner->source_executing)return EBUSY;
 int e=0;struct ssx3_audio_voice_pool *pool=owner->process->device.tick.pool;
 if(owner->source_flash_state==3||owner->flash_frame_active||owner->flash_retained.count){
  if(!pool||!pool->actor)return ENODEV;
  e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
  if(owner->flash_monitor){struct ssx3_sound_monitor_outcome child={0};
   e=ssx3_sound_monitor_reset(&owner->inherited,owner->flash_monitor,&child);
   if(child.consumed_error&&!owner->source_frame_cleanup_error)owner->source_frame_cleanup_error=child.consumed_error;
   if(child.backend_completed){owner->flash_monitor=NULL;owner->flash_launch_handle=-1;}
   if(!child.backend_completed)goto flash_unlock;
  }
  if(owner->flash_launch_started&&owner->flash_launch_handle>=0){
   struct ssx3_audio_voice_group *v=pool_lookup_locked(pool,(uint32_t)owner->flash_launch_handle);
   int x=v?ssx3_audio_voice_pool_release_locked(pool,v):0;
   if(x){if(!e)e=x;goto flash_unlock;}owner->flash_launch_handle=-1;
  }
  if(owner->flash_frame_active){
   if(owner->inherited.context.depth!=owner->flash_frame){if(!e)e=EBUSY;goto flash_unlock;}
   int x=ssx3_sound_context_pop(&owner->inherited.context);if(x){if(!e)e=x;goto flash_unlock;}owner->flash_frame_active=0;
  }
  if(owner->flash_retained.count||owner->flash_retained.cleanup_error){struct ssx3_sound_cancel_outcome child={0};int x=ssx3_audio_event_retained_abort_continue(pool,&owner->flash_retained,&child);
   retain_cancel_result(&owner->source_frame_error,&owner->source_frame_cleanup_error,&child);
   if(x&&!e)e=x;if(!child.completed){if(!e)e=EBUSY;goto flash_unlock;}
  }
  owner->flash_launch_started=0;owner->source_flash_state=2;
flash_unlock:
  {int x=ssx3_native_audio_actor_unlock(pool->actor);if(x&&!owner->source_frame_cleanup_error)owner->source_frame_cleanup_error=x;if(!e)e=x;}
  if(e)return e;
 }
 if(!owner->source_update_active){owner->source_frame_aborting=owner->source_frame_prepared=0;*done=1;return 0;}
 if(owner->source_update_phase==1&&owner->events.event_groups){struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_world_audio_group_quiesce_continue(owner->events.event_groups,&child);
  retain_cancel_result(&owner->source_frame_error,&owner->source_frame_cleanup_error,&child);
  if(!child.completed)return e?e:EBUSY;
 }
 if(owner->source_update_phase==0&&owner->source_ffeb0_started){struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_sound_loader_retire_continue(&owner->inherited.loader,&child);
  retain_cancel_result(&owner->source_frame_error,&owner->source_frame_cleanup_error,&child);
  if(!child.completed)return e?e:EBUSY;
 }
 if(owner->source_update_phase==4){struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_sound_speech_abort_update_continue(&owner->speech,&owner->process->speech_schedule,&child);
  retain_cancel_result(&owner->source_frame_error,&owner->source_frame_cleanup_error,&child);
  if(!child.completed)return e?e:EBUSY;
 }
 if(owner->source_update_phase==5){
  struct ssx3_audio_channel_actor *actor=owner->inherited.clock.actor;if(!actor)return ENODEV;
  e=ssx3_native_audio_actor_lock(actor);if(e)return e;
  struct ssx3_native_strm_retirement child={0};e=ssx3_sound_streams_abort_update_continue(&owner->streams,&child);
  if(child.operation_error&&!owner->source_frame_error)owner->source_frame_error=child.operation_error;
  if(child.cleanup_error&&!owner->source_frame_cleanup_error)owner->source_frame_cleanup_error=child.cleanup_error;
  int x=ssx3_native_audio_actor_unlock(actor);if(x&&!owner->source_frame_cleanup_error)owner->source_frame_cleanup_error=x;
  if(!child.completed)return e?e:x?x:EBUSY;
 }
 if(owner->source_update_phase==2&&owner->inherited.monitor_update_active){
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_gameplay_abort_monitor_continue(owner,NULL,&child);
  retain_cancel_result(&owner->source_frame_error,&owner->source_frame_cleanup_error,&child);
  if(!child.completed)return e?e:EBUSY;
  struct ssx3_sound_inherited *inherited=&owner->inherited;
  if(inherited->monitor_update_executing||inherited->monitor_callback.invoke)return EBUSY;
  if(inherited->monitor_update_cursor>=64||!inherited->monitors)return EINVAL;
  struct ssx3_audio_channel_actor *actor=inherited->clock.actor;if(!actor)return ENODEV;
  e=ssx3_native_audio_actor_lock(actor);if(e)return e;
  struct ssx3_sound_monitor_outcome result={0};
  e=ssx3_sound_monitor_reset(inherited,&inherited->monitors[inherited->monitor_update_cursor],&result);
  if(result.consumed_error&&!owner->source_frame_cleanup_error)owner->source_frame_cleanup_error=result.consumed_error;
  int x=ssx3_native_audio_actor_unlock(actor);if(x&&!owner->source_frame_cleanup_error)owner->source_frame_cleanup_error=x;
  if(!result.backend_completed)return e?e:x?x:EBUSY;
  inherited->monitor_update_aborted=0;inherited->monitor_update_active=0;
  inherited->monitor_update_cursor=0;inherited->monitor_callback_done=0;
  inherited->monitor_callback=(struct ssx3_sound_monitor_callback){0};
 }
 if(owner->source_update_phase==3||owner->source_update_phase==8)return owner->source_frame_error?owner->source_frame_error:ENOTSUP;
 owner->group_update_cursor=0;owner->source_update_active=owner->source_update_phase=owner->source_flash_state=owner->source_ffeb0_started=0;
 owner->source_frame_aborting=owner->source_frame_prepared=0;*done=1;return 0;
}
int ssx3_native_sound_frame_abort_continue(struct ssx3_native_sound_context *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);
 if(!owner||!owner->process||owner->process->published!=owner||!owner->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 int done=0,e=sound_frame_abort(owner,&done);out->completed=(unsigned)done;
 out->operation_error=owner->source_frame_error;out->cleanup_error=owner->source_frame_cleanup_error;
 if(done){owner->source_frame_error=owner->source_frame_cleanup_error=0;return out->cleanup_error;}
 return e?e:EBUSY;
}
int ssx3_native_sound_frame_abort(struct ssx3_native_sound_context *owner,int *done)
{
 if(!done)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_sound_frame_abort_continue(owner,&out);
 *done=(int)out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_native_sound_frame_prepare_retire_continue(struct ssx3_native_sound_context *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);
 if(!owner||!owner->process||owner->process->published!=owner||!owner->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 if(owner->source_executing)return EBUSY;
 if(owner->source_frame_prepared){out->completed=1;out->operation_error=owner->source_frame_error;out->cleanup_error=owner->source_frame_cleanup_error;return out->cleanup_error;}
 owner->source_frame_aborting=1;int pending=0,done=0,e=sound_frame_abort(owner,&done);
 if(done){owner->source_frame_aborting=owner->source_frame_prepared=1;out->completed=1;goto result;}
 if(!owner->source_update_active||(owner->source_update_phase!=8&&owner->source_update_phase!=3))goto result;
 struct ssx3_sound_cancel_outcome child={0};
 e=ssx3_sound_gameplay_events_cancel_continue(owner,&child);retain_cancel_result(&owner->source_frame_error,&owner->source_frame_cleanup_error,&child);if(!child.completed){pending=child.pending;goto result;}
 e=ssx3_sound_finish_dispatch_cancel_continue(owner,&child);retain_cancel_result(&owner->source_frame_error,&owner->source_frame_cleanup_error,&child);if(!child.completed){pending=child.pending;goto result;}
 e=ssx3_sound_finish_rank_speech_cancel_continue(owner,&child);retain_cancel_result(&owner->source_frame_error,&owner->source_frame_cleanup_error,&child);if(!child.completed){pending=child.pending;goto result;}
 e=ssx3_sound_gameplay_abort_monitor_continue(owner,NULL,&child);retain_cancel_result(&owner->source_frame_error,&owner->source_frame_cleanup_error,&child);if(!child.completed){pending=child.pending;goto result;}
 if(owner->gameplay_frame_phase==5){e=ssx3_sound_gameplay_pending_music_abort_continue(owner,&child);
  retain_cancel_result(&owner->source_frame_error,&owner->source_frame_cleanup_error,&child);if(!child.completed){pending=child.pending;goto result;}}
 if(owner->gameplay_frame_phase==9&&owner->sound_pause.stage){e=ssx3_sound_gameplay_pause_abort_continue(owner,&child);
  retain_cancel_result(&owner->source_frame_error,&owner->source_frame_cleanup_error,&child);if(!child.completed){pending=child.pending;goto result;}}
 owner->source_frame_prepared=1;out->completed=1;
result:
 out->operation_error=owner->source_frame_error;out->cleanup_error=owner->source_frame_cleanup_error;out->pending=pending&&!out->operation_error&&!out->cleanup_error;
 if(done)owner->source_frame_error=owner->source_frame_cleanup_error=0;
 return out->completed?out->cleanup_error:e?e:EBUSY;
}
int ssx3_native_sound_frame_prepare_retire(struct ssx3_native_sound_context *owner,int *prepared)
{
 if(!prepared)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_sound_frame_prepare_retire_continue(owner,&out);
 *prepared=(int)out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_native_sound_world_frame_abort_continue(struct ssx3_native_sound_context *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);
 if(!owner||!owner->process||owner->process->published!=owner||!owner->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 struct ssx3_world_audio_process *w=owner->process->world_audio;if(!w)return ENODATA;
 if(!w->tick_active&&!owner->world_frame_error&&!owner->world_frame_cleanup_error){out->completed=1;return 0;}
 struct ssx3_sound_cancel_outcome child={0};int e=ssx3_world_audio_group_retire_all_continue(owner,w,&child);
 retain_cancel_result(&owner->world_frame_error,&owner->world_frame_cleanup_error,&child);
 out->operation_error=owner->world_frame_error;out->cleanup_error=owner->world_frame_cleanup_error;
 if(!child.completed)return e?e:EBUSY;
 out->completed=1;owner->world_frame_error=owner->world_frame_cleanup_error=0;return out->cleanup_error;
}
int ssx3_native_sound_world_frame_abort(struct ssx3_native_sound_context *owner,int *done)
{
 if(!done)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_sound_world_frame_abort_continue(owner,&out);
 *done=(int)out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_native_sound_context_stop_source(struct ssx3_native_sound_context *owner)
{
 if(!owner||!owner->process||owner->process->published!=owner||!owner->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(owner->process->callbacks))return EPERM;
 if(owner->process->avalanche_borrowers)return EBUSY;
 if(owner->source_stopped)return 0;
 if(owner->source_executing)return EBUSY;
 if(owner->countdown_one.stage){const void *caller=owner->countdown_one.caller;struct ssx3_sound_cancel_outcome child={0};int e=0,owned=1;
  if(caller==&owner->script_music)e=ssx3_sound_gameplay_pending_music_abort_continue(owner,&child);
  else if(caller==&owner->chartune)e=ssx3_sound_chartune_abort_continue(owner,&child);
  else if(caller==&owner->transition_music)e=ssx3_sound_gameplay_transition_music_abort_continue(owner,&child);
  else if(caller==&owner->gameplay_query_start||caller==&owner->gameplay_query_start.mode_op)e=ssx3_sound_gameplay_queries_abort_start_continue(owner,&child);
  else if(caller==owner->gameplay_queries&&owner->gameplay_queries)e=ssx3_sound_gameplay_query_player_abort_continue(owner,&child);
  else if(caller==&owner->challenge_sound&&owner->challenge_sound.owner&&!owner->process->script_operations)e=ssx3_sound_challenge_abort_continue(owner,owner->challenge_sound.owner,&child);
  else if(caller==&owner->gameplay_events&&owner->gameplay_events.event_owner==owner)e=ssx3_sound_gameplay_events_abort_owned_continue(owner,owner,&child);
  else owned=0;
  if(owned){retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 }
 if(owner->process->script_operations||owner->process->player_borrowers)return EBUSY;
 if(owner->process->module_borrowers||owner->game_audio.map_in_use)return EBUSY;
 if((owner->startgate.caller&&owner->startgate.caller!=owner)||
    (owner->countdown_one.stage&&owner->countdown_one.caller!=owner)||
    (owner->gameplay_start.stage&&owner->gameplay_start.caller!=owner)||
    (owner->gameplay_events.event_owner&&owner->gameplay_events.event_owner!=owner)||
    (owner->low_pause_owner&&owner->low_pause_owner!=owner))return EBUSY;
 if(owner->low_pause_stage||owner->low_pause_cleanup_stage||owner->low_pause_error||
    (owner->sound_pause_low_active&&!owner->sound_pause.stage&&!owner->music_pause_active)){
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_low_pause_abort_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;
 }
 if(owner->sound_pause_owner||owner->sound_pause.stage||owner->inherited.pause_active||owner->music_pause_active||owner->sound_pause_low_active||owner->low_pause_stage||owner->low_pause_cleanup_stage||owner->low_pause_error)return EBUSY;
 if(owner->contact_monitor.launch_active||owner->contact_monitor.frame_active||owner->contact_monitor.retained.count||owner->contact_monitor.monitor||owner->inherited.context.push_blocked){
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_contact_monitor_abort_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;
 }
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_gameplay_events_cancel_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_finish_dispatch_cancel_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_finish_rank_speech_cancel_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 if(owner->source_executing)return EBUSY;
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_countdown_music_one_abort_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_chartune_abort_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_gameplay_transition_music_abort_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_startgate_cancel_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_startgate_session_speech_cancel_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_player_finish_abort_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 if(owner->challenge_sound.stage){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_challenge_abort_continue(owner,owner->challenge_sound.owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 if(owner->challenge_prompt.stage){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_challenge_prompt_abort_continue(owner,owner->challenge_prompt.owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 if(owner->challenge_object_cue.active){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_challenge_object_cue_abort_continue(owner,owner->challenge_object_cue.owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_sound_context_cancel_gameplay_start_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_gameplay_begin_tail_abort_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_gameplay_queries_abort_start_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 if(owner->world_start.load_stage||owner->world_start.retire_stage||owner->world_buffer_stage||owner->gameplay_queries||owner->gameplay_retire.stage)return EBUSY;
 if(owner->world_start.error||owner->world_buffer_error){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_sound_context_retire_world_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 if(owner->source_update_active||owner->source_flash_state==1||owner->source_flash_state==3){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_sound_frame_abort_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 if(owner->player_special.launch_active||owner->player_special.pending_stop){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_sound_player_special_reset_continue(owner,&owner->player_special,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;
 }
 if(owner->game_audio.music_select_active||owner->game_audio.music_select_constructing)return EBUSY;
 if(owner->game_audio.stop_owner||owner->game_audio.stop_abort_active)return EBUSY;
 if(owner->game_audio.loop_stop_owner&&owner->game_audio.loop_stop_owner!=&owner->source_stopped)return EBUSY;
 if(owner->game_audio.music_loop_stop_phase){struct ssx3_sound_cancel_outcome child={0};int admitted=0;
  int e=ssx3_native_game_audio_stop_music_loop_owned_outcome_continue(&owner->game_audio,&owner->source_stopped,&admitted,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;
 }
 if(owner->game_audio.music_loop_launch.launch_active){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_player_special_reset_continue(owner,&owner->game_audio.music_loop_launch,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;
 }
 if(owner->player_queue_evict.active){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_player_queue_abort_eviction_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
 {struct ssx3_sound_cancel_outcome child={0};int error=ssx3_sound_object_stop_abort_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return error?error:EBUSY;}
 if(owner->object_abort.active)return EBUSY;
 {int done=0,error=ssx3_sound_surface_abort(owner,&done);
  if(owner->surface.cleanup_error&&!owner->process->retirement_error)owner->process->retirement_error=owner->surface.cleanup_error;
  if(!done)return error?error:EBUSY;if(error&&!owner->process->retirement_error)owner->process->retirement_error=error;}
 {struct ssx3_sound_cancel_outcome child={0};int error=ssx3_sound_gameplay_abort_monitor_continue(owner,NULL,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return error?error:EBUSY;}
 int error=ssx3_sound_speech_can_stop_source(&owner->speech);if(error)return error;
 {struct ssx3_audio_channel_actor *actor=owner->inherited.clock.actor;
  if(!actor)return ENODEV;error=ssx3_native_audio_actor_lock(actor);if(error)return error;
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_delayed_cue_abort_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);
  if(child.completed)e=ssx3_sound_clock_retire_source(&owner->inherited.clock);
  int unlock=ssx3_native_audio_actor_unlock(actor);
  if(unlock&&!owner->process->retirement_error)owner->process->retirement_error=unlock;
  if(!child.completed||e||unlock)return e?e:unlock?unlock:EBUSY;}
 owner->source_stopped=1;owner->source_update_active=owner->source_update_phase=0;
 owner->gameplay_frame_phase=owner->gameplay_frame_index=owner->gameplay_frame_pause_pending=0;owner->gameplay_frame_error=0;return 0;
}
/* Close a parser only after its real file owner retires. A Source callback
 * error can accompany a consumed close; keep that diagnostic while freeing
 * the parser's remaining native allocation. */
static int close_music_input(struct ssx3_native_sound_process *process,
 struct ssx3_native_music_config_file *input)
{
 if(!input->channel)return 0;
 struct ssx3_native_file *before=input->file;
 if(ssx3_native_music_config_file_close(input))return 0;
 int error=input->result.native_error?input->result.native_error:EIO;
 if(!before||input->file)return error;
 if(!process->retirement_error)process->retirement_error=error;
 return ssx3_native_music_config_file_close(input)?0:(input->result.native_error?input->result.native_error:EIO);
}
static int sound_process_close_operation(struct ssx3_native_sound_process *process)
{
 if(!process)return EINVAL;
 if(process->script_operations)return EBUSY;
 struct ssx3_native_sound_context *owner=process->published?process->published:process->constructing;
 if(owner){
  if(owner->sound_pause_owner||owner->sound_pause.stage||owner->inherited.pause_active||owner->music_pause_active||owner->sound_pause_low_active||owner->low_pause_stage||owner->low_pause_cleanup_stage||owner->low_pause_error)return EBUSY;
  if(owner->contact_monitor.launch_active||owner->contact_monitor.frame_active||owner->contact_monitor.retained.count||owner->contact_monitor.monitor||owner->inherited.context.push_blocked)return EBUSY;
  if(owner->scene18.stage||owner->scene11.stage||owner->scene_marker.stage||owner->chartune.stage||owner->transition_music.stage||owner->scene18_retry_timers||owner->gameplay_events.callback3_phase)return EBUSY;
  if(owner->delayed_special.launch_active||owner->delayed_special.launch_frame_active||owner->delayed_special.launch_retained.count||owner->delayed_special.launch_monitor||owner->delayed_reservation_active)return EBUSY;
  if(owner->game_audio.music_loop_launch.launch_active||owner->game_audio.music_loop_launch.launch_frame_active||owner->game_audio.music_loop_launch.launch_retained.count||owner->game_audio.music_loop_launch.launch_monitor||owner->game_audio.music_select_active||owner->game_audio.music_select_constructing)return EBUSY;
  if(owner->game_audio.stop_owner||owner->game_audio.loop_stop_owner||owner->game_audio.stop_abort_active||owner->game_audio.stop_phase||owner->game_audio.music_loop_stop_phase||owner->game_audio.map_in_use)return EBUSY;
  if(owner->gameplay_queries||owner->gameplay_query_start.stage||owner->gameplay_begin_tail.stage||owner->gameplay_reset.stage||owner->gameplay_retire.stage)return EBUSY; /* 10C310 must retire live world queries first. */
  if(owner->player_special.launch_active||owner->player_special.pending_stop)return EBUSY;
 if(owner->player_queue_evict.active){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_player_queue_abort_eviction_continue(owner,&child);
  retain_cancel_result(&owner->process->retirement_operation_error,&owner->process->retirement_error,&child);if(!child.completed)return e?e:EBUSY;}
  if(process->published&&!owner->source_stopped)return EBUSY;
  {int done=0,error=ssx3_sound_surface_abort(owner,&done);
  if(owner->surface.cleanup_error&&!owner->process->retirement_error)owner->process->retirement_error=owner->surface.cleanup_error;
  if(!done)return error?error:EBUSY;if(error&&!owner->process->retirement_error)owner->process->retirement_error=error;}
  if(owner->bank_listener_installed){
   struct ssx3_audio_channel_actor *actor=process->device.notifications.actor;
   int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
   error=ssx3_audio_bank_notify_remove_locked(&process->device.notifications,high_level_bank_listener,process);
   if(!error)owner->bank_listener_installed=0;
   int unlock=ssx3_native_audio_actor_unlock(actor);if(error||unlock)return error?error:unlock;
  }
  /* A failed language replacement may already have retired a prefix of
   * these same speech owners. Continue their real retirement on close; do
   * not reopen the archive or reconstruct speech during shutdown. */
  if(owner->speech_reload_phase){
   if(owner->speech_reload_phase<=4)owner->speech_shutdown_step=owner->speech_reload_phase;
   owner->speech_reload_phase=0;
  }
  /* 108570 retires the two actual instance banks before 1A0220 clears
   * callbacks/registry, then releases the backing allocation. Each step
   * retains its committed progress if a native owner cannot yet retire. */
  if(process->speech_schedule.started||owner->speech_shutdown_step){
   int error=0;
   error=ssx3_speech_schedule_release_failed_borrow(&process->speech_schedule);if(error)return error;
   if(!owner->speech_shutdown_step){struct ssx3_sound_cancel_outcome child={0};int timer_wait=0;
    error=ssx3_sound_speech_retire_voices_continue(&owner->speech,&timer_wait,&child);
    retain_cancel_result(&process->retirement_operation_error,&process->retirement_error,&child);
    if(!child.completed)return error?error:EBUSY;owner->speech_shutdown_step=1;}
   if(owner->speech_shutdown_step==1){error=ssx3_speech_schedule_stop(&process->speech_schedule);if(error)return error;owner->speech_shutdown_step=2;}
   if(owner->speech_shutdown_step==2){ssx3_speech_events_reset(&process->speech_events);owner->speech_shutdown_step=3;}
   if(owner->speech_shutdown_step==3){error=ssx3_speech_banks_close(&process->speech_banks);if(error)return error;owner->speech_shutdown_step=4;}
   if(owner->speech_shutdown_step==4){struct ssx3_sound_cancel_outcome child={0};error=ssx3_sound_speech_release_voices_continue(&owner->speech,&child);
    retain_cancel_result(&process->retirement_operation_error,&process->retirement_error,&child);
    if(!child.completed)return error?error:EBUSY;owner->speech_shutdown_step=0;}
  }
  /* Remaining later constructor effects are not yet admitted. */
  if(owner->phase>15)return ENOTSUP;
  {int error=close_language_archive(owner);if(error)return error;}
  ssx3_sound_player_queue_dispose(owner);
  {int error=close_music_input(process,&owner->mix_input);if(error)return error;}
  if(owner->world_crowd_banks.channel){
   struct ssx3_native_file *before=owner->world_crowd_banks.file;
   if(!ssx3_audio_banks_config_close(&owner->world_crowd_banks)){
    int error=owner->world_crowd_banks.result.native_error?owner->world_crowd_banks.result.native_error:EIO;
    if(!before||owner->world_crowd_banks.file)return error;
    if(!process->retirement_error)process->retirement_error=error;
    if(!ssx3_audio_banks_config_close(&owner->world_crowd_banks))return owner->world_crowd_banks.result.native_error?owner->world_crowd_banks.result.native_error:EIO;
   }
  }
  free(owner->world_crowd_name);owner->world_crowd_name=NULL;
  if(owner->first_state_banks.channel){
   struct ssx3_native_file *before=owner->first_state_banks.file;
   if(!ssx3_audio_banks_config_close(&owner->first_state_banks)){
    int error=owner->first_state_banks.result.native_error?owner->first_state_banks.result.native_error:EIO;
    if(!before||owner->first_state_banks.file)return error;
    if(!process->retirement_error)process->retirement_error=error;
    if(!ssx3_audio_banks_config_close(&owner->first_state_banks))
     return owner->first_state_banks.result.native_error?owner->first_state_banks.result.native_error:EIO;
   }
  }
  if(owner->first_state_constructing_sequence){struct ssx3_sound_cancel_outcome child={0};int error=ssx3_frontend_sequence_close_continue(&owner->first_state_constructing_sequence,&child);
   retain_cancel_result(&process->retirement_operation_error,&process->retirement_error,&child);if(!child.completed)return error?error:EBUSY;}
  if(owner->first_state_context_active){if(owner->inherited.context.depth!=owner->first_state_context_frame)return EBUSY;
   int error=ssx3_sound_context_pop(&owner->inherited.context);if(error)return error;owner->first_state_context_active=0;}
  {int error=close_music_input(process,&owner->playlist_selection_input);if(error)return error;
   error=close_music_input(process,&owner->playlist_input);if(error)return error;}
  if(owner->speech.publication){struct ssx3_sound_cancel_outcome child={0};int error=ssx3_sound_speech_close_continue(&owner->speech,&child);
   retain_cancel_result(&process->retirement_operation_error,&process->retirement_error,&child);
   if(!child.completed)return error?error:EBUSY;}
  if(owner->music.started){
   while(owner->music.sequence_load){
    void *before_load=owner->music.sequence_load;struct ssx3_native_file *before_file=owner->music.sequence_file;
    if(ssx3_native_music_context_stop_load(&owner->music))break;
    int error=owner->music.native_error?owner->music.native_error:EIO;
    if(before_load==owner->music.sequence_load&&before_file==owner->music.sequence_file)return error;
    if(!process->retirement_error)process->retirement_error=error;
   }
   for(;;){
    struct ssx3_native_file *before_file=owner->music.sequence_file,*before_input=owner->music.input.file;
    if(ssx3_native_music_context_close(&owner->music))break;
    int error=owner->music.native_error?owner->music.native_error:EIO;
    if(before_file==owner->music.sequence_file&&before_input==owner->music.input.file)return error;
    if(!process->retirement_error)process->retirement_error=error;
   }
  }
  if(process->sequence_players){int error=0;
   if(!ssx3_native_sound_sequence_close(&process->sequence_players,&error))return error?error:EIO;
   process->sequence_bound=0;process->manual_initialized=0;process->high_streams.volume_enabled=NULL;}
  if(owner->events.publication){struct ssx3_sound_cancel_outcome child={0};int error=ssx3_sound_event_owner_close_continue(&owner->events,&child);
   retain_cancel_result(&process->retirement_operation_error,&process->retirement_error,&child);if(!child.completed)return error?error:EBUSY;}
  if(owner->streams.items){struct ssx3_native_strm_retirement child={0};int error=ssx3_sound_streams_close_continue(&owner->streams,&child);
   if(child.operation_error&&!process->retirement_operation_error)process->retirement_operation_error=child.operation_error;
   if(child.cleanup_error&&!process->retirement_error)process->retirement_error=child.cleanup_error;
   if(!child.completed)return error?error:EBUSY;}
  if(owner->contact_monitor.launch_active||owner->contact_monitor.frame_active||owner->contact_monitor.retained.count||owner->contact_monitor.monitor||owner->inherited.context.push_blocked)return EBUSY;
  if(owner->scene18.stage||owner->scene11.stage||owner->scene_marker.stage||owner->chartune.stage||owner->transition_music.stage||owner->scene18_retry_timers||owner->gameplay_events.callback3_phase)return EBUSY;
  if(owner->delayed_special.launch_active||owner->delayed_special.launch_frame_active||owner->delayed_special.launch_retained.count||owner->delayed_special.launch_monitor||owner->delayed_reservation_active)return EBUSY;
  if(owner->game_audio.music_loop_launch.launch_active||owner->game_audio.music_loop_launch.launch_frame_active||owner->game_audio.music_loop_launch.launch_retained.count||owner->game_audio.music_loop_launch.launch_monitor||owner->game_audio.music_select_active||owner->game_audio.music_select_constructing)return EBUSY;
  if(owner->game_audio.stop_owner||owner->game_audio.loop_stop_owner||owner->game_audio.stop_abort_active||owner->game_audio.stop_phase||owner->game_audio.music_loop_stop_phase||owner->game_audio.map_in_use)return EBUSY;
  if(owner->delayed_context_started){ssx3_sound_context_close(&owner->delayed_context);owner->delayed_context_started=0;}
  if(owner->inherited.publication){struct ssx3_sound_cancel_outcome child={0};int error=ssx3_sound_inherited_close_continue(&owner->inherited,&child);
   retain_cancel_result(&process->retirement_operation_error,&process->retirement_error,&child);
   if(!child.completed)return error?error:EBUSY;}
  if(owner->events.midi_tick.monitor_references)return EBUSY;
  if(process->published==owner)process->published=NULL;
  if(process->constructing==owner)process->constructing=NULL;
  free(owner->effect_base_path);free(owner);
 }
 if(process->device.callbacks){
  struct ssx3_native_strm_retirement child={0};int error=ssx3_sound_device_shutdown_continue(&process->device,&child);
  if(child.operation_error&&!process->retirement_operation_error)process->retirement_operation_error=child.operation_error;
  if(child.cleanup_error&&!process->retirement_error)process->retirement_error=child.cleanup_error;
  if(!child.completed)return error?error:EBUSY;
  /* The actual thread and low-level output are now joined/retired. Any
   * duplicate process hooks left by repeated getters can no longer dispatch;
   * 190D01 resets that physical list on the next device initialization. */
  process->inherited.clock.current=NULL;
  process->inherited.clock.registrations=0;
  process->inherited.clock.tick_owner=NULL;
 }
 return 0;
}

int ssx3_native_sound_context_acquire_player(struct ssx3_native_sound_context *owner)
{
 if(!owner||!owner->process||owner->process->published!=owner)return EINVAL;
 struct ssx3_native_sound_process *process=owner->process;
 if(!process->callbacks||!ssx3_process_callbacks_is_actor(process->callbacks))return EPERM;
 if(process->closing||process->retiring||owner->source_stopped)return EBUSY;
 if(process->player_borrowers==UINT_MAX)return EOVERFLOW;
 ++process->player_borrowers;return 0;
}
int ssx3_native_sound_context_release_player(struct ssx3_native_sound_context *owner)
{
 if(!owner||!owner->process||owner->process->published!=owner||!owner->process->player_borrowers)return EINVAL;
 struct ssx3_native_sound_process *process=owner->process;
 if(!process->callbacks||!ssx3_process_callbacks_is_actor(process->callbacks))return EPERM;
 --process->player_borrowers;return 0;
}
struct sound_world_resource_call {struct ssx3_native_sound_process *process;int release,error,executed;};
static void sound_world_resource_on_source(void *argument)
{
 struct sound_world_resource_call *call=argument;call->executed=1;
 call->error=call->release?ssx3_native_sound_process_release_world_resource(call->process):
  ssx3_native_sound_process_acquire_world_resource(call->process);
}
static int sound_world_resource_rendezvous(struct ssx3_native_sound_process *p,int release,int *committed)
{
 if(!p->world||!p->world->renderer)return EPERM;
 struct sound_world_resource_call call={.process=p,.release=release};int error=0;
 int joined=ssx3_renderer_source_call(p->world->renderer,sound_world_resource_on_source,&call,&error);
 *committed=call.executed&&!call.error;
 if(!joined)return error?error:EIO;
 return call.error;
}
int ssx3_native_sound_process_acquire_world_resource_attempt(struct ssx3_native_sound_process *p,int *committed)
{
 if(!committed)return EINVAL;*committed=0;
 if(!p||!p->published||!p->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return sound_world_resource_rendezvous(p,0,committed);
 if(p->closing||p->retiring||p->published->source_stopped)return EBUSY;if(p->world_resource_borrowers==UINT_MAX)return EOVERFLOW;
 ++p->world_resource_borrowers;*committed=1;return 0;
}
int ssx3_native_sound_process_acquire_world_resource(struct ssx3_native_sound_process *p)
{int committed=0;return ssx3_native_sound_process_acquire_world_resource_attempt(p,&committed);}
int ssx3_native_sound_context_acquire_avalanche(struct ssx3_native_sound_context *owner)
{
 if(!owner||!owner->process||owner->process->published!=owner||!owner->process->callbacks)return EINVAL;
 struct ssx3_native_sound_process *p=owner->process;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 if(p->closing||p->retiring||owner->source_stopped)return EBUSY;
 if(p->avalanche_borrowers==UINT_MAX)return EOVERFLOW;
 ++p->avalanche_borrowers;return 0;
}
int ssx3_native_sound_context_release_avalanche(struct ssx3_native_sound_context *owner)
{
 if(!owner||!owner->process||owner->process->published!=owner||!owner->process->callbacks||!owner->process->avalanche_borrowers)return EINVAL;
 struct ssx3_native_sound_process *p=owner->process;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 --p->avalanche_borrowers;return 0;
}
int ssx3_native_sound_process_release_world_resource_attempt(struct ssx3_native_sound_process *p,int *committed)
{
 if(!committed)return EINVAL;*committed=0;
 if(!p||!p->published||!p->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return sound_world_resource_rendezvous(p,1,committed);
 if(!p->world_resource_borrowers)return EINVAL;--p->world_resource_borrowers;*committed=1;return 0;
}
int ssx3_native_sound_process_release_world_resource(struct ssx3_native_sound_process *p)
{int committed=0;return ssx3_native_sound_process_release_world_resource_attempt(p,&committed);}
static int close_process(struct ssx3_native_sound_process *process)
{
 if(!process)return EINVAL;
 if(process->closing||process->constructing_active)return EBUSY;
 if(process->callbacks){if(!ssx3_process_callbacks_is_actor(process->callbacks))return EPERM;}
 else if(process->published||process->constructing||process->device.callbacks)return EINVAL;
 if(process->script_operations||process->player_borrowers||process->world_resource_borrowers||process->avalanche_borrowers||process->module_borrowers||process->world_audio)return EBUSY;
 if(process->published&&!process->published->source_stopped)return EBUSY;
 struct ssx3_native_sound_context *owner=process->published?process->published:process->constructing;
 if(owner){
  if(owner->contact_monitor.launch_active||owner->contact_monitor.frame_active||owner->contact_monitor.retained.count||owner->contact_monitor.monitor||owner->inherited.context.push_blocked)return EBUSY;
  if(owner->scene18.stage||owner->scene11.stage||owner->scene_marker.stage||owner->chartune.stage||owner->transition_music.stage||owner->scene18_retry_timers||owner->gameplay_events.callback3_phase)return EBUSY;
  if(owner->delayed_special.launch_active||owner->delayed_special.launch_frame_active||owner->delayed_special.launch_retained.count||owner->delayed_special.launch_monitor||owner->delayed_reservation_active)return EBUSY;
  if(owner->game_audio.music_loop_launch.launch_active||owner->game_audio.music_loop_launch.launch_frame_active||owner->game_audio.music_loop_launch.launch_retained.count||owner->game_audio.music_loop_launch.launch_monitor||owner->game_audio.music_select_active||owner->game_audio.music_select_constructing)return EBUSY;
  if(owner->game_audio.stop_owner||owner->game_audio.loop_stop_owner||owner->game_audio.stop_abort_active||owner->game_audio.stop_phase||owner->game_audio.music_loop_stop_phase||owner->game_audio.map_in_use)return EBUSY;
  if(owner->source_executing||owner->inherited.monitor_update_executing||owner->inherited.clock.dispatch_depth)return EBUSY;
  int admission=ssx3_sound_speech_can_stop_source(&owner->speech);if(admission)return admission;
 }
 if(process->speech_schedule.busy||process->speech_schedule.reading)return EBUSY;
 /* These checks precede the first destructive operation; once admitted,
  * failures retain retirement so new getters cannot observe partial state. */
 if(process->published||process->constructing||process->device.callbacks)process->retiring=1;
 process->closing=1;
 int error=sound_process_close_operation(process);
 process->closing=0;
 if(error){struct ssx3_native_sound_context *live=process->published?process->published:process->constructing;
  fprintf(stderr,"sound process retirement: error=%d owner=%d speech_phase=%u sequence=%d device_phase=%u slot=%zu\n",
   error,live!=NULL,live?live->speech_shutdown_step:0,process->sequence_players!=NULL,process->device.shutdown_phase,process->device.shutdown_slot);
 }
 if(!error)process->retiring=0;
 return error;
}
int ssx3_native_sound_process_close_continue(struct ssx3_native_sound_process *process,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);int e=close_process(process);
 if(process){out->operation_error=process->retirement_operation_error;out->cleanup_error=process->retirement_error;}
 if(e)return e;
 out->completed=1;process->retirement_operation_error=process->retirement_error=0;return out->cleanup_error;
}
int ssx3_native_sound_process_close(struct ssx3_native_sound_process *process)
{
 struct ssx3_sound_cancel_outcome out={0};return ssx3_native_sound_process_close_continue(process,&out);
}

int ssx3_native_sound_speech_default_range(struct ssx3_native_sound_context *sound,
 uint8_t player_class,float *out)
{
 if(!sound||!sound->process||!out)return EINVAL;
 if(!sound->process->speech_tuning_initialized)return ENOTSUP;
 *out=sound->process->speech_default_range[player_class!=0];return 0;
}
