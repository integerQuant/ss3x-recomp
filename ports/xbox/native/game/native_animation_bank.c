#include "native_animation_bank.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static uint16_t u16(const unsigned char *p)
{return (uint16_t)((uint16_t)p[0]|((uint16_t)p[1]<<8));}
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int span(size_t offset,size_t count,size_t stride,size_t bytes)
{return offset<=bytes&&(!stride||count<=(bytes-offset)/stride);}
void ssx3_animation_bank_close(struct ssx3_animation_bank *bank)
{
 if(!bank)return;
 for(size_t i=0;i<bank->segment_count;i++)ssx3_animation_segment_close(&bank->segments[i].keys);
 free(bank->segments);free(bank->events);free(bank->clips);free(bank->source_bytes);memset(bank,0,sizeof *bank);
}
enum ssx3_animation_decode_result ssx3_animation_bank_open(
 struct ssx3_animation_bank *bank,const void *data,size_t bytes,size_t clip_count)
{
 if(!bank||bank->clips||bank->segments||bank->events||bank->source_bytes||!data||bytes<16||
    !span(16,clip_count,20,bytes))return SSX3_ANIMATION_DECODE_INVALID;
 bank->source_bytes=malloc(bytes);if(!bank->source_bytes)return SSX3_ANIMATION_DECODE_NOMEM;
 memcpy(bank->source_bytes,data,bytes);bank->source_size=bytes;
 const unsigned char *p=bank->source_bytes;
 size_t segment_offset=u32(p+4),event_offset=u32(p+8),compressed_offset=u32(p+12);
 if(segment_offset>bytes||event_offset>bytes||compressed_offset>bytes)goto invalid;
 if(clip_count>SIZE_MAX/sizeof *bank->clips)goto invalid;
 bank->clips=clip_count?calloc(clip_count,sizeof *bank->clips):NULL;
 if(clip_count&&!bank->clips)goto nomem;
 bank->clip_count=clip_count;size_t segment_count=0,event_count=0;
 for(size_t i=0;i<clip_count;i++) {
  const unsigned char *entry=p+16+i*20;struct ssx3_animation_clip *clip=&bank->clips[i];
  clip->name_id=u32(entry);
  if(!clip->name_id)continue;
  clip->first_segment=u32(entry+4);
  clip->group_count=u16(entry+8);clip->segments_per_group=u16(entry+10);
  clip->frame_count=u16(entry+12);clip->frames_per_segment=u16(entry+14);
  clip->first_event=u16(entry+16);clip->event_count=u16(entry+18);
  size_t n=(size_t)clip->group_count*clip->segments_per_group;
  if((size_t)clip->first_segment>SIZE_MAX-n)goto invalid;
  size_t end=(size_t)clip->first_segment+n;if(end>segment_count)segment_count=end;
  end=(size_t)clip->first_event+clip->event_count;if(end>event_count)event_count=end;
 }
 if(!span(segment_offset,segment_count,8,bytes)||!span(event_offset,event_count,4,bytes)||
    segment_count>SIZE_MAX/sizeof *bank->segments||event_count>SIZE_MAX/sizeof *bank->events)goto invalid;
 bank->segments=segment_count?calloc(segment_count,sizeof *bank->segments):NULL;
 if(segment_count&&!bank->segments)goto nomem;
 bank->segment_count=segment_count;
 bank->events=event_count?calloc(event_count,sizeof *bank->events):NULL;
 if(event_count&&!bank->events)goto nomem;
 bank->event_count=event_count;
 for(size_t i=0;i<event_count;i++) {
  const unsigned char *entry=p+event_offset+i*4;
  bank->events[i].time=u16(entry);bank->events[i].token=u16(entry+2);
 }
 for(size_t i=0;i<clip_count;i++) {
  const struct ssx3_animation_clip *clip=&bank->clips[i];
  if(!clip->name_id)continue;
  size_t n=(size_t)clip->group_count*clip->segments_per_group;
  for(size_t j=0;j<n;j++) {
   size_t index=(size_t)clip->first_segment+j;
   if(bank->segments[index].keys.components)continue;
   const unsigned char *entry=p+segment_offset+index*8;size_t offset=u32(entry);
   if(offset>bytes-compressed_offset)goto invalid;
   size_t absolute=compressed_offset+offset;
   bank->segments[index].group=entry[4];
   enum ssx3_animation_decode_result status=ssx3_animation_segment_decode(
    &bank->segments[index].keys,p+absolute,bytes-absolute,u16(entry+6));
   if(status==SSX3_ANIMATION_DECODE_NOMEM)goto nomem;
   if(status!=SSX3_ANIMATION_DECODE_OK)goto invalid;
   bank->segments[index].keys.bank_bytes=p;bank->segments[index].keys.bank_size=bytes;
   bank->segments[index].keys.bank_offset=absolute;
  }
 }

 return SSX3_ANIMATION_DECODE_OK;
nomem:ssx3_animation_bank_close(bank);return SSX3_ANIMATION_DECODE_NOMEM;
invalid:ssx3_animation_bank_close(bank);return SSX3_ANIMATION_DECODE_INVALID;
}
