#include "native_async_file_load.h"
#include "native_audio_eaxa.h"
#include "native_music_header.h"
#include "native_audio_event.h"
#include "native_audio_bank_remove.h"
#include "native_audio_bank_notify.h"
#include "native_script_sound_bank.h"
#include "native_script_sound_effects.h"
#include "native_sound_speech.h"
#include "native_audio_master_gain.h"
#include "native_audio_output_owner.h"
#include "native_audio_stream_registry.h"
#include "native_audio_voice_pool.h"
#include "native_music_voice.h"
#include "native_sound_device.h"
#include "native_strm_owner.h"
#include <stdatomic.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int ssx3_test_audio_ownership(void)
{
 struct ssx3_audio_highpass *high=NULL,*reference=NULL;
 struct ssx3_audio_voice_process_state process={0};
 struct ssx3_audio_output_owner *output=NULL;
 struct ssx3_script_sound_registry banks={0};
 struct ssx3_script_sound_effects effects={0};
 struct ssx3_sound_speech speech={0},other={0};
 struct ssx3_sound_speech_publication publication={0};
 int error=0,accepted=0,failed=0;
#define AUDIO_CHECK(x) do {if(!(x)){failed=__LINE__;goto done;}}while(0)
 float impulse[16]={1.0f},full[16]={0},split[16]={0};
 AUDIO_CHECK(!ssx3_audio_highpass_set(&high,48000,0)&&!high);
 AUDIO_CHECK(!ssx3_audio_highpass_set(&high,48000,6000)&&high);
 ssx3_audio_highpass_process(high,impulse,full,16);
 float nyquist=0.0f;
 for(unsigned i=0;i<9;i++){
  AUDIO_CHECK(isfinite(full[i])&&full[i]==full[8-i]);
  nyquist+=i&1u?-full[i]:full[i];
 }
 AUDIO_CHECK(full[4]>0.6f&&full[4]<0.9f&&full[3]<0.0f&&fabsf(nyquist-1.0f)<0.00001f);
 for(unsigned i=9;i<16;i++)AUDIO_CHECK(full[i]==0.0f);
 AUDIO_CHECK(!ssx3_audio_highpass_set(&reference,48000,6000));
 ssx3_audio_highpass_process(reference,impulse,split,3);
 AUDIO_CHECK(!ssx3_audio_highpass_set(&reference,48000,6000));
 ssx3_audio_highpass_process(reference,impulse+3,split+3,13);
 AUDIO_CHECK(!memcmp(full,split,sizeof full));
 AUDIO_CHECK(!ssx3_audio_highpass_set(&high,48000,0)&&!high);
 AUDIO_CHECK(!ssx3_audio_highpass_set(&high,48000,65535));
 AUDIO_CHECK(!ssx3_audio_highpass_set(&reference,48000,19200));
 ssx3_audio_highpass_process(high,impulse,full,16);
 ssx3_audio_highpass_process(reference,impulse,split,16);
 AUDIO_CHECK(!memcmp(full,split,sizeof full)&&full[4]>0.0f&&full[4]<0.6f);
 AUDIO_CHECK(!ssx3_audio_output_owner_prepare(&output,&process));
 struct ssx3_audio_channel_actor *actor=ssx3_audio_output_owner_prepared_actor(output);
 AUDIO_CHECK(actor&&!ssx3_native_audio_actor_finish_default(actor));
 struct ssx3_audio_bank_notifications notifications={.actor=actor};
 AUDIO_CHECK(ssx3_script_sound_registry_open(&banks,actor,16,&error));
 AUDIO_CHECK(ssx3_script_sound_effects_open(&effects,&banks,actor->effect_pool,&notifications,27,&error));
 const size_t ids[]={3,12},sizes[]={0x19000,0x6a400};
 for(unsigned i=0;i<2;i++){
  size_t id=ids[i];
  struct ssx3_script_sound_effect *slot=&effects.states[id];
  AUDIO_CHECK(ssx3_script_sound_effects_prepare_mode1(&effects,id,SIZE_MAX)==EINVAL);
  AUDIO_CHECK(ssx3_script_sound_effects_prepare_mode1(&effects,id,SIZE_MAX-sizeof(struct ssx3_sound_effect_buffer))==ENOMEM);
  AUDIO_CHECK(!slot->mode&&!slot->mode1_buffer&&slot->bank_slot==-1);
  AUDIO_CHECK(!ssx3_script_sound_effects_prepare_mode1(&effects,id,sizes[i]));
  AUDIO_CHECK(slot->mode==1&&slot->mode1_buffer&&slot->mode1_buffer->size==sizes[i]);
  AUDIO_CHECK(ssx3_script_sound_effects_prepare_mode1(&effects,id,sizes[i])==EBUSY);
 }
 for(unsigned i=0;i<2;i++){
  int released=0;
  AUDIO_CHECK(!ssx3_script_sound_effects_release_mode1_continue(&effects,ids[i],&released)&&released);
  AUDIO_CHECK(!ssx3_script_sound_effects_prepare_mode1(&effects,ids[i],sizes[i]));
 }
 AUDIO_CHECK(!ssx3_sound_speech_construct(&speech,&publication));
 AUDIO_CHECK(ssx3_sound_speech_construct(&other,&publication)==EBUSY&&publication.current==&speech&&!other.publication&&!other.voices);
 for(int32_t event=1;event<=10;event++){
  AUDIO_CHECK(!ssx3_sound_speech_register_mapping_attempt(&speech,0,event,NULL,3,0,NULL,1,&accepted)&&accepted);
 }
 AUDIO_CHECK(!ssx3_sound_speech_register_mapping_attempt(&speech,0,11,NULL,3,0,NULL,1,&accepted)&&!accepted);
 ssx3_sound_speech_tick_timers(&speech);
 AUDIO_CHECK(!ssx3_sound_speech_register_mapping_attempt(&speech,0,1,NULL,4,0,NULL,1,&accepted)&&accepted);
 AUDIO_CHECK(speech.timers[0].remaining==180&&speech.timers[0].category==3&&speech.timers[1].remaining==179);
 AUDIO_CHECK(!ssx3_sound_speech_close(&speech)&&!publication.current);
 AUDIO_CHECK(ssx3_sound_speech_register_mapping_attempt(&speech,0,1,NULL,3,0,NULL,1,&accepted)==EINVAL&&!accepted);
 AUDIO_CHECK(!ssx3_sound_speech_construct(&other,&publication)&&publication.current==&other);
done:
 ssx3_audio_highpass_close(&high);ssx3_audio_highpass_close(&reference);
 if(other.publication&&ssx3_sound_speech_close(&other))return __LINE__;
 if(speech.publication&&ssx3_sound_speech_close(&speech))return __LINE__;
 if(effects.states){
  for(size_t i=0;i<effects.count;i++)if(!ssx3_script_sound_effects_destroy_entry(&effects,i,&error))return __LINE__;
  if(!ssx3_script_sound_effects_close(&effects,&error))return __LINE__;
 }
 if(banks.slots&&!ssx3_script_sound_registry_close(&banks,&error))return __LINE__;
 if(output&&ssx3_audio_output_owner_close(&output))return __LINE__;
 return failed;
#undef AUDIO_CHECK
}

static uint32_t read_le32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}

/* Real priority scope: only the STRM request joined by reset may bypass the
 * scope. A second, unrelated real request must still be pending afterward. */
struct priority_join_fixture {
 struct ssx3_native_file_channel *files;struct ssx3_native_strm *strm;
 struct ssx3_native_strm_file_entry *entry;struct ssx3_native_file_request unrelated;
 int unrelated_owned,error;
};
static int priority_join_scope(void *context,int priority)
{
 (void)priority;struct priority_join_fixture *f=context;
 f->unrelated=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_OPEN,.priority=80,.input.open={"data/movies/eabig.mad"}};
 if(!ssx3_native_file_submit(f->files,&f->unrelated)){f->error=f->unrelated.result.native_error?f->unrelated.result.native_error:EIO;return 0;}
 f->unrelated_owned=1;
 f->error=ssx3_native_strm_start(f->strm);if(f->error)return 0;
 bool completed=false;f->error=ssx3_native_strm_reset_join_io(f->strm,&completed);
 if(f->error||!completed){if(!f->error)f->error=EIO;return 0;}
 enum ssx3_native_file_cancel_outcome outcome;
 f->error=ssx3_native_file_cancel(f->files,&f->unrelated,&outcome);
 if(f->error||outcome!=SSX3_NATIVE_FILE_CANCEL_PENDING){if(!f->error)f->error=EIO;return 0;}
 if(!ssx3_native_file_retire(f->files,&f->unrelated)){f->error=EIO;return 0;}
 f->unrelated_owned=0;return 1;
}
static int check_priority_join(struct ssx3_native_file_channel *files)
{
 struct priority_join_fixture f={.files=files};const struct ssx3_native_strm_route route={.mask=0,.value=0,.target=1};
 int error=ssx3_native_strm_open(&f.strm,files,0x20000,2,&route,1,1);if(error)return error;
 error=ssx3_native_strm_enqueue_owned(f.strm,"data/movies/eabig.mad",0,0,&f.entry);
 if(!error&&!ssx3_native_file_priority_scope(files,49,priority_join_scope,&f))error=f.error?f.error:EIO;
 if(f.unrelated_owned){enum ssx3_native_file_cancel_outcome outcome;int e=ssx3_native_file_cancel(files,&f.unrelated,&outcome);
  if(!e){int wait_error=0;if(outcome!=SSX3_NATIVE_FILE_CANCEL_PENDING)(void)ssx3_native_file_wait(files,&f.unrelated,&wait_error);
   struct ssx3_native_file *opened=f.unrelated.result.file;
   if(!ssx3_native_file_retire(files,&f.unrelated)&&!error)error=wait_error?wait_error:EIO;
   if(opened){struct ssx3_native_file_request close={.job=SSX3_NATIVE_FILE_CLOSE,.priority=80,.input.close={opened}};
    int close_error=0,submitted=ssx3_native_file_submit(files,&close),waited=0,retired=0;
    if(submitted){waited=ssx3_native_file_wait(files,&close,&close_error);retired=ssx3_native_file_retire(files,&close);}
    if((!submitted||!waited||!retired||close.input.close.file)&&!error)error=close_error?close_error:EIO;}
  }else if(!error)error=e;}
 if(error&&f.entry){bool completed=false;(void)ssx3_native_strm_reset_join_io(f.strm,&completed);}
 if(f.entry){int e=ssx3_native_strm_release_owned(f.strm,&f.entry);if(e&&!error)error=e;}
 struct ssx3_native_file_result result={0};
 for(unsigned i=0;f.strm&&i<10000;i++){
  int e=ssx3_native_strm_close(&f.strm,&result);if(!f.strm){if(e&&!error)error=e;break;}
  if(e!=EAGAIN&&e!=EBUSY){if(!error)error=e;break;}
  int pump_error=0;if(!ssx3_native_file_pump_actor(files,&pump_error)){if(!error)error=pump_error?pump_error:EIO;break;}
 }
 if(f.strm&&!error)error=EBUSY;return error;
}

/* Reconfigure an actual mode-1 owner after real bank samples have populated
 * its history, then compare with a fresh owner fed the same continuation. */
static int check_frontend_filter_history(const struct ssx3_script_sound_bank *bank,const struct ssx3_audio_sample_description *sample)
{
 struct ssx3_native_eaxa_channel channel={0};struct ssx3_audio_hardware_filter *live=NULL,*fresh=NULL;
 float pcm[112],continued[56],initial[56];size_t produced=0;int error=0,different=0;
 if(!bank||!sample||!sample->channel[0]||sample->channel[0]<bank->bytes||
    (size_t)(sample->channel[0]-bank->bytes)>=bank->bytes_count)return EINVAL;
 size_t available=bank->bytes_count-(size_t)(sample->channel[0]-bank->bytes);
 if(ssx3_native_eaxa_channel_open(&channel,sample->channel[0],available,112,0)!=SSX3_NATIVE_EAXA_OK||
    ssx3_native_eaxa_channel_pull(&channel,pcm,112,112,&produced)!=SSX3_NATIVE_EAXA_OK||produced!=112)return EIO;
 memcpy(initial,pcm,sizeof initial);memcpy(continued,pcm+56,sizeof continued);
 error=ssx3_audio_hardware_filter_set(&live,65535);if(!error)error=ssx3_audio_hardware_filter_process(live,initial,56);
 if(!error)error=ssx3_audio_hardware_filter_set(&live,4096);
 if(!error)error=ssx3_audio_hardware_filter_set(&fresh,4096);
 if(!error)error=ssx3_audio_hardware_filter_process(live,continued,56);
 if(!error)error=ssx3_audio_hardware_filter_process(fresh,pcm+56,56);
 if(!error){for(unsigned i=0;i<56;i++)if(continued[i]!=pcm[56+i]){different=1;break;}if(!different)error=ENODATA;}
 ssx3_audio_hardware_filter_close(&live);ssx3_audio_hardware_filter_close(&fresh);return error;
}

/* Admit actual movie GSTR and six-channel PT music through the process hook,
 * physical software voice and mixer. All backing owners are real component
 * owners; no host device or synthetic stream completion is involved. */
static int check_movie_software_voice(struct ssx3_native_file_channel *files,int music)
{
 struct ssx3_audio_voice_process_state process={0};
 struct ssx3_audio_output_owner *output=NULL;
 struct ssx3_audio_channel_actor *actor=NULL;
 struct ssx3_sound_device device={0};
 struct ssx3_native_music_chunk_events events={0};
 struct ssx3_audio_stream_registry registry={0};
 struct ssx3_native_strm *strm=NULL;
 struct ssx3_native_strm_file_entry *request=NULL;
 struct ssx3_native_file_result file={0};
 struct ssx3_native_file_provider *provider=NULL;void *workspace=NULL;
 int error=0,slot=-1,started=0,nonzero=0;const char *stage="owner setup";
 if(music){
  struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
   .input.mount={.path="data/audio/music2.big",.prefix="data/audio/music2.big"}};
  if(!ssx3_native_file_submit(files,&q))return EIO;
  int waited=ssx3_native_file_wait(files,&q,&error);
  int retired=ssx3_native_file_retire(files,&q);
  if(retired&&q.result.status==SSX3_NATIVE_FILE_OK)provider=q.result.provider;
  if(!waited||!retired||!provider){if(!error)error=q.result.native_error?q.result.native_error:EIO;goto cleanup;}
  workspace=malloc(0x28000);if(!workspace){error=ENOMEM;goto cleanup;}
 }
 atomic_init(&device.tick.error,0);
 error=ssx3_audio_output_owner_prepare(&output,&process);if(error)goto cleanup;
 actor=ssx3_audio_output_owner_prepared_actor(output);
 if(!actor){error=EINVAL;goto cleanup;}
 error=ssx3_native_audio_actor_finish_default(actor);if(error)goto cleanup;
 error=ssx3_native_music_chunk_events_open(&events,96);if(error)goto cleanup;
 error=ssx3_audio_stream_registry_open(&registry,&device,actor,files,&events,16);if(error)goto cleanup;
 const struct ssx3_native_strm_route routes[2]={
  {.mask=0xffff,.value=0x4353,.target=1},
  {.mask=0,.value=0,.target=-2}};
 if(!music){
  error=ssx3_native_strm_open(&strm,files,0xbfb80u,2,routes,2,1);if(error)goto cleanup;
  error=ssx3_native_strm_enqueue_owned(strm,"data/movies/eabig.mad",0,0,&request);if(error)goto cleanup;
 }
 stage="registry admission";
 struct ssx3_audio_event_request event;ssx3_audio_event_initialize(&event);
 if(event.layer.send!=127){error=EINVAL;goto cleanup;}
 struct ssx3_audio_stream_result made=music?
  ssx3_audio_stream_create(&registry,&event,2,150,workspace,0x28000):
  ssx3_audio_stream_attach(&registry,&event,1,30,strm,0);
 if(made.committed)slot=made.retained_slot;
 if(made.native_error||!made.committed||made.game_handle<0){error=made.native_error?made.native_error:EIO;goto cleanup;}
 struct ssx3_audio_stream_queue_result queued=music?
  ssx3_audio_stream_queue(&registry,made.game_handle,"data/audio/music2.big|data\\audio\\charsel.mus",
   334182*128,-1):ssx3_audio_stream_queue_existing(&registry,made.game_handle,request,-1);
 if(queued.native_error||!queued.committed){error=queued.native_error?queued.native_error:EIO;goto cleanup;}
 struct ssx3_audio_stream_mutation_result pre=ssx3_audio_stream_track_prebuffer(&registry,queued.retained_handle,0);
 if(pre.native_error||!pre.completed){error=pre.native_error?pre.native_error:EIO;goto cleanup;}
 stage="stream callback";
 if(!music){error=ssx3_native_strm_start(strm);if(error)goto cleanup;}
 for(unsigned attempt=0;attempt<4096&&!started;attempt++){
  if(device.process_hook_count!=1||!device.process_hooks[0].callback){error=EINVAL;goto cleanup;}
  device.process_hooks[0].callback(device.process_hooks[0].context);
  error=atomic_load(&device.tick.error);if(error)goto cleanup;
  struct ssx3_audio_stream_query_result q=ssx3_audio_stream_query(&registry,made.game_handle);
  if(q.native_error){error=q.native_error;goto cleanup;}
  if(registry.slots[slot].voice&&q.buffered_ms)started=1;
  if(!started&&!ssx3_native_file_pump_actor(files,&error)){if(!error)error=EIO;goto cleanup;}
 }
 if(!started){error=ETIMEDOUT;goto cleanup;}
 if(music){
  const struct ssx3_native_music_header *h=ssx3_native_music_stream_header(
   ssx3_native_music_voice_stream(registry.slots[slot].voice));
  if(!h||h->channels!=6||h->mode!=0||h->codec!=10||h->flags!=0x24||
     h->sample_rate!=32000||h->sample_count!=61440){error=EINVAL;goto cleanup;}
 }
 /* Exercise live volume, send and master refresh on the admitted voice. */
 stage="live send";
 struct ssx3_audio_stream_mutation_result change=ssx3_audio_stream_set_send(&registry,made.game_handle,0,127);
 if(change.native_error||!change.committed){error=change.native_error?change.native_error:EIO;goto cleanup;}
 stage="live volume";
 change=ssx3_audio_stream_set_volume(&registry,made.game_handle,110);
 if(change.native_error||!change.completed){error=change.native_error?change.native_error:EIO;goto cleanup;}
 stage="master gain";
 error=ssx3_audio_actor_set_master_gain(actor,120);if(error)goto cleanup;
 stage="software render";
 for(unsigned block=0;block<16&&!nonzero;block++){
  float storage[6][256];float *buses[6];int16_t pcm[6*256];
  for(unsigned i=0;i<6;i++)buses[i]=storage[i];
  device.process_hooks[0].callback(device.process_hooks[0].context);
  error=atomic_load(&device.tick.error);if(error)goto cleanup;
  error=ssx3_native_audio_actor_render(actor,buses,6,256,pcm,6*256);if(error)goto cleanup;
  error=ssx3_native_music_chunk_events_dispatch(&events);if(error)goto cleanup;
  for(size_t i=0;i<6*256;i++)if(pcm[i]){nonzero=1;break;}
 }
 if(!nonzero)error=ENODATA;
cleanup:
 /* Join every actual borrower before returning the external file owner. */
 if(actor)ssx3_native_audio_actor_abandon_stopped(actor);
 if(slot>=0){
  struct ssx3_audio_stream_remove_result removed;
  for(;;){
   removed=ssx3_audio_stream_remove(&registry,slot,&file);
   if(removed.retired||removed.absent)break;
   if(removed.native_error!=EAGAIN&&removed.native_error!=EBUSY)_Exit(1);
   int e=0;if(!ssx3_native_file_pump_actor(files,&e))_Exit(1);
  }
  if(removed.native_error&&!error)error=removed.native_error;
 }
 if(registry.slots&&ssx3_audio_stream_registry_close(&registry))_Exit(1);
 if(request){
  int e;
  while((e=ssx3_native_strm_cancel_owned(strm,request))==EAGAIN){
   if(!ssx3_native_file_pump_actor(files,&e))_Exit(1);
  }
  if(e||ssx3_native_strm_release_owned(strm,&request))_Exit(1);
 }
 while(strm){
  int e=ssx3_native_strm_close(&strm,&file);
  if(!strm){if(e&&!error)error=e;break;}
  if(e==EBUSY){int d=ssx3_native_strm_discard_stopped(strm);if(!d)continue;if(d!=EBUSY)_Exit(1);}
  if(e!=EAGAIN&&e!=EBUSY)_Exit(1);
  if(!ssx3_native_file_pump_actor(files,&e))_Exit(1);
 }
 if(events.items&&ssx3_native_music_chunk_events_close(&events))_Exit(1);
 if(output&&ssx3_audio_output_owner_close(&output))_Exit(1);
 free(workspace);
 if(provider){
  struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={provider}};
  int e=0;if(!ssx3_native_file_submit(files,&q)||!ssx3_native_file_wait(files,&q,&e)||
    !ssx3_native_file_retire(files,&q)||q.result.status!=SSX3_NATIVE_FILE_OK)_Exit(1);
 }
 if(error)fprintf(stderr,"%s software voice %s: %d\n",music?"charsel":"movie",stage,error);
 return error;
}

/* Actual FE bank, original default event and selected 0x24 family, through
 * its owned decoder, mixer, live gain update and real bank retirement. */
static int check_frontend_bank_voice(struct ssx3_native_file_channel *files)
{
 struct ssx3_native_file_provider *provider=NULL;struct ssx3_native_async_file_load *load=NULL;
 struct ssx3_native_file_result file={0};struct ssx3_audio_output_owner *output=NULL;
 struct ssx3_audio_voice_process_state process={0};struct ssx3_audio_channel_actor *actor=NULL;
 struct ssx3_script_sound_registry banks={0};struct ssx3_audio_bank_notifications notifications={0};
 struct ssx3_audio_random random;unsigned char *bytes=NULL;size_t length=0,transferred=0;
 int error=0,slot=-1,nonzero=0;const char *stage="mount";
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={.path="data/audio/audio.big",.prefix="data/audio/audio.big"}};
 if(!ssx3_native_file_submit(files,&q))return EIO;
 int waited=ssx3_native_file_wait(files,&q,&error),retired=ssx3_native_file_retire(files,&q);
 if(retired&&q.result.status==SSX3_NATIVE_FILE_OK)provider=q.result.provider;
 if(!waited||!retired||!provider){if(!error)error=q.result.native_error?q.result.native_error:EIO;goto done;}
 stage="real bank read";
 if(!ssx3_native_async_file_start_allocated(&load,files,"data/audio/audio.big|data\\audio\\SSX3Menu.bnk",&file)||
    !ssx3_native_async_file_join(load,&transferred,&file)||
    !ssx3_native_async_file_take_buffer(load,&bytes,&length)||length!=transferred){error=file.native_error?file.native_error:EIO;goto done;}
 if(!ssx3_native_async_file_close(&load,&file)){error=file.native_error?file.native_error:EIO;goto done;}
 stage="actor and bank";error=ssx3_audio_output_owner_prepare(&output,&process);if(error)goto done;
 actor=ssx3_audio_output_owner_prepared_actor(output);if(!actor){error=EINVAL;goto done;}
 error=ssx3_native_audio_actor_finish_default(actor);if(error)goto done;
 notifications.actor=actor;ssx3_audio_random_seed(&random,1);
 if(!ssx3_script_sound_registry_open(&banks,actor,16,&error)||
    !ssx3_script_sound_registry_register_file(&banks,&bytes,length,&slot,&error)){if(!error)error=EIO;goto done;}
 struct ssx3_script_sound_instrument *instrument=ssx3_script_sound_bank_instrument(banks.slots[slot].bank,2,&error);
 if(!instrument||!instrument->ranges.count||instrument->ranges.layers[0].initial_level!=127||
    instrument->ranges.layers[0].capability_request!=0x24){if(!error)error=EINVAL;goto done;}
 stage="real filter history";error=check_frontend_filter_history(banks.slots[slot].bank,&instrument->ranges.layers[0].sample);if(error)goto done;
 stage="actual UI event";struct ssx3_audio_event_request event;ssx3_audio_event_initialize(&event);
 struct ssx3_audio_event_result started=ssx3_audio_event_start(&banks,actor->effect_pool,&notifications,&random,(int16_t)slot,2,&event);
 if(started.native_error||started.partial||started.game_result<0||((unsigned)started.game_result&255u)<actor->hardware_count+actor->alternate_count){error=started.native_error?started.native_error:EIO;goto done;}
 stage="live gain";error=ssx3_audio_actor_set_master_gain(actor,120);if(error)goto done;
 stage="decoded PCM";for(unsigned block=0;block<64&&!nonzero;block++){
  float samples[6][256],*buses[6];int16_t pcm[6*256];for(unsigned i=0;i<6;i++)buses[i]=samples[i];
  error=ssx3_audio_voice_pool_tick(actor->effect_pool);if(error)goto done;
  error=ssx3_native_audio_actor_render(actor,buses,6,256,pcm,6*256);if(error)goto done;
  for(unsigned i=0;i<6*256;i++)if(pcm[i]){nonzero=1;break;}
 }
 if(!nonzero)error=ENODATA;
 if(!error){
  stage="software filter and factor";error=ssx3_native_audio_actor_lock(actor);
  uint32_t position=0;int32_t game_result=-1;
  if(!error){struct ssx3_audio_voice_group *mono=ssx3_audio_voice_pool_lookup(actor->effect_pool,(uint32_t)started.game_result);
   if(!mono||mono->count!=1||mono->hardware_family||mono->voice.sample_rate!=44100||!mono->rate[0].step)error=EINVAL;
   if(!error){position=mono->rate[0].source_position;
    error=ssx3_audio_voice_pool_set_filter_locked(actor->effect_pool,(uint32_t)started.game_result,4096,&game_result);}
   if(!error&&!mono->component[0].lowpass)error=EINVAL;
   if(!error)error=ssx3_audio_voice_pool_set_filter_locked(actor->effect_pool,(uint32_t)started.game_result,65535,&game_result);
   if(!error&&mono->component[0].lowpass)error=EINVAL;
   if(!error)error=ssx3_audio_voice_pool_set_factor_locked(actor->effect_pool,(uint32_t)started.game_result,0,&game_result);
   if(!error&&mono->rate[0].step)error=EINVAL;
   int unlock=ssx3_native_audio_actor_unlock(actor);if(!error)error=unlock;
  }
  if(!error){float samples[6][256],*buses[6];int16_t pcm[6*256];for(unsigned i=0;i<6;i++)buses[i]=samples[i];
   error=ssx3_native_audio_actor_render(actor,buses,6,256,pcm,6*256);
  }
  if(!error){error=ssx3_native_audio_actor_lock(actor);if(!error){
   struct ssx3_audio_voice_group *mono=ssx3_audio_voice_pool_lookup(actor->effect_pool,(uint32_t)started.game_result);
   if(!mono||mono->rate[0].source_position!=position||mono->rate[0].step)error=EINVAL;
   if(!error)error=ssx3_audio_voice_pool_set_factor_locked(actor->effect_pool,(uint32_t)started.game_result,4096,&game_result);
   if(!error&&!mono->rate[0].step)error=EINVAL;
   int unlock=ssx3_native_audio_actor_unlock(actor);if(!error)error=unlock;
  }}
  if(!error){float samples[6][256],*buses[6];int16_t pcm[6*256];for(unsigned i=0;i<6;i++)buses[i]=samples[i];
   error=ssx3_native_audio_actor_render(actor,buses,6,256,pcm,6*256);
  }
  if(!error){error=ssx3_native_audio_actor_lock(actor);if(!error){
   struct ssx3_audio_voice_group *mono=ssx3_audio_voice_pool_lookup(actor->effect_pool,(uint32_t)started.game_result);
   if(!mono||mono->rate[0].source_position<=position||!mono->rate[0].step)error=EINVAL;
   int unlock=ssx3_native_audio_actor_unlock(actor);if(!error)error=unlock;
  }}
 }
 if(!error){
  stage="mono retirement";error=ssx3_native_audio_actor_lock(actor);
  if(!error){struct ssx3_audio_voice_group *mono=ssx3_audio_voice_pool_lookup(actor->effect_pool,(uint32_t)started.game_result);
   if(!mono||mono->count!=1||!mono->component[0].active)error=EINVAL;
   else error=ssx3_audio_voice_pool_release(actor->effect_pool,mono);
   int unlock=ssx3_native_audio_actor_unlock(actor);if(!error)error=unlock;}
 }
 if(!error){
  stage="stereo layered UI event";
  started=ssx3_audio_event_start(&banks,actor->effect_pool,&notifications,&random,(int16_t)slot,3,&event);
  if(started.native_error||started.partial||started.game_result<0||((unsigned)started.game_result&255u)<actor->hardware_count+actor->alternate_count)error=started.native_error?started.native_error:EIO;
  if(!error){error=ssx3_native_audio_actor_lock(actor);if(!error){
   struct ssx3_audio_voice_group *group=ssx3_audio_voice_pool_lookup(actor->effect_pool,(uint32_t)started.game_result);
   int32_t game_result=-1;if(!group||group->count!=2||group->hardware_family||
    !group->component[0].active||!group->component[1].active||!group->rate[0].voice||!group->rate[1].voice)error=EINVAL;
   if(!error)error=ssx3_audio_voice_pool_set_volume_locked(actor->effect_pool,(uint32_t)started.game_result,100,&game_result);
   int unlock=ssx3_native_audio_actor_unlock(actor);if(!error)error=unlock;
  }}
 }
 if(!error){
  stage="stereo decoded PCM";unsigned heard=0,advanced=0;
  for(unsigned block=0;block<256&&(heard!=3||advanced!=3);block++){
   float samples[6][256],*buses[6];int16_t pcm[6*256];for(unsigned i=0;i<6;i++)buses[i]=samples[i];
   error=ssx3_audio_voice_pool_tick(actor->effect_pool);if(error)break;
   error=ssx3_native_audio_actor_render(actor,buses,6,256,pcm,6*256);if(error)break;
   for(unsigned i=0;i<256;i++){if(pcm[i*6])heard|=1;if(pcm[i*6+1])heard|=2;}
   error=ssx3_native_audio_actor_lock(actor);if(error)break;
   struct ssx3_audio_voice_group *group=ssx3_audio_voice_pool_lookup(actor->effect_pool,(uint32_t)started.game_result);
   if(group){if(group->rate[0].source_position)advanced|=1;if(group->rate[1].source_position)advanced|=2;}
   int unlock=ssx3_native_audio_actor_unlock(actor);if(unlock){error=unlock;break;}
  }
  if(!error&&(heard!=3||advanced!=3))error=ENODATA;
 }
done:
 if(actor)ssx3_native_audio_actor_abandon_stopped(actor);
 if(slot>=0){struct ssx3_audio_bank_remove_result removed=ssx3_audio_bank_remove(&banks,actor->effect_pool,&notifications,slot);if(removed.native_error&&!error)error=removed.native_error;if(!removed.committed&&!removed.absent)_Exit(1);}
 if(banks.slots){int e=0;if(!ssx3_script_sound_registry_close(&banks,&e))_Exit(1);}
 if(output&&ssx3_audio_output_owner_close(&output))_Exit(1);
 if(load){int e=0;(void)ssx3_native_async_file_stop(load,&e);(void)ssx3_native_async_file_retire_attempt(load,&transferred,&file);if(!ssx3_native_async_file_close(&load,&file))_Exit(1);}
 free(bytes);
 if(provider){struct ssx3_native_file_request u={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={provider}};int e=0;
  if(!ssx3_native_file_submit(files,&u)||!ssx3_native_file_wait(files,&u,&e)||!ssx3_native_file_retire(files,&u)||u.result.status!=SSX3_NATIVE_FILE_OK)_Exit(1);}
 if(error)fprintf(stderr,"frontend bank %s: %d\n",stage,error);return error;
}

/* Returns zero only after reading and decoding the real first movie audio.
 * The two channel owners borrow the acquired file buffer until both packets
 * have been consumed. The combined fixture supplies the real file actor. */
int ssx3_test_movie_audio(struct ssx3_native_file_channel *files)
{
 struct ssx3_native_async_file_load *load=NULL;
 struct ssx3_native_file_result file={0};
 unsigned char *bytes=NULL;size_t length=0,transferred=0;
 struct ssx3_native_eaxa_channel channel[2]={{0}};
 struct ssx3_native_music_header header={0};
 int error=0,have_header=0,nonzero=0;unsigned packets=0;
 if(!files)return EINVAL;
 error=check_priority_join(files);if(error)return error;
 if(!ssx3_native_async_file_start_allocated(&load,files,"data/movies/eabig.mad",&file)){
  error=file.native_error?file.native_error:EIO;goto cleanup;
 }
 if(!ssx3_native_async_file_join(load,&transferred,&file)){
  error=file.native_error?file.native_error:EIO;goto cleanup;
 }
 if(!ssx3_native_async_file_take_buffer(load,&bytes,&length)||length!=transferred){error=EIO;goto cleanup;}
 for(size_t at=0;at<length&&packets<2;){
  if(length-at<8){error=EINVAL;break;}
  uint32_t tag=read_le32(bytes+at),extent=read_le32(bytes+at+4);
  if(extent<8||extent>length-at||(extent&UINT32_C(0xff000000))){error=EINVAL;break;}
  if(tag==UINT32_C(0x6c484353)){
   if(have_header||ssx3_native_music_header_decode(&header,bytes+at,extent)!=SSX3_MUSIC_HEADER_OK||
      !header.packet_big_endian||header.channels!=2||header.codec!=10||header.mode!=3||
      header.flags!=4||header.sample_rate!=44000||header.sample_count!=110000){error=EINVAL;break;}
   have_header=1;
  }else if(tag==UINT32_C(0x6c444353)){
   struct ssx3_native_eaxa_packet packet;
   if(!have_header||ssx3_native_eaxa_packet_open_channels(&packet,bytes+at,extent,packets!=0,
      header.channels,header.packet_big_endian)!=SSX3_NATIVE_EAXA_OK||
      packet.sample_count!=(packets?1456u:1484u)){error=EINVAL;break;}
   for(unsigned ch=0;ch<header.channels&&!error;ch++){
    if(ssx3_native_eaxa_packet_begin_channel(&packet,ch,header.mode,&channel[ch])!=SSX3_NATIVE_EAXA_OK){error=EINVAL;break;}
    size_t remaining=packet.sample_count;
    while(remaining){
     float decoded[256];size_t got=0,want=remaining<256?remaining:256;
     if(ssx3_native_eaxa_channel_pull(&channel[ch],decoded,want,256,&got)!=SSX3_NATIVE_EAXA_OK||got!=want){error=EIO;break;}
     for(size_t i=0;i<got;i++){
      if(!isfinite(decoded[i])){
       fprintf(stderr,"movie audio: nonfinite packet=%u channel=%u sample=%zu next_file_offset=%zu\n",
        packets,ch,packet.sample_count-remaining+i,(size_t)(channel[ch].next-bytes));
       error=EDOM;break;
      }
      if(decoded[i]!=0.0f)nonzero=1;
     }
     if(error)break;remaining-=got;
    }
   }
   if(error)break;++packets;
  }
  at+=extent;
 }
 if(!error&&(!have_header||packets!=2||!nonzero))error=ENODATA;
 if(!error)error=check_movie_software_voice(files,0);
 if(!error)error=check_movie_software_voice(files,1);
 if(!error)error=check_frontend_bank_voice(files);
cleanup:
 /* No channel retains a live loan after decoding ends; on failure the local
  * channels are abandoned before their backing is released. */
 memset(channel,0,sizeof channel);
 if(load){
  if(error){int stop_error=0;(void)ssx3_native_async_file_stop(load,&stop_error);
   (void)ssx3_native_async_file_retire_attempt(load,&transferred,&file);}
  if(!ssx3_native_async_file_close(&load,&file)&&!error)error=file.native_error?file.native_error:EIO;
  if(load)_Exit(1);
 }
 free(bytes);return error;
}
