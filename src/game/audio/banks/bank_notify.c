#include "audio/banks/bank_notify.h"
#include "scripts/sound/script_sound_bank.h"
#include <errno.h>
#include <string.h>
int ssx3_audio_bank_notify_add_locked(struct ssx3_audio_bank_notifications *n,ssx3_audio_bank_notification_fn f,void *context)
{if(!n||!n->actor||!f)return EINVAL;if(n->count==4)return ENOSPC;n->listeners[n->count++]=(struct ssx3_audio_bank_listener){f,context};return 0;}
int ssx3_audio_bank_notify_remove_locked(struct ssx3_audio_bank_notifications *n,ssx3_audio_bank_notification_fn f,void *context)
{if(!n||!n->actor||!f)return EINVAL;for(unsigned i=0;i<n->count;i++)if(n->listeners[i].function==f&&n->listeners[i].context==context){--n->count;memmove(n->listeners+i,n->listeners+i+1,(n->count-i)*sizeof n->listeners[0]);break;}return 0;}
/* 190FB0 records each tag 0x14 payload within a descriptor; 18DF80 visits
 * those payloads in reverse order and reloads the callback count after each
 * callback. The retained bank supplies the payload through each call. */
static int visit(struct ssx3_audio_bank_notifications *n,struct ssx3_script_sound_bank *b,int dispatch)
{
 if(!n||!n->actor||!b)return EINVAL;int error=0;if(!ssx3_script_sound_bank_prepare(b,&error))return error?error:EINVAL;
 for(size_t i=0;i<b->count;i++){
  struct ssx3_script_sound_instrument *e=&b->instruments[i];if(e->invalid)return EINVAL;if(!e->encoded)continue;
  if(e->encoded_bytes<4||memcmp(e->encoded,"PT\7\0",4))return EINVAL;
  size_t at=4;int done=0;
  while(!done){struct ssx3_audio_bank_notification refs[4];unsigned count=0;
   for(;;){if(at>=e->encoded_bytes)return EINVAL;unsigned tag=e->encoded[at++];if(tag==0xfc||tag==0xfd)continue;if(tag==0xff){done=1;break;}if(tag==0xfe)break;
    if(at>=e->encoded_bytes)return EINVAL;size_t length=e->encoded[at++];if(length==255){if(e->encoded_bytes-at<4)return EINVAL;const unsigned char *p=e->encoded+at;length=(size_t)p[0]<<24|(size_t)p[1]<<16|(size_t)p[2]<<8|p[3];at+=4;}
    if(length>e->encoded_bytes-at)return EINVAL;if(tag==0x14){if(count==4)return ENOTSUP;refs[count++]=(struct ssx3_audio_bank_notification){2,e->encoded+at,length};}at+=length;
   }
   while(count){struct ssx3_audio_bank_notification event=refs[--count];if(dispatch)for(unsigned j=0;j<n->count;j++){struct ssx3_audio_bank_listener listener=n->listeners[j];listener.function(listener.context,&event);}}
  }
 }
 return 0;
}

int ssx3_audio_bank_notify_validate_locked(struct ssx3_audio_bank_notifications *n,struct ssx3_script_sound_bank *b)
{return visit(n,b,0);}
int ssx3_audio_bank_notify_removal_locked(struct ssx3_audio_bank_notifications *n,struct ssx3_script_sound_bank *b)
{return visit(n,b,1);}

void ssx3_audio_bank_notify_layer_locked(struct ssx3_audio_bank_notifications *n,const struct ssx3_audio_instrument_range *layer,int reason)
{
 if(!n||!layer)return;
 unsigned count=layer->notification_count;
 while(count){--count;struct ssx3_audio_bank_notification event={reason,layer->notifications[count].data,layer->notifications[count].size};
  for(unsigned j=0;j<n->count;j++){struct ssx3_audio_bank_listener listener=n->listeners[j];listener.function(listener.context,&event);}}
}
