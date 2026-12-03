#include "native_audio_frontend_voice.h"
#include <stdint.h>
#include <string.h>
/* The FE samples have explicit independent channel pointers. Limit each
 * decoder to the next actual channel allocation or the bank end, once at
 * voice admission, and keep the source bank retained until voice close. */
static size_t channel_extent(const struct ssx3_audio_frontend_bank *b,const unsigned char *start)
{
 const unsigned char *end=b->source.bytes+b->source.size;
 for(size_t i=0;i<b->sample_count;i++)if(b->sample_headers[i]){
  for(size_t layer=0;layer<b->instrument_ranges[i].count;layer++){
   const struct ssx3_audio_sample_description *sample=&b->instrument_ranges[i].layers[layer].sample;
   for(unsigned j=0;j<sample->channels;j++){
    const unsigned char *p=sample->channel[j];if(p>start&&p<end)end=p;
   }
  }
 }
 return (size_t)(end-start);
}
int ssx3_audio_frontend_voice_open(struct ssx3_audio_frontend_voice *voice,
 struct ssx3_audio_frontend_bank *bank,size_t index,size_t layer)
{
 if(!voice||!bank||voice->bank||!bank->samples_prepared||index>=bank->sample_count||!bank->sample_headers[index]||
    layer>=bank->instrument_ranges[index].count||!bank->source.bytes||bank->active_voices==SIZE_MAX)return 0;
 const struct ssx3_audio_sample_description *sample=&bank->instrument_ranges[index].layers[layer].sample;
 if(sample->version!=3||sample->codec!=10||!sample->sample_rate||!sample->frames||sample->loop_end>0||
    sample->channels<1||sample->channels>2)return 0;
 struct ssx3_audio_frontend_voice next={0};
 for(unsigned i=0;i<sample->channels;i++){
  const unsigned char *data=sample->channel[i];size_t bytes=channel_extent(bank,data);
  /* 19E930's EE frame installs real starting history. Other initial-history
   * policies are not yet admitted. */
  if(!bytes||*data!=0xee||ssx3_native_eaxa_channel_open(&next.channel[i],data,bytes,sample->frames,0)!=SSX3_NATIVE_EAXA_OK)return 0;
 }
 next.bank=bank;next.remaining=sample->frames;next.sample_rate=sample->sample_rate;
 next.channels=sample->channels;bank->active_voices++;*voice=next;return 1;
}
static int overlaps(const void *a,size_t an,const void *b,size_t bn)
{uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;if(!an||!bn)return 0;if(x>UINTPTR_MAX-an||y>UINTPTR_MAX-bn)return 1;return x<y+bn&&y<x+an;}
int ssx3_audio_frontend_voice_pull(struct ssx3_audio_frontend_voice *voice,
 float *left,float *right,size_t requested,size_t capacity,size_t *produced)
{
 if(!voice||!voice->bank||voice->active_rate_mask||!produced||!left||(voice->channels==2&&!right))return 0;
 size_t count=requested<voice->remaining?requested:voice->remaining;
 if(count>capacity||count>SIZE_MAX/sizeof(float))return 0;
 size_t bytes=count*sizeof(float);
 if(overlaps(left,bytes,voice,sizeof *voice)||overlaps(left,bytes,voice->bank->source.bytes,voice->bank->source.size)||
    (voice->channels==2&&(overlaps(right,bytes,left,bytes)||overlaps(right,bytes,voice,sizeof *voice)||
     overlaps(right,bytes,voice->bank->source.bytes,voice->bank->source.size))))return 0;
 size_t actual=0;
 if(ssx3_native_eaxa_channel_pull(&voice->channel[0],left,count,capacity,&actual)!=SSX3_NATIVE_EAXA_OK||actual!=count)return 0;
 if(voice->channels==2){size_t second=0;
  if(ssx3_native_eaxa_channel_pull(&voice->channel[1],right,count,capacity,&second)!=SSX3_NATIVE_EAXA_OK||second!=count)return 0;}
 voice->remaining-=(uint32_t)count;*produced=count;return 1;
}
int ssx3_audio_frontend_voice_close(struct ssx3_audio_frontend_voice *voice)
{if(!voice||!voice->bank||voice->active_rate_mask)return 0;--voice->bank->active_voices;memset(voice,0,sizeof *voice);return 1;}
