#include "native_audio_bank_voice.h"
#include "native_music_voice.h"
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
/* Sample bytes remain within the actual retained archive allocation. Do not
 * decode unrelated instruments merely to manufacture an adjacent boundary. */
int ssx3_audio_bank_voice_open(struct ssx3_audio_bank_voice *voice,
 struct ssx3_script_sound_bank *bank,size_t index,size_t layer,int *native_error)
{
 if(!native_error)return 0;*native_error=0;
 if(!voice||!bank||voice->bank){*native_error=EINVAL;return 0;}
 struct ssx3_script_sound_instrument *instrument=ssx3_script_sound_bank_instrument(bank,index,native_error);
 if(!instrument)return 0;
 if(layer>=instrument->ranges.count){*native_error=EINVAL;return 0;}
 const struct ssx3_audio_sample_description *sample=&instrument->ranges.layers[layer].sample;
 if((sample->version!=3&&!(sample->version==2&&sample->codec==10&&sample->loop_end<=0))||
    (sample->codec!=10&&sample->codec!=4)||!sample->sample_rate||!sample->frames||
    sample->channels<1||sample->channels>2){*native_error=ENOTSUP;return 0;}
 struct ssx3_audio_bank_voice next={0};next.codec=sample->codec;
 if(sample->loop_end>0){
  if(sample->loop_start<0||sample->loop_start>sample->loop_end||(uint32_t)sample->loop_end>=sample->frames){*native_error=EINVAL;return 0;}
  next.looping=1;next.loop_start=(uint32_t)sample->loop_start;next.loop_limit=(uint32_t)sample->loop_end+1u;
 }
 size_t backing=ssx3_script_sound_bank_sample_backing(bank);
 if(backing<bank->bytes_count){*native_error=EINVAL;return 0;}
 for(unsigned i=0;i<sample->channels;i++){
  const unsigned char *data=sample->channel[i];
  uintptr_t start=(uintptr_t)bank->bytes,address=(uintptr_t)data;
  if(address<start||address-start>=bank->bytes_count){for(unsigned j=0;j<i;j++)free(next.speech[j]);*native_error=EINVAL;return 0;}
  size_t bytes=bank->bytes_count-(size_t)(address-start);
  if(sample->codec==4){
   if(next.looping){uintptr_t first=(uintptr_t)sample->channel[0];uint32_t offset=sample->loop_byte_offset[i];
    if(first<start||first-start>=bank->bytes_count||offset>=bank->bytes_count-(size_t)(first-start)){
     for(unsigned j=0;j<i;j++)free(next.speech[j]);*native_error=EINVAL;return 0;}
    size_t loop_at=(size_t)(first-start)+offset;
    next.speech_loop[i]=bank->bytes+loop_at;next.speech_loop_bytes[i]=bank->bytes_count-loop_at;}
   next.speech[i]=calloc(1,sizeof *next.speech[i]);
   /* 19B8E0 keeps 19E2C0's default marker mode enabled. */
   int e=next.speech[i]?ssx3_native_microtalk_sample_open(next.speech[i],data,bytes,
    next.looping?next.loop_start:sample->frames,next.looping?3:sample->version):ENOMEM;
   if(e){for(unsigned j=0;j<=i;j++)free(next.speech[j]);*native_error=e;return 0;}
   /* Only the unused final-frame bitreader preload may touch a following
    * retained archive byte. Other decoder reads remain within the BNK. */
   if(backing>bank->bytes_count)next.speech[i]->terminal_lookahead=bank->bytes+bank->bytes_count;
   continue;
  }
  if(!bytes||(sample->version==3&&*data!=0xee)||ssx3_native_eaxa_channel_open(&next.channel[i],data,bytes,next.looping?next.loop_limit:sample->frames,0)!=SSX3_NATIVE_EAXA_OK){*native_error=ENOTSUP;return 0;}
  if(next.looping){
   /* 19BC20 snapshots the predictor at the aligned loop-start frame and
    * consumes the prefix inside it. A channel snapshot after that prefix
    * carries the same predictor and pending decoded samples. */
   struct ssx3_native_eaxa_channel cursor=next.channel[i];float scratch[256];
   uint32_t left=next.loop_start;
   while(left){size_t n=left<256?left:256,actual=0;
    if(ssx3_native_eaxa_channel_pull(&cursor,scratch,n,256,&actual)!=SSX3_NATIVE_EAXA_OK||actual!=n){*native_error=EINVAL;return 0;}
    left-=(uint32_t)n;
   }
   next.loop_channel[i]=cursor;
  }
 }
 if(!ssx3_script_sound_bank_voice_retain(bank)){for(unsigned i=0;i<2;i++)free(next.speech[i]);*native_error=EOVERFLOW;return 0;}
 next.bank=bank;next.remaining=sample->frames;next.sample_rate=sample->sample_rate;
 next.channels=sample->channels;*voice=next;return 1;
}
/* 196E30 passes the actual bank pointer to a PCM16 hardware buffer for
 * codecs other than the native Xbox ADPCM format 0x14. Do not decode the
 * compressed bytes: admit only when the complete Source buffer is backed. */
int ssx3_audio_bank_voice_hardware_pcm_admit(const struct ssx3_script_sound_bank *bank,
 const struct ssx3_audio_sample_description *sample)
{
 if(!bank||!sample||sample->codec!=4||sample->version!=3||!sample->sample_rate||!sample->frames||sample->channels<1||sample->channels>2)return ENOTSUP;
 if(sample->loop_end>0&&(sample->loop_start<0||sample->loop_start>sample->loop_end||(uint32_t)sample->loop_end>=sample->frames))return EINVAL;
 if(sample->frames>UINT32_MAX/2u)return EOVERFLOW;
 size_t bytes=(size_t)sample->frames*2u;
 for(unsigned i=0;i<sample->channels;i++){uintptr_t base=(uintptr_t)bank->bytes,at=(uintptr_t)sample->channel[i];
  if(at<base||at-base>bank->bytes_count||bytes>bank->bytes_count-(size_t)(at-base))return ENODATA;}
 return 0;
}
int ssx3_audio_bank_voice_open_hardware_pcm(struct ssx3_audio_bank_voice *voice,
 struct ssx3_script_sound_bank *bank,const struct ssx3_audio_sample_description *sample,int *native_error)
{
 if(!native_error)return 0;*native_error=0;if(!voice||voice->bank){*native_error=EINVAL;return 0;}
 int e=ssx3_audio_bank_voice_hardware_pcm_admit(bank,sample);if(e){*native_error=e;return 0;}
 if(!ssx3_script_sound_bank_voice_retain(bank)){*native_error=EOVERFLOW;return 0;}
 struct ssx3_audio_bank_voice next={0};next.bank=bank;next.codec=4;next.hardware_pcm16=1;
 next.remaining=next.hardware_frames=sample->frames;next.sample_rate=sample->sample_rate;next.channels=sample->channels;
 if(sample->loop_end>0){next.looping=1;next.loop_start=(uint32_t)sample->loop_start;next.loop_limit=(uint32_t)sample->loop_end+1u;}
 for(unsigned i=0;i<sample->channels;i++)next.hardware_pcm[i]=sample->channel[i];
 *voice=next;return 1;
}
static int overlaps(const void *a,size_t an,const void *b,size_t bn)
{uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;if(!an||!bn)return 0;if(x>UINTPTR_MAX-an||y>UINTPTR_MAX-bn)return 1;return x<y+bn&&y<x+an;}
int ssx3_audio_bank_voice_pull_channel(struct ssx3_audio_bank_voice *voice,unsigned channel,
 float *out,size_t requested,size_t capacity,size_t *produced)
{
 if(!voice||!voice->bank||channel>=voice->channels||!produced||requested>capacity||(requested&&!out)||requested>SIZE_MAX/sizeof(float))return 0;
 size_t bytes=requested*sizeof(float);
 if(overlaps(out,bytes,voice,sizeof *voice)||overlaps(out,bytes,voice->bank->bytes,ssx3_script_sound_bank_sample_backing(voice->bank))||
    overlaps(out,bytes,produced,sizeof *produced)||overlaps(produced,sizeof *produced,voice,sizeof *voice)||
    overlaps(produced,sizeof *produced,voice->bank->bytes,ssx3_script_sound_bank_sample_backing(voice->bank)))return 0;
 size_t done=0;
 if(voice->hardware_pcm16){
  while(done<requested){uint32_t pos=voice->position[channel];uint32_t limit=voice->looping?voice->loop_limit:voice->hardware_frames;
   if(voice->looping&&pos==limit){pos=voice->loop_start;voice->position[channel]=pos;}
   if(pos>=limit)break;size_t n=limit-pos;if(n>requested-done)n=requested-done;
   const unsigned char *pcm=voice->hardware_pcm[channel]+(size_t)pos*2u;
   for(size_t i=0;i<n;i++){uint16_t bits=(uint16_t)(pcm[2*i]|(uint16_t)pcm[2*i+1]<<8);int16_t value;memcpy(&value,&bits,2);out[done+i]=(float)value*(1.0f/32768.0f);}
   voice->position[channel]+=(uint32_t)n;done+=n;
  }
  *produced=done;return 1;
 }
 struct ssx3_audio_channel_actor *actor=voice->software_actor;
 size_t scratch_offset=0;size_t *written_span=NULL;
 if(actor){uintptr_t base=(uintptr_t)actor->software_scratch,at=(uintptr_t)out;
  if(at>=base&&at-base<=sizeof actor->software_scratch&&
     bytes<=sizeof actor->software_scratch-(at-base)&&(at-base)%sizeof(float)==0){
   written_span=&actor->software_scratch_written;scratch_offset=(at-base)/sizeof(float);}
  else {base=(uintptr_t)actor->software_output;
   if(at>=base&&at-base<=sizeof actor->software_output&&bytes<=sizeof actor->software_output-(at-base)&&
      (at-base)%sizeof(float)==0){written_span=&actor->software_output_written;scratch_offset=(at-base)/sizeof(float);}}}
 if(voice->looping&&voice->codec==4){
  uint32_t pos=voice->position[channel];int looping=voice->speech_looping[channel];
  size_t cursor=0,known=written_span?*written_span:0;
  while(cursor<requested){uint32_t limit=looping?voice->loop_limit:voice->loop_start;
   if(pos==limit){pos=voice->loop_start;looping=1;limit=voice->loop_limit;}
   size_t count=requested-cursor,left=limit-pos;if(count>left)count=left;
   if(written_span&&scratch_offset+cursor<=known&&scratch_offset+cursor+count>known)known=scratch_offset+cursor+count;
   if(count<requested-cursor&&count>=requested-cursor-count){if(!written_span||scratch_offset+requested>known)return 0;break;}
   cursor+=count;pos+=(uint32_t)count;
  }
 }
 while(done<requested){
  if(voice->looping&&voice->codec==4&&
     voice->position[channel]==(voice->speech_looping[channel]?voice->loop_limit:voice->loop_start)){
   int e=ssx3_native_microtalk_sample_open(voice->speech[channel],voice->speech_loop[channel],voice->speech_loop_bytes[channel],
    voice->loop_limit-voice->loop_start,3);if(e)return 0;
   size_t backing=ssx3_script_sound_bank_sample_backing(voice->bank);
   voice->speech[channel]->terminal_lookahead=backing>voice->bank->bytes_count?
    voice->bank->bytes+voice->bank->bytes_count:NULL;
   voice->position[channel]=voice->loop_start;voice->speech_looping[channel]=1;
  }else if(voice->looping&&voice->codec!=4&&voice->position[channel]==voice->loop_limit){
   voice->channel[channel]=voice->loop_channel[channel];voice->position[channel]=voice->loop_start;
  }
  size_t count=requested-done;
  if(voice->looping){uint32_t limit=voice->codec==4&&!voice->speech_looping[channel]?voice->loop_start:voice->loop_limit;
   size_t left=limit-voice->position[channel];if(count>left)count=left;}
  size_t actual=0;
  if(voice->codec==4){if(ssx3_native_microtalk_channel_pull(voice->speech[channel],out+done,count,&actual))return 0;}
  else if(ssx3_native_eaxa_channel_pull(&voice->channel[channel],out+done,count,capacity-done,&actual)!=SSX3_NATIVE_EAXA_OK)return 0;
  voice->position[channel]+=(uint32_t)actual;done+=actual;
  if(written_span&&scratch_offset+done-actual<=*written_span&&scratch_offset+done>*written_span)*written_span=scratch_offset+done;
  /* 19B820 returns success without filling the rest when this particular
   * comparison succeeds. The caller must supply the real shared mixer
   * scratch: the unwritten cells retain the preceding Source contents. */
  if(voice->looping&&voice->codec==4&&actual>=requested-done){*produced=requested;return 1;}
  if(actual<count)break;
 }
 *produced=done;return 1;
}
int ssx3_audio_bank_voice_pull(struct ssx3_audio_bank_voice *voice,
 float *left,float *right,size_t requested,size_t capacity,size_t *produced)
{
 if(!voice||!voice->bank||voice->active_rate_mask||!produced||!left||(voice->channels==2&&!right))return 0;
 size_t count=voice->looping?requested:(requested<voice->remaining?requested:voice->remaining);
 if(count>capacity||count>SIZE_MAX/sizeof(float))return 0;
 size_t bytes=count*sizeof(float);
 if(overlaps(left,bytes,voice,sizeof *voice)||overlaps(left,bytes,voice->bank->bytes,ssx3_script_sound_bank_sample_backing(voice->bank))||
    (voice->channels==2&&(overlaps(right,bytes,left,bytes)||overlaps(right,bytes,voice,sizeof *voice)||
     overlaps(right,bytes,voice->bank->bytes,ssx3_script_sound_bank_sample_backing(voice->bank)))))return 0;
 size_t actual=0;
 if(!ssx3_audio_bank_voice_pull_channel(voice,0,left,count,capacity,&actual)||actual!=count)return 0;
 if(voice->channels==2){size_t second=0;
  if(!ssx3_audio_bank_voice_pull_channel(voice,1,right,count,capacity,&second)||second!=count)return 0;}
 if(!voice->looping)voice->remaining-=(uint32_t)count;*produced=count;return 1;
}
int ssx3_audio_bank_voice_close(struct ssx3_audio_bank_voice *voice)
{if(!voice||!voice->bank||voice->active_rate_mask)return 0;if(!ssx3_script_sound_bank_voice_release(voice->bank))return 0;for(unsigned i=0;i<2;i++)free(voice->speech[i]);memset(voice,0,sizeof *voice);return 1;}
