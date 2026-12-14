#include "frontend/riders/character_rewards.h"
#include <stdlib.h>
#include <string.h>

static uint32_t read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}

enum ssx3_character_rewards_result ssx3_character_rewards_open(struct ssx3_character_rewards *owner,
 struct ssx3_native_file_channel *channel,int priority)
{
 if(!owner||!channel||owner->channel)return SSX3_CHARACTER_REWARDS_INVALID;
 owner->channel=channel;owner->priority=priority;
 uint32_t file_size=0;
 if(!ssx3_native_file_path_info(channel,NULL,"data/be/rwrdxbx.dat",&file_size,&owner->result))return SSX3_CHARACTER_REWARDS_FILE;
 owner->input=malloc(file_size?file_size:1);
 if(!owner->input)return SSX3_CHARACTER_REWARDS_NOMEM;
 if(!ssx3_scene_sync_read_attempt(channel,"data/be/rwrdxbx.dat",owner->input,file_size,
    priority,&owner->file,&owner->result))return SSX3_CHARACTER_REWARDS_FILE;
 const unsigned char *data=owner->input;
 size_t size=file_size,position=0;
 const unsigned char *records[9]={0};size_t counts[9]={0};
 if(!data)return SSX3_CHARACTER_REWARDS_INVALID;
 for(unsigned i=0;i<9;i++) {
  if(position>size||size-position<8)return SSX3_CHARACTER_REWARDS_INVALID;
  uint32_t tag=read32(data+position),count=read32(data+position+4);position+=8;
  if(tag>=9||!count)continue;
  size_t width=tag<2?12:tag==2?8:16;
  if(count>(size-position)/width)return SSX3_CHARACTER_REWARDS_INVALID;
  records[tag]=data+position;counts[tag]=count;position+=(size_t)count*width;
 }
 if(position>size||size-position<4)return SSX3_CHARACTER_REWARDS_INVALID;
 position+=4;
 size_t string_bytes=size-position;
 owner->strings=malloc(string_bytes?string_bytes:1);
 if(!owner->strings)return SSX3_CHARACTER_REWARDS_NOMEM;
 memcpy(owner->strings,data+position,string_bytes);
 for(unsigned tag=0;tag<9;tag++) {
  if(!counts[tag])continue;
  struct ssx3_character_reward *out=calloc(counts[tag],sizeof *out);
  if(!out)return SSX3_CHARACTER_REWARDS_NOMEM;
  owner->categories[tag].items=out;owner->categories[tag].count=counts[tag];
  size_t width=tag<2?12:tag==2?8:16;
  unsigned fields=tag==2?2:3;
  for(size_t i=0;i<counts[tag];i++) {
   const unsigned char *row=records[tag]+i*width;
   for(unsigned j=0;j<fields;j++) {
    uint32_t offset=read32(row+j*4);
    if(!offset)continue;
    if(offset>string_bytes||!memchr(owner->strings+offset-1,0,string_bytes-offset+1))return SSX3_CHARACTER_REWARDS_INVALID;
    out[i].text[j]=owner->strings+offset-1;
   }
   if(width==16)out[i].value=read32(row+12);
  }
 }
 free(owner->input);owner->input=NULL;return SSX3_CHARACTER_REWARDS_OK;
}

int ssx3_character_rewards_close(struct ssx3_character_rewards *owner)
{
 if(!owner)return 1;
 if(owner->channel&&owner->file&&
    !ssx3_scene_sync_close(owner->channel,owner->priority,&owner->file,&owner->result))return 0;
 for(unsigned i=0;i<9;i++)free(owner->categories[i].items);
 free(owner->strings);
 free(owner->input);
 *owner=(struct ssx3_character_rewards){0};return 1;
}
