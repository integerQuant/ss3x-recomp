#include "native_audio_tick_list.h"
#include "native_music_voice.h"
#include <errno.h>
#include <limits.h>
void ssx3_audio_tick_list_initialize(struct ssx3_audio_tick_list *list,
 struct ssx3_audio_channel_actor *actor)
{
 if(!list)return;
 *list=(struct ssx3_audio_tick_list){.actor=actor};
}
int ssx3_audio_tick_list_dispatch(struct ssx3_audio_tick_list *list,int32_t tick)
{
 if(!list||!list->actor)return EINVAL;
 if(list->previous_tick==tick)return 0;
 if(list->dispatch_depth==UINT_MAX)return EOVERFLOW;
 list->previous_tick=tick;list->dispatch_depth++;
 struct ssx3_audio_tick_listener *listener=list->first;
 while(listener){
  if(!listener->invoke){list->dispatch_depth--;return EINVAL;}
  listener->invoke(listener->context);
  /* Source reloads the live next link after the callback. */
  listener=listener->next;
 }
 list->dispatch_depth--;return 0;
}
