/* Reused fixture helper: the caller holds the real audio actor and retains
 * the actually loaded Crowd bank for the whole operation. */
#include "native_audio_bank_voice.h"
#include "native_audio_bank_rate.h"
#include <errno.h>
#include <string.h>

int ssx3_test_crowd_bank_loop(struct ssx3_script_sound_bank *bank)
{
 if(!bank)return EINVAL;
 struct ssx3_audio_bank_voice voice={0};struct ssx3_audio_bank_rate rate={0};
 float block[256],reference[32],after[32],scratch[2052];size_t got=0;
 int error=0,native=0;
 if(!ssx3_audio_bank_voice_open(&voice,bank,0,0,&native))return native?native:EIO;
 if(!voice.looping||voice.channels!=1||voice.loop_start!=693||voice.loop_limit!=116868||voice.sample_rate!=16000){error=EINVAL;goto done;}
 for(unsigned remaining=voice.loop_start;remaining;){size_t n=remaining<256?remaining:256;
  if(!ssx3_audio_bank_voice_pull(&voice,block,NULL,n,256,&got)||got!=n){error=EIO;goto done;}remaining-=(unsigned)n;
 }
 if(!ssx3_audio_bank_voice_pull(&voice,reference,NULL,32,32,&got)||got!=32){error=EIO;goto done;}
 for(unsigned remaining=voice.loop_limit-voice.loop_start-32;remaining;){size_t n=remaining<256?remaining:256;
  if(!ssx3_audio_bank_voice_pull(&voice,block,NULL,n,256,&got)||got!=n){error=EIO;goto done;}remaining-=(unsigned)n;
 }
 if(voice.position[0]!=voice.loop_limit){error=EIO;goto done;}
 if(!ssx3_audio_bank_voice_pull(&voice,after,NULL,32,32,&got)||got!=32||memcmp(reference,after,sizeof reference)||voice.position[0]!=voice.loop_start+32){error=EIO;goto done;}
 if(!ssx3_audio_bank_voice_close(&voice)){error=EBUSY;goto done;}
 if(!ssx3_audio_bank_voice_open(&voice,bank,0,0,&native)){error=native?native:EIO;goto done;}
 if(!ssx3_audio_bank_rate_open_hardware(&rate,&voice,0,48000,4096)){error=EIO;goto done;}
 /* Native rational resampling must consume the loop indefinitely and expose
  * the real wrapped source position, including its four-sample lookahead. */
 unsigned wrapped=0;uint32_t previous=0;
 for(unsigned i=0;i<1600&&!wrapped;i++){
  if(!ssx3_audio_bank_rate_pull(&rate,256,block,scratch,2052,&got)||got!=256){error=EIO;goto done;}
  if(rate.source_position<previous)wrapped=1;previous=rate.source_position;
 }
 if(!wrapped||rate.source_position<voice.loop_start||rate.source_position>voice.loop_limit){error=EIO;goto done;}
 ssx3_audio_bank_rate_close(&rate);
 if(!ssx3_audio_bank_voice_close(&voice)){error=EBUSY;goto done;}
 /* Reopen the same retained bank to verify the decoder owner is reusable. */
 if(!ssx3_audio_bank_voice_open(&voice,bank,0,0,&native)){error=native?native:EIO;goto done;}
 if(!ssx3_audio_bank_voice_pull(&voice,block,NULL,32,256,&got)||got!=32)error=EIO;
done:
 if(rate.voice)ssx3_audio_bank_rate_close(&rate);
 if(voice.bank&&!ssx3_audio_bank_voice_close(&voice)&&!error)error=EBUSY;
 return error;
}
