#include "frontend/scenes/actor.h"
#include "audio/process/sound_process.h"
#include "audio/streams/sound_streams.h"
#include "audio/streams/stream_registry.h"
#include "audio/music/voice.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/process_callbacks.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include <errno.h>
#include <string.h>

/* 106F60/106D40: CHAR is the actually constructed voice0/stream0 owner.
 * Read the real playback state; the source permits an idle stream or a
 * single playing track with fewer than500ms remaining. */
static int character_voice_ready(struct ssx3_native_sound_context *sound,int *ready)
{
 *ready=0;if(!sound->speech.voices||!sound->speech.voices[0])return 0;
 struct ssx3_audio_stream_query_result query;int error=ssx3_sound_streams_query(&sound->streams,0,&query);
 if(error)return error;if(!query.active_tracks){*ready=1;return 0;}
 if(query.active_tracks!=1)return 0;
 struct ssx3_audio_track_query_result track;
 error=ssx3_sound_streams_first_track_query(&sound->streams,0,&track);if(error)return error;
 if(track.state!=2)return 0;
 error=ssx3_sound_streams_first_track_query(&sound->streams,0,&track);if(error)return error;
 int32_t remaining=0;
 if(track.state==2){float stored=ssx3_native_original_i32_f32(track.remaining_ms);
  uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(stored));memcpy(&remaining,&bits,sizeof remaining);}
 *ready=remaining<500;return 0;
}
/* Actual117B60/117BD0. Complete records the original call's committed
 * return, including genuine volume/voice/session/mapping declines. */
static int character_event(struct ssx3_native_sound_context *sound,int32_t character,
 int confirmed,int *complete)
{
 *complete=0;
 if(!sound||!sound->process||!sound->process->callbacks||
    !ssx3_process_callbacks_is_actor(sound->process->callbacks))return EINVAL;
 struct ssx3_audio_channel_actor *actor=sound->settings.actor;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 /* FUCOMPP admits unordered without an extra quiet-NaN invalid flag. */
 if(ssx3_native_float_equal(0.0f,sound->settings.values[4].requested)){*complete=1;goto out;}
 int ready=0;error=character_voice_ready(sound,&ready);if(error)goto out;
 if(!ready){*complete=1;goto out;}
 /* The original service getter may perform real file work. Keep the
  * audio actor available while Source joins that separate owner. */
 error=ssx3_native_audio_actor_unlock(actor);if(error)return error;
 if(!confirmed){
  error=0;if(!ssx3_game_services_ensure(sound->process->services,&error)){if(!error)error=EIO;return error;}
  struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
  if(!process)return EINVAL;
  if(!process->game_mode.selection.session){*complete=1;return 0;}
 }
 error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 uint32_t event=confirmed?UINT32_C(0x20bd):UINT32_C(0x20bc);
 int accepted=0;
 error=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,(int32_t)event,NULL,character,0,NULL,1,&accepted);
 if(error)goto out;
 if(!accepted){*complete=1;goto out;}
 /* 116430's original character switch, with ECX=0. */
 static const int32_t masks[10]={4,16,512,2,32,256,1,64,8,128};
 struct ssx3_speech_request request={.event_id=UINT32_C(0x01000000)|event,.parameter_count=1};
 request.parameters[0]=(uint32_t)character<10u?masks[character]:0;
 int queued=0;error=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);
 if(!error)*complete=1;
 (void)queued;
out:{int unlock=ssx3_native_audio_actor_unlock(actor);return error?error:unlock;}
}
/* 81100 gives C18 priority and consumes at most one actual request. */
int ssx3_menu_actor_consume_character_audio(struct ssx3_menu_actor *actor,
 struct ssx3_native_sound_context *sound)
{
 if(!actor)return EINVAL;
 unsigned index=actor->pending_character_audio[0]?0u:actor->pending_character_audio[1]?1u:2u;
 if(index==2)return 0;
 int complete=0,error=character_event(sound,actor->asset_group,index==0,&complete);
 if(complete)actor->pending_character_audio[index]=0;
 return error;
}
