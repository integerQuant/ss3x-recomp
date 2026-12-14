#include "scene/settings/setting_channels.h"
#include <stdlib.h>
#include <string.h>
static uint32_t word(const uint8_t *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
void ssx3_scene_setting_channels_close(struct ssx3_scene_setting_channels *owner)
{
 if(owner->assets)for(size_t i=0;i<owner->count;i++)
  ssx3_scene_setting_asset_close(&owner->assets[i]);
 free(owner->assets);free(owner->channels);memset(owner,0,sizeof *owner);
}
int ssx3_scene_setting_channels_open(struct ssx3_scene_setting_channels *owner,
 const uint8_t *chunk,size_t length)
{
 if(!owner||owner->opened||owner->assets||owner->channels)return 0;
 owner->layer.kind=3;
 if(!chunk) {owner->opened=1;return 1;}
 if(length<4)return 0;
 if(word(chunk)!=16) {owner->opened=1;return 1;}
 if(length<8)return 0;
 uint32_t raw_count=word(chunk+4);int32_t signed_count;memcpy(&signed_count,&raw_count,4);
 owner->layer.entry_count=signed_count;
 if(signed_count<=0){owner->opened=1;return 1;}
 size_t count=(size_t)signed_count;
 if(count>(length-8)/4 || count>SIZE_MAX/sizeof *owner->assets ||
    count>SIZE_MAX/sizeof *owner->channels)return 0;
 owner->assets=calloc(count,sizeof *owner->assets);
 owner->channels=calloc(count,sizeof *owner->channels);
 if(!owner->assets||!owner->channels){ssx3_scene_setting_channels_close(owner);return 0;}
 owner->count=count;
 for(size_t i=0;i<count;i++) {
  uint32_t offset=word(chunk+8+i*4);
  if(offset==UINT32_MAX)continue;
  if(offset>=length || !ssx3_scene_setting_asset_open(&owner->assets[i],chunk+offset,length-offset)) {
   ssx3_scene_setting_channels_close(owner);return 0;
  }
  owner->channels[i]=&owner->assets[i];
 }
 owner->layer.channels=owner->channels;owner->layer.channel_capacity=count;
 owner->opened=1;return 1;
}
