#include "native_audio_bank_remove.h"
#include "native_audio_bank_voice.h"

static double audio46_pcm16_time(void)
{
 struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
 return (double)t.tv_sec+(double)t.tv_nsec*1e-9;
}
static void audio46_pcm16_le32(unsigned char *p,uint32_t v)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static void audio46_pcm16_tag(unsigned char *p,size_t *at,unsigned tag,uint32_t v)
{
 p[(*at)++]=(unsigned char)tag;p[(*at)++]=4;
 for(unsigned i=0;i<4;i++)p[(*at)++]=(unsigned char)(v>>(24-i*8));
}
static int16_t audio46_pcm16_value(unsigned channel,unsigned i)
{
 static const int16_t edge[8]={INT16_MIN,-16384,-1,0,1,8192,16384,INT16_MAX};
 if(i<8)return edge[channel?7-i:i];
 return channel?(int16_t)(((int)(i*3u%64u)-32)*96):(int16_t)(((int)(i%64u)-32)*128);
}
static unsigned char *audio46_pcm16_bank(size_t *size)
{
 const unsigned frames[3]={12000,12000,2048},channels[3]={1,2,1};
 size_t bytes=512;for(unsigned i=0;i<3;i++)bytes+=(size_t)frames[i]*channels[i]*2;
 unsigned char *p=calloc(1,bytes);if(!p)return NULL;
 memcpy(p,"BNKl",4);p[4]=5;p[6]=3;size_t data=512;
 for(unsigned i=0;i<3;i++){
  size_t at=32+i*96;audio46_pcm16_le32(p+20+i*4,(uint32_t)(at-(20+i*4)));
  memcpy(p+at,"PT\7\0",4);at+=4;
  audio46_pcm16_tag(p,&at,0x80,3);audio46_pcm16_tag(p,&at,0x82,channels[i]);
  audio46_pcm16_tag(p,&at,0x84,24000);audio46_pcm16_tag(p,&at,0x85,frames[i]);
  audio46_pcm16_tag(p,&at,0x8c,0x424);audio46_pcm16_tag(p,&at,0xa0,4);
  if(i==2){audio46_pcm16_tag(p,&at,0x86,256);audio46_pcm16_tag(p,&at,0x87,1023);}
  for(unsigned c=0;c<channels[i];c++){
   audio46_pcm16_tag(p,&at,c?0x89:0x88,(uint32_t)data);
   for(unsigned j=0;j<frames[i];j++){uint16_t v=(uint16_t)audio46_pcm16_value(c,j);
    p[data++]=(unsigned char)v;p[data++]=(unsigned char)(v>>8);}
  }
  p[at]=0xff;
 }
 *size=bytes;return p;
}
static int audio46_pcm16_decoding(struct ssx3_script_sound_bank *bank,unsigned instrument)
{
 int e=0;struct ssx3_script_sound_instrument *entry=ssx3_script_sound_bank_instrument(bank,instrument,&e);
 if(!entry||entry->ranges.count!=1)return e?e:EINVAL;
 const struct ssx3_audio_sample_description *sample=&entry->ranges.layers[0].sample;
 struct ssx3_audio_bank_voice voice={0};
 if(!ssx3_audio_bank_voice_open_hardware_pcm(&voice,bank,sample,&e))return e?e:EIO;
 for(unsigned c=0;c<sample->channels&&!e;c++){
  float pcm[1300];size_t count=instrument==2?1300:8,got=0;
  if(!ssx3_audio_bank_voice_pull_channel(&voice,c,pcm,count,1300,&got)||got!=count){e=EIO;break;}
  static const float left[8]={-1.0f,-0.5f,-0x1p-15f,0.0f,0x1p-15f,0.25f,0.5f,0x1.fffcp-1f};
  for(unsigned j=0;j<8;j++)if(pcm[j]!=left[c?7-j:j]){e=EIO;break;}
  if(instrument==2&&(voice.position[c]!=532||pcm[1024]!=(float)audio46_pcm16_value(c,256)*0x1p-15f))e=EIO;
 }
 if(!ssx3_audio_bank_voice_close(&voice)&&!e)e=EBUSY;
 return e;
}
static int audio46_pcm16_visible(struct ssx3_audio_voice_pool *pool,struct ssx3_audio_voice_group *v,unsigned channels)
{
 if(!v||!v->hardware_family||!v->voice.hardware_pcm16||v->count!=channels||v->stopped||!v->mixer_ready)return 0;
 for(unsigned c=0;c<channels;c++){
  if(v->slots[c]>=pool->actor->hardware_count||!v->component[c].active||v->component[c].gain_dirty||
     !v->voice.position[c]||!isfinite(v->component[c].last_sample)||v->component[c].last_sample==0.0f)return 0;
  int audible=0;
  for(unsigned bus=0;bus<pool->mixer_channels&&bus<6;bus++)
   if(isfinite(v->component[c].bus_gain[bus])&&v->component[c].bus_gain[bus]!=0.0f&&
      isfinite(v->component[c].previous_bus_gain[bus])&&v->component[c].previous_bus_gain[bus]!=0.0f)audible=1;
  if(!audible)return 0;
 }
 return 1;
}
static int audio46_pcm16_enter(struct ssx3_native_sound_context *sound)
{
 struct ssx3_audio_channel_actor *actor=sound->process->device.tick.pool->actor;
 double deadline=audio46_pcm16_time()+3.0;
 for(;;){int e=ssx3_native_audio_actor_lock(actor);if(e)return e;
  if(!actor->mix_pending&&!actor->render_pending)return 0;
  e=ssx3_native_audio_actor_unlock(actor);if(e)return e;
  if(audio46_pcm16_time()>deadline)return ETIMEDOUT;
  int native=0;if(!ssx3_native_file_pump_actor(sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(sound->process->callbacks,0);
  struct timespec delay={0,1000000};if(nanosleep(&delay,NULL))return errno;
 }
}
static int ssx3_test_audio46_pcm16(struct ssx3_native_sound_context *sound)
{
 if(!sound||!sound->process||sound->process->published!=sound)return EINVAL;
 struct ssx3_script_sound_registry *registry=&sound->process->device.banks;
 struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;
 if(!pool||!pool->actor||!pool->actor->hardware_count)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 int e=0,slot=-1,previous_slot=-1;int32_t handle=-1;unsigned char *bytes=NULL;
 struct ssx3_audio_event_retained retained={0};const char *stage="constructed bank";
 for(unsigned cycle=0;cycle<2&&!e;cycle++){
  size_t size=0;bytes=audio46_pcm16_bank(&size);if(!bytes){e=ENOMEM;break;}
  e=ssx3_native_audio_actor_lock(pool->actor);if(e)break;
  int ok=ssx3_script_sound_registry_register_file(registry,&bytes,size,&slot,&e);
  if(ok&&previous_slot>=0&&slot!=previous_slot)e=EIO;
  if(ok){stage="exact signed PCM decoding";for(unsigned instrument=0;instrument<3&&!e;instrument++)e=audio46_pcm16_decoding(registry->slots[slot].bank,instrument);}
  {int x=ssx3_native_audio_actor_unlock(pool->actor);if(!e)e=x;}if(e||!ok){if(!e)e=EIO;break;}
  for(unsigned instrument=0;instrument<3&&!e;instrument++){
   stage=instrument==2?"actual looping playback":"actual finite playback";
   struct ssx3_audio_event_request request;ssx3_audio_event_initialize(&request);
   e=audio46_pcm16_enter(sound);if(e)break;
   struct ssx3_audio_event_result result=ssx3_audio_event_start_owned(registry,pool,&sound->process->device.notifications,
    &sound->process->device.random,(int16_t)slot,instrument,&request,&retained);
   int event_unlock=ssx3_native_audio_actor_unlock(pool->actor);
   handle=result.game_result;if(result.native_error||event_unlock||result.partial||handle<0){e=result.native_error?result.native_error:event_unlock?event_unlock:EIO;break;}
   double start=audio46_pcm16_time(),deadline=start+3.0;unsigned visible=0,wraps=0;uint32_t previous=0;
   while(!e&&audio46_pcm16_time()<deadline){
    e=atomic_load(&sound->process->device.tick.error);if(e)break;
    e=ssx3_native_audio_actor_lock(pool->actor);if(e)break;
    struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle);
    if(voice){
     if(!voice->hardware_family||!voice->voice.hardware_pcm16||voice->count!=(instrument==1?2:1)||voice->bank_slot!=slot)e=EIO;
     else {
      if(audio46_pcm16_visible(pool,voice,instrument==1?2:1))visible=1;
      uint32_t position=voice->voice.position[0];if(position<previous)++wraps;previous=position;
      if(instrument==2&&(!voice->voice.looping||voice->voice.loop_start!=256||voice->voice.loop_limit!=1024))e=EIO;
     }
    }
    int absent=voice==NULL;
    {int x=ssx3_native_audio_actor_unlock(pool->actor);if(!e)e=x;}if(e)break;
    double elapsed=audio46_pcm16_time()-start;
    if(instrument!=2&&absent){if(!visible||elapsed<0.35){fprintf(stderr,"AUDIO46_PCM16_EARLY instrument=%u visible=%u elapsed=%g\n",instrument,visible,elapsed);e=EIO;}else handle=-1;break;}
    if(instrument==2&&absent){e=EIO;break;}
    if(instrument==2&&elapsed>=0.35&&visible&&wraps>=2)break;
    int x=0;if(!ssx3_native_file_pump_actor(sound->files,&x)){e=x?x:EIO;break;}
    ssx3_process_callbacks_dispatch(sound->process->callbacks,0);
    e=atomic_load(&sound->process->callbacks->error);if(e)break;
    struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){e=errno;break;}
   }
   if(e)break;
   if((instrument!=2&&handle>=0)||(instrument==2&&(!visible||wraps<2))){e=ETIMEDOUT;break;}
   if(instrument==2&&cycle==0){
    e=audio46_pcm16_enter(sound);if(e)break;
    struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle);
    if(!voice)e=EIO;else e=ssx3_audio_voice_pool_release_locked(pool,voice);
    if(!e&&ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle))e=EIO;
    {int x=ssx3_native_audio_actor_unlock(pool->actor);if(!e)e=x;}if(!e)handle=-1;
   }
   if(!e)fprintf(stderr,"AUDIO46_PCM16_PLAY cycle=%u instrument=%u constructed=1 real_bus_pcm=1 wraps=%u\n",cycle,instrument,wraps);
  }
  if(e)break;stage="ordered bank retirement";
  e=audio46_pcm16_enter(sound);if(e)break;
  struct ssx3_audio_bank_remove_result removed=ssx3_audio_bank_remove(registry,pool,&sound->process->device.notifications,slot);
  int remove_unlock=ssx3_native_audio_actor_unlock(pool->actor);
  if(removed.native_error||remove_unlock||!removed.committed||removed.partial){e=removed.native_error?removed.native_error:remove_unlock?remove_unlock:EIO;break;}
  e=ssx3_native_audio_actor_lock(pool->actor);if(e)break;
  if(registry->slots[slot].bank||(handle>=0&&ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle)))e=EIO;
  {int x=ssx3_native_audio_actor_unlock(pool->actor);if(!e)e=x;}
  previous_slot=slot;slot=-1;handle=-1;
 }
 if(e){fprintf(stderr,"AUDIO46_PCM16_STOP stage=%s error=%d slot=%d handle=%d tick=%d\n",stage,e,slot,handle,atomic_load(&sound->process->device.tick.error));
  int x=ssx3_native_audio_actor_lock(pool->actor);if(!x){
   struct ssx3_audio_voice_group *v=handle>=0?ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle):NULL;
   if(v)fprintf(stderr,"AUDIO46_PCM16_VOICE hardware=%u pcm16=%u count=%u ready=%u stopped=%u positions=%u,%u source=%u frames=%u loop=%u/%u/%u sample=%g,%g bus=%g,%g dirty=%u\n",
    v->hardware_family,v->voice.hardware_pcm16,v->count,v->mixer_ready,v->stopped,v->voice.position[0],v->voice.position[1],v->rate[0].source_position,
    v->voice.hardware_frames,v->voice.looping,v->voice.loop_start,v->voice.loop_limit,v->component[0].last_sample,v->component[1].last_sample,
    v->component[0].bus_gain[0],v->component[0].bus_gain[1],v->component[0].gain_dirty);
   if(slot>=0&&registry->slots[slot].bank){struct ssx3_script_sound_bank *bank=registry->slots[slot].bank;
    fprintf(stderr,"AUDIO46_PCM16_BANK bytes=%zu count=%zu voices=%zu operations=%zu native=%d\n",bank->bytes_count,bank->count,bank->voice_uses,bank->operation_uses,registry->native_error);}
   ssx3_native_audio_actor_unlock(pool->actor);
  }
 }
 if(retained.count){int completed=0,x=ssx3_audio_event_retained_abort(pool,&retained,&completed);if(!e)e=x?x:completed?0:EBUSY;}
 if(slot>=0){struct ssx3_audio_bank_remove_result removed=ssx3_audio_bank_remove(registry,pool,&sound->process->device.notifications,slot);if(!e)e=removed.native_error?removed.native_error:removed.committed?0:EBUSY;}
 free(bytes);
 if(!e)fprintf(stderr,"AUDIO46_PCM16_PASS constructed_bank native_parser hardware_selection exact_signed_PCM mono_stereo natural_end loop stop live_bank_retire slot_reuse\n");
 return e;
}
