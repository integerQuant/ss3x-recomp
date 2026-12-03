#include "native_frontend_sound.h"
#include "native_audio_banks_config.h"
#include "native_audio_bank_remove.h"
#include "native_audio_bank_notify.h"
#include "native_audio_voice_pool.h"
#include "native_script_sound_bank.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static int retire(struct ssx3_frontend_sound *s)
{
 if(s->published){
  struct ssx3_audio_bank_remove_result r=ssx3_audio_bank_remove(s->registry,s->pool,s->notifications,s->bank_slot);
  if(r.committed||r.absent){s->published=0;s->bank_slot=-1;}
  else if(r.game_result<0)return EBUSY;
  if(r.native_error)return r.native_error;
 }
 if((s->file.file||s->file.bytes)&&!ssx3_ui_file_close(&s->file,s->channel,s->file.scope_priority))
  return s->file.result.native_error?s->file.result.native_error:EIO;
 free(s->name);s->name=NULL;return 0;
}
int ssx3_frontend_sound_load(struct ssx3_frontend_sound *s,const struct ssx3_audio_banks_config *config,
 struct ssx3_native_file_channel *channel,struct ssx3_script_sound_registry *registry,struct ssx3_audio_voice_pool *pool,struct ssx3_audio_bank_notifications *notifications,int priority)
{
 if(!s||!config||!config->base_path||!channel||!registry||!pool||!notifications||
    !registry->actor||pool->actor!=registry->actor||notifications->actor!=registry->actor)return EINVAL;
 if(s->loading)return EBUSY;
 if(s->registry&&(s->registry!=registry||s->pool!=pool||s->notifications!=notifications||s->channel!=channel))return EBUSY;
 s->channel=channel;s->registry=registry;s->pool=pool;s->notifications=notifications;s->loading=1;
 int error=0;
 while(s->next_config_entry<config->bank_count){
  const char *name=config->front_end_banks[s->next_config_entry];size_t a=strlen(config->base_path),b=strlen(name);
  if(a>SIZE_MAX-b-6){error=EOVERFLOW;break;}
  char *path=malloc(a+b+6);if(!path){error=ENOMEM;break;}
  memcpy(path,"data/",5);memcpy(path+5,config->base_path,a);memcpy(path+5+a,name,b+1);
  if(s->published&&s->name&&!strcmp(s->name,path)){free(path);++s->next_config_entry;continue;}
  error=retire(s);if(error){free(path);break;}s->name=path;
  if(!ssx3_ui_raw_file_load(&s->file,channel,path,priority)){error=s->file.result.native_error?s->file.result.native_error:EIO;break;}
  if(!s->file.bytes){error=EIO;break;}
  int lock=ssx3_native_audio_actor_lock(registry->actor);if(lock){error=lock;break;}
  int32_t slot=-1;int native_error=0;
  int published=ssx3_script_sound_registry_register_file(registry,&s->file.bytes,s->file.size,&slot,&native_error);
  if(published){s->file.size=0;s->bank_slot=slot;s->published=1;}
  int unlock=ssx3_native_audio_actor_unlock(registry->actor);
  if(!published){error=native_error?native_error:EIO;break;}
  ++s->next_config_entry;
  if(unlock){error=unlock;break;}
 }
 s->loading=0;return error;
}
int ssx3_frontend_sound_close(struct ssx3_frontend_sound *s)
{if(!s||!s->registry||!s->channel)return EINVAL;if(s->loading)return EBUSY;s->loading=1;int error=retire(s);if(error){s->loading=0;return error;}memset(s,0,sizeof *s);return 0;}
