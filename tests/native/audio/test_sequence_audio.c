/* Real Source callback, sequence player, file stream, audio worker and mixer.
 * The enclosing process fixture supplies its actual scheduler and file actor. */
#include "services/io/async_file_load.h"
#include "audio/process/event.h"
#include "audio/device/buffers.h"
#include "audio/device/engine.h"
#include <time.h>
#include "audio/device/output_owner.h"
#include "audio/streams/stream_registry.h"
#include "services/process/game_scheduler.h"
#include "audio/streams/high_stream.h"
#include "audio/music/voice.h"
#include "services/process/process_exit_callbacks.h"
#include "audio/device/sound_device.h"
#include "audio/process/sound_process.h"
#include "audio/sequence/sound_sequence.h"
#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int file_job(struct ssx3_native_file_channel *files,struct ssx3_native_file_request *q){
 int error=0;if(!ssx3_native_file_submit(files,q))return EIO;
 int waited=ssx3_native_file_wait(files,q,&error);
 if(!ssx3_native_file_retire(files,q)){fprintf(stderr,"sequence fixture retained file request\n");_Exit(1);}
 if(!waited)return error?error:EIO;
 return q->result.status==SSX3_NATIVE_FILE_OK?0:q->result.native_error?q->result.native_error:EIO;
}
int ssx3_test_sequence_audio(struct ssx3_native_file_channel *files,struct ssx3_native_game_scheduler *scheduler,const ssx3_native_output_settings *settings){
 if(!files||!scheduler||!settings)return EINVAL;
 struct ssx3_process_callbacks *callbacks=ssx3_native_game_scheduler_callbacks(scheduler);
 if(!callbacks||!ssx3_process_callbacks_is_actor(callbacks))return EPERM;
 struct ssx3_process_exit_callbacks exits={0};struct ssx3_sound_device device={0};
 struct ssx3_native_sound_sequence_owner *sequence=NULL;struct ssx3_native_sequence_player *player=NULL;
 struct ssx3_high_stream_table high={0};struct ssx3_manual_stream_events manual;
 /* The high-level context allocation zeroes this real live control; phase 8
  * lends it to the high-stream table until the sequence owner closes. */
 struct ssx3_native_sound_context sound_context={0};
 struct ssx3_native_file_provider *provider=NULL;struct ssx3_native_async_file_load *load=NULL;
 struct ssx3_native_file_result result={0};unsigned char *bank=NULL;size_t bytes=0,transferred=0;
 void *workspace=NULL;int error=0,native=0,device_started=0,game=0,nonzero=0;const char *stage="mount";
 ssx3_manual_stream_events_init(&manual);
 high.volume_enabled=&sound_context.stream_volume_enabled;
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,.input.mount={.path="data/audio/music2.big",.prefix="data/audio/music2.big"}};
 error=file_job(files,&q);if(q.result.status==SSX3_NATIVE_FILE_OK)provider=q.result.provider;if(error)goto done;if(!provider){error=EIO;goto done;}
 stage="MPF read";
 if(!ssx3_native_async_file_start_allocated(&load,files,"data/audio/music2.big|data\\audio\\charsel.mpf",&result)||
    !ssx3_native_async_file_join(load,&transferred,&result)||
    !ssx3_native_async_file_take_buffer(load,&bank,&bytes)||bytes!=transferred){error=result.native_error?result.native_error:EIO;goto done;}
 if(!ssx3_native_async_file_close(&load,&result)){error=result.native_error?result.native_error:EIO;goto done;}
 stage="device";error=ssx3_sound_device_begin(&device,callbacks,&exits,files,settings);device_started=1;if(error)goto done;
 struct ssx3_audio_channel_actor *actor=ssx3_audio_output_owner_actor(device.output);
 if(!actor||!device.stream_registry){error=EINVAL;goto done;}
 stage="sequence";
 if(!ssx3_native_sound_sequence_open(&sequence,scheduler,(int32_t)ssx3_native_game_scheduler_frequency(scheduler),&native)){error=native?native:EIO;goto done;}
 error=ssx3_native_sound_sequence_bind(sequence,actor,device.stream_registry,&device.tick,&high,&manual);if(error)goto done;
 error=ssx3_native_audio_actor_lock(actor);if(error)goto done;
 int loaded=ssx3_native_sound_sequence_load_bank(sequence,bank,bytes,&game,&native);
 {int unlock=ssx3_native_audio_actor_unlock(actor);if(!native)native=unlock;}
 if(!loaded||native||game!=0){error=native?native:EIO;goto done;}
 workspace=malloc(0x28000);if(!workspace){error=ENOMEM;goto done;}
 struct ssx3_audio_event_request event;ssx3_audio_event_initialize(&event);
 if(!ssx3_native_sound_sequence_player_create(sequence,&player,UINT32_C(0x11000001),"data/audio/music2.big|data\\audio\\charsel.mus",500,&event,2,150,workspace,0x28000,&game,&native)||native||game){error=native?native:EIO;goto done;}
 /* The actual callback clock, rather than a synthetic timestamp, must have
  * advanced before queuing: zero is the original idle sentinel. */
 stage="scheduler";
 for(unsigned n=0;n<5000&&!ssx3_native_game_scheduler_elapsed_ticks(scheduler);n++)if(!ssx3_native_file_pump_actor(files,&error))goto done;
 if(!ssx3_native_game_scheduler_elapsed_ticks(scheduler)){error=ETIMEDOUT;goto done;}
 error=ssx3_native_audio_actor_lock(actor);if(error)goto done;
 int queued=ssx3_native_sound_sequence_event(sequence,UINT32_MAX,0,&game,&native);
 {int unlock=ssx3_native_audio_actor_unlock(actor);if(!native)native=unlock;}
 if(!queued||native||game<0){error=native?native:EIO;goto done;}
 stage="periodic release and PCM";
 for(unsigned n=0;n<5000&&!nonzero;n++){
  if(!ssx3_native_file_pump_actor(files,&error))goto done;
  error=atomic_load(&device.tick.error);if(!error)error=atomic_load(&callbacks->error);if(error)goto done;
  /* Observe the actual ring backing used by the running host engine. A
   * second actor render would compete with its real pending output loan. */
  ssx3_native_audio_voice_status status={0};
  error=ssx3_native_audio_voice_status_get(ssx3_audio_output_owner_voice(device.output),&status);if(error)goto done;
  if(status.source.size!=2400u*6u*sizeof(int16_t)){error=EINVAL;goto done;}
  ssx3_native_audio_backing backing=ssx3_audio_buffers_backing(device.buffers);
  void *loan=NULL,*operation=NULL;int16_t pcm[2400*6];size_t actual=0;
  error=backing.retain(backing.owner,status.source,&loan);
  if(!error)error=backing.begin(backing.owner,&operation);
  if(!error)error=backing.read(backing.owner,operation,loan,0,pcm,sizeof pcm,&actual);
  if(operation)backing.end(backing.owner,operation);
  if(loan){int release=backing.release(backing.owner,loan);if(!error)error=release;}
  if(error)goto done;if(actual!=sizeof pcm){error=EIO;goto done;}
  for(unsigned j=0;j<2400*6;j++)if(pcm[j]){nonzero=1;break;}
  if(!nonzero){struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){error=errno;goto done;}}
 }
 if(!nonzero)error=ETIMEDOUT;
done:
 if(load){int e=0;(void)ssx3_native_async_file_stop(load,&e);(void)ssx3_native_async_file_retire_attempt(load,&transferred,&result);if(!ssx3_native_async_file_close(&load,&result)&&!error)error=result.native_error?result.native_error:EIO;if(load)_Exit(1);}
 if(player){for(;;){native=0;if(ssx3_native_sound_sequence_player_close(sequence,&player,&result,&native)||!player)break;if(native!=EAGAIN&&native!=EBUSY)_Exit(1);int e=0;if(!ssx3_native_file_pump_actor(files,&e))_Exit(1);}if(native&&!error)error=native;}
 if(sequence&&!ssx3_native_sound_sequence_close(&sequence,&native)){if(!error)error=native?native:EIO;_Exit(1);}
 high.volume_enabled=NULL;
 free(workspace);free(bank);
 if(device_started){for(;;){int e=device.exit_installed?ssx3_process_exit_dispatch(&exits):ssx3_sound_device_shutdown(&device);if(!e)break;if(e!=EAGAIN&&e!=EBUSY)_Exit(1);int p=0;if(!ssx3_native_file_pump_actor(files,&p))_Exit(1);}int e=ssx3_sound_device_dispose(&device);if(e)_Exit(1);}
 if(provider){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={provider}};int e=file_job(files,&q);if(e)_Exit(1);}
 if(error)fprintf(stderr,"sequence audio fixture %s: %d\n",stage,error);return error;
}
