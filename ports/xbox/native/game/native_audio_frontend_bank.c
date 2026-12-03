#include "native_audio_frontend_bank.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
/* 109EC4 passes slot zero to FDBC0 after formatting "data/%s%s".
 * The owner intentionally stops after the real file acquisition: FD7D0's
 * native bank publication and its voice consumers must be joined before this
 * can report a completed frontend sound load. */
enum ssx3_audio_bank_result ssx3_audio_frontend_bank_load(
 struct ssx3_audio_frontend_bank *bank,const struct ssx3_audio_banks_config *config,
 struct ssx3_native_file_channel *channel,int priority)
{
 if(!bank||!config||!channel||!config->base_path||bank->path||bank->source.bytes||bank->source.file)
  return SSX3_AUDIO_BANK_INVALID;
 if(bank->next_config_entry>=config->bank_count)return SSX3_AUDIO_BANK_OK;
 const char *name=config->front_end_banks[bank->next_config_entry];
 size_t a=strlen(config->base_path),b=strlen(name);
 if(a>SIZE_MAX-b-6)return SSX3_AUDIO_BANK_NOMEM;
 bank->path=malloc(a+b+6);if(!bank->path)return SSX3_AUDIO_BANK_NOMEM;
 memcpy(bank->path,"data/",5);memcpy(bank->path+5,config->base_path,a);
 memcpy(bank->path+5+a,name,b+1);
 if(!ssx3_ui_raw_file_load(&bank->source,channel,bank->path,priority))return SSX3_AUDIO_BANK_FILE;
 if(bank->source.result.status!=SSX3_NATIVE_FILE_OK||bank->source.result.native_error||!bank->source.bytes)return SSX3_AUDIO_BANK_FILE;
 /* 191610 uses a relative offset from each individual table entry. Decode
  * that original packed representation once while retaining the real data. */
 /* Original FE asset is BNKl v5; actual bank publication remains unjoined. */
 if(bank->source.size<20||memcmp(bank->source.bytes,"BNKl",4)||bank->source.bytes[4]!=5||bank->source.bytes[5]!=0)
  return SSX3_AUDIO_BANK_UNSUPPORTED;
 size_t count=(size_t)bank->source.bytes[6]|((size_t)bank->source.bytes[7]<<8);
 if(count>(bank->source.size-20)/4)return SSX3_AUDIO_BANK_INVALID;
 bank->sample_headers=calloc(count?count:1,sizeof *bank->sample_headers);
 if(!bank->sample_headers)return SSX3_AUDIO_BANK_NOMEM;
 bank->samples=calloc(count?count:1,sizeof *bank->samples);
 if(!bank->samples)return SSX3_AUDIO_BANK_NOMEM;
 bank->instrument_ranges=calloc(count?count:1,sizeof *bank->instrument_ranges);
 if(!bank->instrument_ranges)return SSX3_AUDIO_BANK_NOMEM;
 bank->sample_count=count;
 for(size_t i=0;i<count;i++){
  size_t at=20+i*4;const unsigned char *v=bank->source.bytes+at;
  uint32_t relative=(uint32_t)v[0]|(uint32_t)v[1]<<8|(uint32_t)v[2]<<16|(uint32_t)v[3]<<24;
  if(!relative)continue;
  if(relative>=bank->source.size-at)return SSX3_AUDIO_BANK_INVALID;
  bank->sample_headers[i]=bank->source.bytes+at+relative;
  int error=ssx3_audio_instrument_ranges_decode(&bank->instrument_ranges[i],
   bank->source.bytes,bank->source.size,bank->sample_headers[i]);
  if(error)return error==ENOMEM?SSX3_AUDIO_BANK_NOMEM:SSX3_AUDIO_BANK_INVALID;
  if(!ssx3_audio_pt07_decode(&bank->samples[i],bank->source.bytes,bank->source.size,bank->sample_headers[i]))
   return SSX3_AUDIO_BANK_UNSUPPORTED;
 }
 bank->samples_prepared=1;
 return SSX3_AUDIO_BANK_UNSUPPORTED;
}
int ssx3_audio_frontend_bank_close(struct ssx3_audio_frontend_bank *bank,struct ssx3_native_file_channel *channel)
{
 if(!bank||!channel||bank->active_voices)return 0;
 if((bank->source.bytes||bank->source.file)&&!ssx3_ui_file_close(&bank->source,channel,bank->source.scope_priority))return 0;
 for(size_t i=0;i<bank->sample_count;i++){
  for(size_t j=0;j<bank->instrument_ranges[i].count;j++)free(bank->instrument_ranges[i].layers[j].envelope);
  free(bank->instrument_ranges[i].layers);
 }
 free(bank->instrument_ranges);free(bank->samples);free(bank->sample_headers);free(bank->path);memset(bank,0,sizeof *bank);return 1;
}
