#include "services/startup/startup_archives.h"
#include <errno.h>
/* 175670/1756D0 submit at the source priority 100 and wait for the real
 * channel job. A failed native wait is reported only after retirement has
 * joined the actual request; committed provider ownership is retained. */
static int job(struct ssx3_native_startup_archives *o,struct ssx3_native_file_request *q)
{
 o->native_error=0;o->failure=(struct ssx3_native_file_result){0};
 if(!ssx3_native_file_submit(o->channel,q)){o->failure=q->result;o->native_error=q->result.native_error;return 0;}
 int error=0,waited=ssx3_native_file_wait(o->channel,q,&error);
 int retired=ssx3_native_file_retire(o->channel,q);
 o->failure=q->result;
 if(!waited||!retired){o->native_error=error?error:EIO;return 0;}
 if(q->result.status!=SSX3_NATIVE_FILE_OK||q->result.native_error){o->native_error=q->result.native_error;return 0;}
 return 1;
}
static int mount(struct ssx3_native_startup_archives *o,const char *path,int optional,struct ssx3_native_file_provider **slot)
{
 o->native_error=0;o->failure=(struct ssx3_native_file_result){0};
 if(optional){uint32_t size=0;struct ssx3_native_file_result result={0};
  if(!ssx3_native_file_path_info(o->channel,NULL,path,&size,&result)){
   if(result.status==SSX3_NATIVE_FILE_NOT_FOUND&&!result.native_error)return 1;
   o->failure=result;o->native_error=result.native_error;return 0;
  }
 }
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,.input.mount={path,path}};
 int ok=job(o,&q);if(q.result.provider)*slot=q.result.provider;
 return ok;
}
int ssx3_native_startup_archives_open(struct ssx3_native_startup_archives *o,struct ssx3_native_file_channel *channel)
{
 if(!o||!channel||o->channel)return 0;o->channel=channel;
 static const char *const audio[]={"data/audio/music.big","data/audio/music2.big","data/audio/audio.big","data/audio/speech.big"};
 static const unsigned index[]={1,2,0,3};
 static const char *const characters[]={"data/char/mobytxx.big","data/char/kaoritxx.big","data/char/allegtxx.big","data/char/mactxx.big","data/char/zoetxx.big","data/char/grifftxx.big","data/char/elisetxx.big","data/char/natetxx.big","data/char/psymotxx.big","data/char/viggotxx.big","data/char/othertxx.big"};
 for(unsigned i=0;i<4;i++)if(!mount(o,audio[i],1,&o->audio[index[i]]))return 0;
 if(!mount(o,"data/scripts/scdat.big",0,&o->script)||!mount(o,"data/char/mdlxbx.big",0,&o->model))return 0;
 for(unsigned i=0;i<11;i++)if(!mount(o,characters[i],0,&o->characters[i]))return 0;
 return mount(o,"data/char/rwrdxbx.big",0,&o->reward);
}
static int unmount(struct ssx3_native_startup_archives *o,struct ssx3_native_file_provider **slot)
{
 if(!*slot)return 1;
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={*slot}};
 int ok=job(o,&q);
 if(!q.input.unmount.provider){
  *slot=NULL;
  /* The unmount really retired even if the Source pump failed while
   * waiting. Preserve that failure, but continue retiring other owners. */
  if(!ok&&!o->close_error)o->close_error=o->native_error?o->native_error:EIO;
  return 1;
 }
 return ok;
}
int ssx3_native_startup_archives_close_data(struct ssx3_native_startup_archives *o)
{
 if(!o||!o->channel)return 0;
 if(!unmount(o,&o->script)||!unmount(o,&o->model))return 0;
 for(unsigned i=0;i<11;i++)if(!unmount(o,&o->characters[i]))return 0;
 return unmount(o,&o->reward);
}
int ssx3_native_startup_archives_close_audio(struct ssx3_native_startup_archives *o)
{
 if(!o||!o->channel)return 0;
 for(unsigned i=0;i<4;i++)if(!unmount(o,&o->audio[i]))return 0;
 o->channel=NULL;return 1;
}
