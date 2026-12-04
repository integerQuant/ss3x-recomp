#include "native_sound_sequence.h"
#include "native_game_scheduler.h"
#include "native_renderer_numeric.h"
#include "native_music_player.h"
#include "native_music_player_name.h"
#include "native_audio_stream_registry.h"
#include "native_audio_tick_owner.h"
#include "native_music_voice.h"
#include "native_sound_device.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdio.h>
#include <stdatomic.h>

enum { BANKS=4,QUEUE=16,ARENA_BYTES=2048 };
/*3086C0 is process state, initially100 in authenticated .data. It survives
 * individual sequence/service destruction. Its only original writer18B670
 * and player construction are serialized by the real shared audio actor. */
static int8_t process_player_factor=100;
struct sound_bank;
struct sound_player_history {int32_t sample,length,step,handle;};
struct ssx3_native_sequence_player {
 struct ssx3_music_player player; /* first: the real bank publication */
 struct ssx3_native_sequence_player **owner_slot;
 struct ssx3_high_stream stream;
 struct ssx3_high_stream_track *tracks;
 char *path;
 struct sound_player_history *history;
 size_t history_count;
 unsigned reset_completed;
 const struct ssx3_native_sound_command *pending_command;
 struct ssx3_native_sound_event *pending_event;
 struct ssx3_music_player command_snapshot;
 int32_t queued_sample,queued_step;
 unsigned queued_index,queued_count,queued_limit,queued_advance,queued_repeat,queued_committed;
 uint32_t queued_history_length;
 void *workspace;size_t workspace_bytes;
 unsigned bank_index,player_index,published;
 unsigned pause_borrowers;struct ssx3_sound_cancel_outcome close_out;
};
/* Native sample selection fields used by 18C409/18D350. The remaining
 * sample resource descriptors must be decoded by the unfinished stream
 * owner; the immutable xDFP allocation remains owned by this bank. */
struct sound_sample_range { int8_t first,last; int16_t sample; };
struct ssx3_native_sequence_sample {
 int16_t marker; uint8_t stream_index,group,remap_index;
 uint16_t selected_sample;
 uint32_t descriptor,shape,control,auxiliary;
 struct sound_sample_range *ranges;size_t range_count;
};
struct sound_remap_entry { int16_t from; uint16_t to; };
struct sound_remap { struct sound_remap_entry *entries; size_t count; };
struct sound_sample_extent { uint32_t offset,length; };
struct ssx3_native_sound_event {
 struct ssx3_native_sound_program *program;
 struct ssx3_native_sound_program generated_program;
 struct ssx3_native_sound_command *commands;
 uint32_t start_time,duration,last_time,metadata,arena_offset,arena_size;
 uint32_t *duration_ref,*metadata_ref;
 struct sound_bank *arena_owner;
 unsigned native_leases;int arena_live,persistent;
};
struct sound_bank {
 uint8_t category;uint32_t mask;
 unsigned char *backing;size_t backing_size;
 struct ssx3_native_sound_program *programs;size_t program_count;
 struct ssx3_native_sound_event *program_events;
 struct ssx3_native_sequence_sample *samples;size_t sample_count;
 struct sound_remap *remaps;size_t remap_count;
 struct sound_sample_extent *extents;size_t extent_count;
 struct ssx3_native_sequence_sample sentinel;int sentinel_valid;
 uint32_t *parameters;size_t parameter_count;
 struct ssx3_native_sound_event *queue[QUEUE];unsigned queued;
 struct ssx3_music_player *players[24];
 uint32_t transition_time[3];int32_t transition_delta[3];
 uint32_t process_interval,audio_interval;
 int32_t dominant_group,dominant_index;uint32_t dominant_priority;int16_t control_values[16];
};
struct ssx3_native_sound_sequence_owner {
 struct ssx3_native_game_scheduler *scheduler;int32_t frequency;
 struct sound_bank banks[BANKS];uint32_t selected_mask;
 uint8_t all_paused;
 struct sound_bank *selected;uint8_t initialized;
 ssx3_native_sound_sample_selected sample_selected;
 ssx3_native_sound_borrower_retire borrower_retire;void *callback_context;
 struct ssx3_audio_channel_actor *actor;
 struct ssx3_audio_stream_registry *streams;
 struct ssx3_audio_tick_owner *tick;
 struct ssx3_high_stream_table *high;
 struct ssx3_manual_stream_events *manual;
 unsigned audio_installed,process_installed,dispatching;
 uint32_t sequence_now,last_synchronized_start;
 uint8_t dispatch_kind;
 struct {
  struct {struct ssx3_native_sequence_player *player;uint32_t saved_factor;uint16_t pitch;uint8_t paused,started;} targets[BANKS*24];
  const void *caller;unsigned active,cancel,count,cursor;uint32_t mask;uint8_t requested,all_paused;int error;struct ssx3_sound_cancel_outcome cancel_out;
 } pause_mask;
};
static uint16_t le16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t le32(const unsigned char *p){return (uint32_t)le16(p)|(uint32_t)le16(p+2)<<16;}
static int bounded(size_t off,size_t count,size_t bytes){return off<=bytes&&count<=bytes-off;}
static int indexed_offset(const unsigned char *p,size_t n,size_t table,size_t i,size_t *out)
{
 if(i>(SIZE_MAX-table)/2u||!bounded(table+i*2u,2,n))return 0;
 int16_t word;uint16_t bits=le16(p+table+i*2u);memcpy(&word,&bits,sizeof word);
 if(word<0)return 0;*out=(size_t)(uint16_t)word*4u;return bounded(*out,16,n);
}
static void free_programs(struct sound_bank *bank)
{
 for(size_t i=0;i<bank->program_count;i++)free(bank->programs[i].commands);
 if(bank->samples)for(size_t i=0;i<bank->sample_count;i++)free(bank->samples[i].ranges);
 free(bank->sentinel.ranges);bank->sentinel.ranges=NULL;bank->sentinel.range_count=0;bank->sentinel_valid=0;
 if(bank->remaps)for(size_t i=0;i<bank->remap_count;i++)free(bank->remaps[i].entries);
 free(bank->program_events);free(bank->programs);free(bank->samples);free(bank->remaps);free(bank->extents);free(bank->parameters);free(bank->backing);
 bank->program_events=NULL;
 bank->programs=NULL;bank->samples=NULL;bank->remaps=NULL;bank->backing=NULL;
 bank->extents=NULL;bank->extent_count=0;
 bank->parameters=NULL;bank->parameter_count=0;
 bank->program_count=bank->sample_count=bank->remap_count=bank->backing_size=0;
}
int ssx3_native_sound_sequence_open(struct ssx3_native_sound_sequence_owner **out,
 struct ssx3_native_game_scheduler *scheduler,int32_t frequency,int *error)
{
 if(!out||*out||!scheduler||frequency<=0||!error){if(error)*error=EINVAL;return 0;}
 *error=0;struct ssx3_native_sound_sequence_owner *o=calloc(1,sizeof *o);
 if(!o){*error=ENOMEM;return 0;}o->scheduler=scheduler;o->frequency=frequency;o->initialized=1;*out=o;return 1;
}
int ssx3_native_sound_sequence_load_bank(struct ssx3_native_sound_sequence_owner *o,
 const void *bytes,size_t n,int32_t *result,int *error)
{
 if(!o||!bytes||!result||!error){if(error)*error=EINVAL;return 0;}*error=0;*result=-1;
 if(o->selected_mask){*result=-18;return 1;}
 const unsigned char *p=bytes;if(n<32||memcmp(p,"xDFP",4)||p[4]!=4)return 1;
 unsigned category=p[12],samples=le16(p+18),events=p[15],free_slot=BANKS,matching=0;
 for(unsigned i=0;i<BANKS;i++){if(!o->banks[i].backing){if(free_slot==BANKS)free_slot=i;}
  else if(o->banks[i].category==category)++matching;}
 if(free_slot==BANKS||!samples||!events)return 1;
 size_t last_sample;if(!indexed_offset(p,n,32u,samples-1u,&last_sample))return 1;
 uint32_t shape=le32(p+last_sample+4);size_t sample_extra=(size_t)((shape>>12)&31u)*4u;
 if(last_sample>SIZE_MAX-16u-sample_extra)return 1;
 size_t event_table=last_sample+16u+sample_extra;
 if(!bounded(event_table,(size_t)events*2u,n))return 1;
 struct sound_bank temp={0};temp.programs=calloc(events,sizeof *temp.programs);
 temp.samples=calloc(samples,sizeof *temp.samples);
 size_t remaps=p[16];temp.remap_count=remaps;
 if(remaps)temp.remaps=calloc(remaps,sizeof *temp.remaps);
 temp.backing=malloc(n);if(!temp.programs||!temp.samples||(remaps&&!temp.remaps)||!temp.backing){free_programs(&temp);*error=ENOMEM;return 0;}
 /* 1894F1 places the sample-offset table at +20; 18DD38 can use
  * index -1 and therefore reads the signed offset at header +1E. */
 int16_t sentinel_offset;uint16_t sentinel_bits=le16(p+30);
 memcpy(&sentinel_offset,&sentinel_bits,sizeof sentinel_offset);
 if(sentinel_offset>=0&&bounded((size_t)sentinel_offset*4u,4,n)){
  size_t at=(size_t)sentinel_offset*4u;uint32_t descriptor=le32(p+at);uint16_t marker_bits=le16(p+at);
  memcpy(&temp.sentinel.marker,&marker_bits,sizeof marker_bits);
  temp.sentinel.stream_index=p[at+2]&31u;temp.sentinel.group=(uint8_t)((descriptor>>21)&63u);temp.sentinel.descriptor=descriptor;
  /* 18DA00 first tests the sentinel marker; its remaining fields and ranges
   * are read only for an actual non-positive descriptor. */
  if(temp.sentinel.marker<=0&&bounded(at,16,n)){
   temp.sentinel.remap_index=p[at+4];temp.sentinel.shape=le32(p+at+4);temp.sentinel.control=le32(p+at+8);temp.sentinel.auxiliary=le32(p+at+12);
   size_t count=(temp.sentinel.shape>>12)&31u;
   if(bounded(at+16,count*4u,n)){
    if(count){temp.sentinel.ranges=calloc(count,sizeof *temp.sentinel.ranges);if(!temp.sentinel.ranges){free_programs(&temp);*error=ENOMEM;return 0;}}
    temp.sentinel.range_count=count;for(size_t j=0;j<count;j++){const unsigned char *r=p+at+16+j*4u;
     temp.sentinel.ranges[j].first=(int8_t)r[0];temp.sentinel.ranges[j].last=(int8_t)r[1];uint16_t sample=le16(r+2);memcpy(&temp.sentinel.ranges[j].sample,&sample,2);}
    temp.sentinel_valid=1;
   }
  }else if(temp.sentinel.marker>0)temp.sentinel_valid=1;
 }
 temp.process_interval=50;temp.audio_interval=10;
 memcpy(temp.backing,p,n);temp.backing_size=n;temp.program_count=events;temp.sample_count=samples;temp.category=(uint8_t)category;
 for(size_t i=0;i<samples;i++){
  size_t at;if(!indexed_offset(p,n,32u,i,&at)){free_programs(&temp);return 1;}
  uint32_t descriptor=le32(p+at);uint16_t marker_bits=le16(p+at);
  memcpy(&temp.samples[i].marker,&marker_bits,sizeof marker_bits);
  temp.samples[i].stream_index=p[at+2]&31u;
  temp.samples[i].group=(uint8_t)((descriptor>>21)&63u);
  temp.samples[i].remap_index=p[at+4];
  temp.samples[i].descriptor=descriptor;temp.samples[i].shape=le32(p+at+4);
  temp.samples[i].control=le32(p+at+8);temp.samples[i].auxiliary=le32(p+at+12);
  size_t count=(temp.samples[i].shape>>12)&31u;
  if(!bounded(at+16,count*4u,n)){free_programs(&temp);return 1;}
  if(count){
   temp.samples[i].ranges=calloc(count,sizeof *temp.samples[i].ranges);
   if(!temp.samples[i].ranges){free_programs(&temp);*error=ENOMEM;return 0;}
   temp.samples[i].range_count=count;
   for(size_t j=0;j<count;j++){
    const unsigned char *entry=p+at+16+j*4;
    memcpy(&temp.samples[i].ranges[j].first,entry,1);
    memcpy(&temp.samples[i].ranges[j].last,entry+1,1);
    uint16_t bits=le16(entry+2);
    memcpy(&temp.samples[i].ranges[j].sample,&bits,sizeof bits);
   }
  }
  /* 18D642 selects the published sample from the high twelve bits of
   * this word; resolve its index against this bank when launching it. */
  temp.samples[i].selected_sample=(uint16_t)(le32(p+at+8)>>20);
  if(temp.samples[i].remap_index>remaps){free_programs(&temp);return 1;}
 }
 for(size_t i=0;i<events;i++){
  size_t at;if(!indexed_offset(p,n,event_table,i,&at)){free_programs(&temp);return 1;}
  uint32_t metadata=le32(p+at+12);size_t count=(metadata>>16)&63u;
  if(!bounded(at+16,count*16u,n)){free_programs(&temp);return 1;}
  struct ssx3_native_sound_program *program=&temp.programs[i];program->duration=le32(p+at+4);program->metadata=metadata;program->command_count=count;
  if(count){program->commands=calloc(count,sizeof *program->commands);if(!program->commands){free_programs(&temp);*error=ENOMEM;return 0;}}
  for(size_t j=0;j<count;j++){const unsigned char *x=p+at+16+j*16u;
   program->commands[j]=(struct ssx3_native_sound_command){le32(x),le32(x+4),le32(x+8),le32(x+12)};}
 }
 /* 1893E0 derives the remap offset table immediately after the final
  * event. 18D350 applies matching pairs in order to the current selection. */
 size_t last_event;if(!indexed_offset(p,n,event_table,events-1u,&last_event)){free_programs(&temp);return 1;}
 size_t last_count=(le32(p+last_event+12)>>16)&63u;
 if(!bounded(last_event+16,last_count*16u,n)){free_programs(&temp);return 1;}
 size_t remap_table=last_event+16+last_count*16u;
 if(!bounded(remap_table,(remaps+1u)*4u,n)){free_programs(&temp);return 1;}
 for(size_t i=0;i<remaps;i++){
  uint32_t first=le32(p+remap_table+4*i),next=le32(p+remap_table+4*(i+1));
  if(first>n/4u||next>n/4u){free_programs(&temp);return 1;}
  if(next<=first)continue;
  size_t start=(size_t)first*4u,count=(size_t)(next-first);
  if(!bounded(start,count*4u,n)){free_programs(&temp);return 1;}
  struct sound_remap *map=&temp.remaps[i];map->entries=calloc(count,sizeof *map->entries);
  if(!map->entries){free_programs(&temp);*error=ENOMEM;return 0;}map->count=count;
  for(size_t j=0;j<count;j++){
   uint32_t value=le32(p+start+4*j);uint16_t from=(uint16_t)(value>>16);
   memcpy(&map->entries[j].from,&from,sizeof from);map->entries[j].to=(uint16_t)value;
  }
 }
 /* 18958F–1895B5: the final remap offset selects the extent table;
  * the count-plus-one offset entries precede its eight-byte records. */
 uint32_t extent_words=le32(p+remap_table+remaps*4u);
 size_t file_count=p[13],extent_count=0;
 /* Sample markers are one-based extent selectors; the header byte is
  * instead the number of file-offset entries before the extent array. */
 for(size_t i=0;i<samples;i++)if(temp.samples[i].marker>0&&
    (size_t)temp.samples[i].marker>extent_count)extent_count=(size_t)temp.samples[i].marker;
 if(extent_words>n/4u){free_programs(&temp);return 1;}
 size_t extent_table=(size_t)extent_words*4u;
 if(!bounded(extent_table,(file_count+1u)*4u,n)){free_programs(&temp);return 1;}
 uint32_t parameter_words=le32(p+extent_table+file_count*4u);
 if(parameter_words>n/4u){free_programs(&temp);return 1;}
 size_t parameter_offset=(size_t)parameter_words*4u;
 size_t extent_start=extent_table+(file_count+1u)*4u;
 if(parameter_offset<extent_start||!bounded(extent_start,extent_count*8u,parameter_offset)){
  free_programs(&temp);return 1;
 }
 if(extent_count){
  temp.extents=calloc(extent_count,sizeof *temp.extents);
  if(!temp.extents){free_programs(&temp);*error=ENOMEM;return 0;}
  temp.extent_count=extent_count;
  const unsigned char *entries=p+extent_start;
  for(size_t i=0;i<extent_count;i++){
   temp.extents[i].offset=le32(entries+i*8u);
   temp.extents[i].length=le32(entries+i*8u+4u);
  }
 }
 size_t parameter_count=0;
 for(size_t i=0;i<samples;i++){
  size_t referenced=(temp.samples[i].control>>10)&31u;
  if(referenced>parameter_count)parameter_count=referenced;
 }
 if(parameter_count){
  if(!bounded(parameter_offset,parameter_count*4u,n)){free_programs(&temp);return 1;}
  temp.parameters=calloc(parameter_count,sizeof *temp.parameters);
  if(!temp.parameters){free_programs(&temp);*error=ENOMEM;return 0;}
  temp.parameter_count=parameter_count;
  for(size_t i=0;i<parameter_count;i++)temp.parameters[i]=le32(p+parameter_offset+i*4u);
 }
 temp.program_events=calloc(events,sizeof *temp.program_events);
 if(!temp.program_events){free_programs(&temp);*error=ENOMEM;return 0;}
 temp.mask=(UINT32_C(0x01000000)<<(category&31u))|(UINT32_C(0x10000000)<<(matching&31u));
 o->banks[free_slot]=temp;
 for(size_t i=0;i<events;i++){
  struct ssx3_native_sound_event *event=&o->banks[free_slot].program_events[i];
  struct ssx3_native_sound_program *program=&o->banks[free_slot].programs[i];
  event->program=program;event->commands=program->commands;event->metadata_ref=&program->metadata;
  event->duration_ref=&program->duration;event->arena_owner=&o->banks[free_slot];event->persistent=1;
 }
 *result=(int32_t)category;return 1;
}
int ssx3_native_sound_sequence_remap_sample(const struct ssx3_native_sound_sequence_owner *o,
 uint32_t mask,int32_t previous,int32_t desired,int32_t *result)
{
 if(!o||!result)return EINVAL;
 if(previous<0){*result=desired;return 0;}
 const struct sound_bank *bank=NULL;
 for(unsigned i=0;i<BANKS;i++)if(o->banks[i].backing&&o->banks[i].mask==mask){bank=&o->banks[i];break;}
 if(!bank||(size_t)previous>=bank->sample_count)return EINVAL;
 unsigned index=bank->samples[previous].remap_index;
 if(index){
  if(index>bank->remap_count)return EINVAL;
  const struct sound_remap *map=&bank->remaps[index-1u];
  for(size_t i=0;i<map->count;i++)if(desired==map->entries[i].from)desired=map->entries[i].to;
 }
 *result=desired;return 0;
}
static uint32_t sound_clock(struct ssx3_native_sound_sequence_owner *o)
{
 return ssx3_high_stream_clock_ms(o->scheduler,o->frequency);
}
static int32_t queue_event(struct ssx3_native_sound_sequence_owner *,uint32_t,struct ssx3_native_sound_event *);
static struct ssx3_native_sound_event *copy_program(struct sound_bank *,struct ssx3_native_sound_program *,int *);
static void free_unqueued(struct ssx3_native_sound_event *);
/* 18D290: the current sample chooses its next range using the real
 * target player's cursor. A missing range is the original -1 result. */
static int next_sample(struct sound_bank *bank,int32_t sample,uint8_t parameter,int32_t *out)
{
 struct ssx3_native_sequence_sample *record;
 if(sample==-1&&bank->sentinel_valid)record=&bank->sentinel;
 else {if(sample<0||(size_t)sample>=bank->sample_count)return EINVAL;record=&bank->samples[sample];}
 if(record->stream_index>=24||!bank->players[record->stream_index])return EINVAL;
 struct ssx3_music_player *source=bank->players[record->stream_index];
 int value=parameter;
 if(source->range_previous==(int16_t)sample){
  int cycle=(int)(source->range_cursor&15u);if(cycle&8)cycle-=16;
  value=(uint8_t)cycle&127u;
  if((int32_t)record->descriptor>0&&(record->descriptor&UINT32_C(0xf0000000))){
   source->range_cursor=(uint8_t)(cycle-1)&15u;
   if(!cycle)source->range_previous=-1;
  }
 }
 int32_t next=-1;int best=127;size_t closest=0;
 for(size_t i=0;i<record->range_count;i++){
  const struct sound_sample_range *r=&record->ranges[i];
  if(value>=r->first&&value<=r->last){next=r->sample;break;}
 }
 if(next<0)for(size_t i=0;i<record->range_count;i++){
  const struct sound_sample_range *r=&record->ranges[i];
  int a=value-r->first,b=value-r->last;if(a<0)a=-a;if(b<0)b=-b;
  int distance=a<b?a:b;if(best>distance){best=distance;closest=i;}
 }
 if(next<0&&record->range_count)next=(uint16_t)record->ranges[closest].sample;
 *out=next;return 0;
}
/* 18D290/18D350/18DA00 select from the actual decoded range owner,
 * including the shared and generated event producers below. */
static int resolve_sample(struct ssx3_native_sound_sequence_owner *o,struct sound_bank *bank,
 int32_t previous,int32_t desired,uint8_t parameter,int32_t *out)
{
 const uint8_t original_parameter=parameter;
 int32_t selected;int error=ssx3_native_sound_sequence_remap_sample(o,bank->mask,previous,desired,&selected);
 if(error)return error;
 for(size_t steps=0;steps<=bank->sample_count;steps++){
  struct ssx3_native_sequence_sample *record;
  if(selected==-1&&bank->sentinel_valid)record=&bank->sentinel;
  else {if(selected<0||(size_t)selected>=bank->sample_count)return EINVAL;record=&bank->samples[selected];}
  if(record->marker>0)return ssx3_native_sound_sequence_remap_sample(o,bank->mask,previous,selected,out);
  if(record->stream_index>=24||!bank->players[record->stream_index])return EINVAL;
  struct ssx3_music_player *source=bank->players[record->stream_index];
  if(record->marker==0){
   source->current_sample=record;
   unsigned selector=(record->control>>10)&31u;
   if(selector){
    if(selector>bank->parameter_count)return EINVAL;
    uint8_t raw_parameter=(uint8_t)bank->parameters[selector-1u];int8_t signed_parameter;
    memcpy(&signed_parameter,&raw_parameter,sizeof signed_parameter);
    uint32_t argument=UINT32_C(0x25a00000)|(((selector<<8)-1u)&UINT32_C(0x7f00));
    if(signed_parameter<0)argument|=UINT32_C(0x8064);
    struct ssx3_native_sound_command command={.targets=UINT32_C(0x1f000001),
     .time=o->sequence_now+UINT32_C(0x25a0),.operation=UINT32_C(0x6ff),.argument=argument};
    struct ssx3_native_sound_program generated={.duration=UINT32_C(0x25a0),
     .metadata=UINT32_C(0x10000),
     .command_count=1,.commands=&command};
    int native_error=0;struct ssx3_native_sound_event *event=copy_program(bank,&generated,&native_error);
    if(!event)return native_error?native_error:ENOSPC;
    event->generated_program=generated;event->generated_program.commands=event->commands;
    event->program=&event->generated_program;
    (void)queue_event(o,bank->mask,event);free_unqueued(event);
   }
   if((record->shape&UINT32_C(0xe0000))==UINT32_C(0x20000))
    parameter=(uint8_t)(((uint64_t)o->sequence_now*UINT32_C(0xb21642c9)>>36)&127u);
   if(o->sample_selected)o->sample_selected(o->callback_context,bank->mask,(int16_t)selected);
  }else if(record->marker==-1){
   int top=(int)(record->descriptor>>28);if(top&8)top-=16;
   if(top&&source->range_previous!=(int16_t)selected){source->range_cursor=(uint8_t)top&15u;source->range_previous=(int16_t)selected;}
  }else if(record->marker==-2){
   parameter=(uint8_t)(((uint64_t)o->sequence_now*UINT32_C(0xb21642c9)>>36)&127u);
  }else if(record->marker==-3){
   size_t index=(record->auxiliary>>2)&4095u;
   if(index>=bank->program_count)return EINVAL;
   /* 18DBE1 queues the bank's live event itself, not an arena copy. */
   (void)queue_event(o,bank->mask,&bank->program_events[index]);
  }else return ENOTSUP;
  int32_t next;error=next_sample(bank,selected,parameter,&next);if(error)return error;
  error=ssx3_native_sound_sequence_remap_sample(o,bank->mask,previous,next,&selected);if(error)return error;
  parameter=original_parameter;
 }
 return ELOOP;
}
struct sound_timing {
 uint32_t mode,period,interval,total,remaining_interval,remaining_period,position;
 int32_t beat;
};
/* FILD loads the signed word exactly; the unsigned correction is an
 * actual PC24 FADD when the sign bit is set, before any F32 store. */
static double unsigned_fild(uint32_t bits)
{
 int32_t value;memcpy(&value,&bits,sizeof value);
 return value<0?ssx3_native_pc24_add_memory_extended((double)value,4294967296.0f):(double)value;
}
/* 18B130/18B2F0/18B4B0 update the three live high-stream controls.
 * Their interpolation uses the bank-wide parameters installed by the event. */
static int advance_transition(struct sound_bank *bank,struct ssx3_music_player *p,
 unsigned which,uint32_t now)
{
 struct ssx3_music_transition *t=&p->transition[which];
 if(t->delta<0)return 0;
 if(!p->table||!p->actor||p->stream_handle<0||p->stream_handle>=24)return EINVAL;
 struct ssx3_high_stream *stream=p->table->slots[p->stream_handle];
 if(!stream)return EINVAL;
 double fraction=ssx3_native_pc24_divide_registers(unsigned_fild(now-t->start),
                                                   unsigned_fild(bank->transition_time[which]));
 enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(fraction,1.0);
 int complete=order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER;
 int32_t value;
 if(complete)value=which==0?p->volume_target:t->target;
 else{
  float f=ssx3_native_pc24_store_extended(fraction);
  if(t->target>=t->from)f=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(1.0,(double)f));
  double curve=-1.0;
  switch((uint32_t)bank->transition_delta[which]&127u){
   case 1:curve=ssx3_native_pc24_sub_registers(1.0,(double)f);break;
   case 2:curve=ssx3_native_pc24_sub_registers(1.0,ssx3_native_pc24_mul_pair_extended(f,f));break;
   case 3:curve=ssx3_native_pc24_mul_extended(ssx3_native_pc24_divide_memory(1.0,f),0.04f);break;
  }
  enum ssx3_numeric_order low=ssx3_native_pc24_compare_registers(curve,0.0);
  enum ssx3_numeric_order high=ssx3_native_pc24_compare_registers(curve,1.0);
  if(low==SSX3_NUM_LESS||low==SSX3_NUM_UNORDERED||high==SSX3_NUM_GREATER||high==SSX3_NUM_UNORDERED)return 0;
  int difference=(int)t->target-(int)t->from;if(difference<0)difference=-difference;
  int minimum=t->target<t->from?t->target:t->from;
  double scaled=ssx3_native_pc24_mul_registers(curve,(double)difference);
  uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_add_registers(scaled,(double)minimum));
  memcpy(&value,&bits,sizeof value);
 }
 int32_t result=-8;int error;
 if(which==0)error=ssx3_high_stream_set_volume(stream,p->actor,value,&result);
 else if(which==1)error=ssx3_high_stream_set_send(stream,p->actor,0,(int8_t)value,&result);
 else error=ssx3_high_stream_set_level(stream,p->actor,(int8_t)value,&result);
 if(error)return error;
 if(complete){t->from=t->delta=t->target=-1;t->start=0;if(which==0)p->volume_target=-1;}
 return 0;
}

/* 18CEE0's direct-stream 105B10 consumer. All integer inputs are meaningful
 * game words, and each source F32 store is retained at its actual point. */
static int dominant_timing(struct ssx3_native_sound_sequence_owner *o,struct sound_bank *bank,
 struct ssx3_music_player *player,struct sound_timing *out)
{
 if(!player||!out||player->sample_selector<0||(size_t)player->sample_selector>=bank->sample_count)return EINVAL;
 const struct ssx3_native_sequence_sample *sample=&bank->samples[player->sample_selector];
 if(sample->marker<=0||(size_t)(sample->marker-1)>=bank->extent_count)return EINVAL;
 uint32_t length=bank->extents[sample->marker-1].length;
 unsigned subdivisions=(sample->shape>>20)&15u,groups=(sample->shape>>24)&15u;
 float length_f=ssx3_native_pc24_store_extended(unsigned_fild(length));
 float period=length_f;
 if(groups)period=ssx3_native_pc24_div_store((double)length_f,(float)(groups*subdivisions));
 float interval=ssx3_native_pc24_div_store((double)length_f,(float)subdivisions);
 struct ssx3_native_sequence_player *owner=(struct ssx3_native_sequence_player *)player;
 int32_t first,second;int error=ssx3_high_stream_timing(&owner->stream,o->actor,&first,&second);if(error)return error;
 int step=(int)((player->sequence_bits>>4)&31u);if(step&16)step-=32;
 double retained;
 if(step>0&&(sample->auxiliary&2u)){
  uint32_t count=(uint32_t)(groups*subdivisions-step+1);
  double count_value=unsigned_fild(count);
  double track_value=unsigned_fild(player->track_length);
  double product=ssx3_native_pc24_mul_registers(count_value,track_value);
  double second_value=unsigned_fild((uint32_t)second);
  retained=ssx3_native_pc24_add_registers(product,second_value);
  double numerator=ssx3_native_pc24_sub_registers((double)length_f,retained);
  length_f=ssx3_native_pc24_div_store(numerator,period);
 }else{
  retained=unsigned_fild((uint32_t)second);
  length_f=ssx3_native_pc24_div_store(unsigned_fild((uint32_t)first),period);
 }
 int32_t beat=ssx3_float_to_game_int(length_f);
 double elapsed=ssx3_native_pc24_mul_registers((double)length_f,(double)period);
 double remain_interval=ssx3_native_pc24_sub_registers((double)interval,elapsed);
 uint32_t next_bits=(uint32_t)beat+1u;int32_t next;memcpy(&next,&next_bits,sizeof next);
 double next_boundary=ssx3_native_pc24_mul_registers((double)next,(double)period);
 double remain_period=ssx3_native_pc24_sub_registers(next_boundary,elapsed);
 out->mode=((sample->shape>>24)&15u)|(sample->control&0xf0u);
 out->period=(uint32_t)ssx3_float_to_game_int(period);out->interval=(uint32_t)ssx3_float_to_game_int(interval);
 out->total=length;out->remaining_interval=ssx3_native_pc24_integer_low_word(remain_interval);
 out->remaining_period=ssx3_native_pc24_integer_low_word(remain_period);
 out->position=ssx3_native_pc24_integer_low_word(retained);out->beat=beat;
 return 0;
}
/* 18A1F0 chooses a native event extent using the original queue order and
 * meaningful 2048-byte program-arena capacity, then owns a decoded copy. */
static struct ssx3_native_sound_event *copy_program(struct sound_bank *bank,struct ssx3_native_sound_program *program,int *error)
{
 size_t bytes=(program->command_count+1u)*16u,at=0;
 for(unsigned i=0;i<bank->queued;i++){struct ssx3_native_sound_event *other=bank->queue[i];
  if(other->arena_owner==bank&&other->arena_live&&other->arena_offset>=at&&other->arena_offset<ARENA_BYTES)
   at+=other->arena_size;
 }
 if(bytes>=ARENA_BYTES||at>=ARENA_BYTES-bytes)return NULL;
 struct ssx3_native_sound_event *event=calloc(1,sizeof *event);if(!event){*error=ENOMEM;return NULL;}
 if(program->command_count){event->commands=malloc(program->command_count*sizeof *event->commands);
  if(!event->commands){free(event);*error=ENOMEM;return NULL;}
  memcpy(event->commands,program->commands,program->command_count*sizeof *event->commands);}
 event->program=program;event->duration=program->duration;event->metadata=program->metadata;event->arena_owner=bank;
 event->duration_ref=&event->duration;event->metadata_ref=&event->metadata;
 event->arena_offset=(uint32_t)at;event->arena_size=(uint32_t)bytes;event->arena_live=1;return event;
}
static void free_unqueued(struct ssx3_native_sound_event *event)
{if(!event->native_leases&&!event->persistent){free(event->commands);free(event);}}
void ssx3_native_sound_sequence_set_callbacks(struct ssx3_native_sound_sequence_owner *o,
 ssx3_native_sound_sample_selected selected,ssx3_native_sound_borrower_retire retired,void *context)
{if(o){o->sample_selected=selected;o->borrower_retire=retired;o->callback_context=context;}}
/* 18A080 enqueues the actual shared event into every matching live bank.
 * A queue reference is a native backing lease, not a game-visible AddRef. */
int ssx3_native_sound_sequence_queued_program(const struct ssx3_native_sound_sequence_owner *o,uint32_t id,unsigned *count)
{
 if(!o||!count||!o->actor)return EINVAL;*count=0;
 int e=ssx3_native_audio_actor_lock(o->actor);if(e)return e;
 uint32_t category=UINT32_C(0x01000000)<<((id>>8)&15u);unsigned index=id&255u;
 for(unsigned i=0;i<BANKS;i++){const struct sound_bank *bank=&o->banks[i];
  if(!bank->backing||!(bank->mask&category)||index>=bank->program_count)continue;
  for(unsigned j=0;j<bank->queued;j++)if(bank->queue[j]&&bank->queue[j]->program==&bank->programs[index])++*count;
 }
 return ssx3_native_audio_actor_unlock(o->actor);
}
static int32_t queue_event(struct ssx3_native_sound_sequence_owner *o,uint32_t mask,struct ssx3_native_sound_event *event)
{
 uint32_t category=mask&UINT32_C(0xff000000);int32_t result=-8;
 for(unsigned i=0;i<BANKS;i++){struct sound_bank *bank=&o->banks[i];
  if(!bank->backing||(bank->mask&category)!=category)continue;
  if(bank->queued>=QUEUE)return -13;
  result=0;uint32_t now=sound_clock(o);event->start_time=now;event->last_time=now;
  bank->queue[bank->queued++]=event;++event->native_leases;
 }
 return result;
}
int ssx3_native_sound_sequence_event(struct ssx3_native_sound_sequence_owner *o,
 uint32_t mask,uint32_t event_id,int32_t *result,int *error)
{
 if(!o||!result||!error){if(error)*error=EINVAL;return 0;}*error=0;*result=0;
 if(!o->initialized||o->selected_mask){*result=-18;return 1;}
 /* 18BD50(-1) sets the idle selection mask to all bits. */
 o->selected_mask=UINT32_MAX;uint32_t category=UINT32_C(0x01000000)<<((event_id>>8)&15u);
 unsigned index=event_id&255u;
 for(unsigned i=0;i<BANKS;i++){struct sound_bank *bank=&o->banks[i];
  if(!bank->backing||!(bank->mask&category)||!(bank->mask&mask&UINT32_C(0x0f000000))||
     !(bank->mask&mask&UINT32_C(0xf0000000)))continue;
  o->selected=bank;o->selected_mask=bank->mask;
  if(index>=bank->program_count){*result=-13;break;}
  struct ssx3_native_sound_program *program=&bank->programs[index];
  if(program->metadata&UINT32_C(0x20000000))continue;
  struct ssx3_native_sound_event *event=copy_program(bank,program,error);
  if(!event){if(!*error)*error=ENOSPC;o->selected=NULL;o->selected_mask=0;return 0;}
  *result=queue_event(o,bank->mask,event);free_unqueued(event);
 }
 o->selected=NULL;o->selected_mask=0;return 1;
}
/* 18A2E0 compacts the selected bank's arena before shifting the queue.
 * References in another bank are real loans on the native event allocation;
 * removing this bank's arena extent must not destroy those references. */
static void retire_owned_event(struct sound_bank *bank,unsigned index)
{
 struct ssx3_native_sound_event *event=bank->queue[index];
 if(event->arena_owner==bank&&event->arena_live){
  uint32_t removed=event->arena_offset,bytes=event->arena_size;
  for(unsigned i=0;i<bank->queued;i++){
   struct ssx3_native_sound_event *other=bank->queue[i];
   if(other!=event&&other->arena_owner==bank&&other->arena_live&&other->arena_offset>removed)
    other->arena_offset-=bytes;
  }
  event->arena_live=0;
 }
 for(unsigned i=index+1;i<bank->queued;i++)bank->queue[i-1]=bank->queue[i];
 bank->queue[--bank->queued]=NULL;
 --event->native_leases;
 free_unqueued(event);
}
/* 18B9E0 returns from the first matching bank even when its selected
 * player slot is empty. The high bits remain meaningful game masks. */
static struct ssx3_music_player *find_player(struct ssx3_native_sound_sequence_owner *o,uint32_t mask,unsigned index)
{
 uint32_t category=mask&UINT32_C(0x0f000000),variant=mask&UINT32_C(0xf0000000);
 for(unsigned i=0;i<BANKS;i++){
  struct sound_bank *b=&o->banks[i];
  if(b->backing&&(b->mask&category)&&(b->mask&variant))return b->players[index];
 }
 return NULL;
}
int ssx3_native_sound_sequence_bind_memory(struct ssx3_native_sound_sequence_owner *o,uint32_t mask,
 struct ssx3_scene_backing *backing,size_t offset,size_t size)
{
 if(!o||!o->actor)return EINVAL;
 int error=ssx3_native_audio_actor_lock(o->actor);if(error)return error;
 if(o->selected_mask||o->dispatching)error=EBUSY;
 else {
  unsigned bit=0;while(bit<24&&!(mask&(UINT32_C(1)<<bit)))++bit;
  struct ssx3_music_player *player=bit<24?find_player(o,mask,bit):NULL;
  if(player){struct ssx3_native_sequence_player *owner=(struct ssx3_native_sequence_player *)player;
   if(!owner->stream.manual)error=ssx3_high_stream_bind_memory(&owner->stream,backing,offset,size);}
 }
 int release=ssx3_native_audio_actor_unlock(o->actor);return error?error:release;
}
/* 18BAE0: the first player with a strictly greater live priority wins;
 * ties keep the earlier physical slot. It observes the actual retained
 * decoded bank sample, never a synthetic sample or a playback clock. */
static void select_dominant(struct sound_bank *bank)
{
 bank->dominant_index=-1;bank->dominant_priority=0;bank->dominant_group=0;
 for(unsigned i=0;i<24;i++){
  struct ssx3_music_player *p=bank->players[i];
  if(!p||p->paused||p->sample_selector<0||!p->current_sample||p->priority<=bank->dominant_priority)continue;
  bank->dominant_priority=p->priority;bank->dominant_index=(int32_t)i;
  bank->dominant_group=p->current_sample->group;
 }
}
int ssx3_native_sound_sequence_bind(struct ssx3_native_sound_sequence_owner *o,
 struct ssx3_audio_channel_actor *actor,struct ssx3_audio_stream_registry *streams,struct ssx3_audio_tick_owner *tick,
 struct ssx3_high_stream_table *high,struct ssx3_manual_stream_events *manual)
{
 if(!o||!actor||!streams||!tick||!high||!manual||streams->actor!=actor||tick->actor!=actor||
    !streams->device||streams->device->banks.actor!=actor||tick!=&streams->device->tick||
    tick->pool!=actor->effect_pool)return EINVAL;
 if(high->banks&&high->banks!=&streams->device->banks)return EBUSY;
 if(o->actor)return EBUSY;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(o->scheduler)))return EPERM;
 high->banks=&streams->device->banks;
 o->actor=actor;o->streams=streams;o->tick=tick;o->high=high;o->manual=manual;return 0;
}
static int advance_transition(struct sound_bank *,struct ssx3_music_player *,unsigned,uint32_t);
static int advance_player_sample(struct ssx3_native_sound_sequence_owner *,struct sound_bank *,
 struct ssx3_native_sequence_player *);
static int sequence_bank_tick(struct ssx3_native_sound_sequence_owner *o,unsigned index,uint32_t now,uint8_t kind)
{
 struct sound_bank *bank=&o->banks[index];unsigned progress=0;int error=0;
 select_dominant(bank);
 if(kind!=0x42&&!ssx3_native_sound_sequence_retire_ready(o,index,now,&progress,&error))return error?error:EIO;
 o->selected=bank;o->selected_mask=bank->mask;
 uint32_t interval=kind==0x42?bank->audio_interval:bank->process_interval;
 for(unsigned i=0;i<24&&!error;i++){
  struct ssx3_music_player *p=bank->players[i];
  if(!p||p->paused)continue;
  int active=p->sample_selector>=0&&p->current_sample;
  if(active)for(unsigned j=0;j<3&&!error;j++)error=advance_transition(bank,p,j,now);
  if(error||!active||!!p->synchronized!=(kind==0x42))continue;
  if(!p->table||!p->actor||p->stream_handle<0||p->stream_handle>=24){error=EINVAL;break;}
  struct ssx3_high_stream *stream=p->table->slots[p->stream_handle];
  if(!stream){error=EINVAL;break;}
  if(p->last_start){
   if(p->last_start<=now+(interval>>1)){
    int completed=1;
    /* 105AC0 returns immediately for manual streams; the direct path
     * calls 190610 on the current track handle with a zero prebuffer. */
    if(!stream->manual){
     if(!stream->registry||!stream->tracks||!stream->track_capacity){error=EINVAL;break;}
     struct ssx3_audio_stream_mutation_result result=ssx3_audio_stream_track_prebuffer(
       stream->registry,stream->tracks[0].handle,0);
     error=result.native_error;completed=result.completed;
    }
    if(completed)p->last_start=0;
   }
   continue;
  }
  if(stream->flag_one){error=ssx3_high_stream_refresh_all(p->table,p->actor);if(error)break;}
  if(!stream->finished)continue;
  int32_t total=0;unsigned count=(p->sequence_bits>>14)&31u;
  struct ssx3_native_sequence_player *owner=(struct ssx3_native_sequence_player *)p;
  int live_count=(int8_t)stream->track_count_byte;
  for(unsigned j=0;j<count;j++)if((int)j<live_count&&j<stream->track_capacity&&
    stream->tracks[j].handle>=0&&stream->tracks[j].progress>=0){
   uint32_t bits=(uint32_t)total+(uint32_t)stream->tracks[j].progress;memcpy(&total,&bits,sizeof total);
  }
  if(p->track_deadline){if(p->track_deadline>now+p->priority+interval)continue;}
  else if(total>(int32_t)p->priority)continue;
  if(p->transition[0].target==0&&stream->voice_priority==0)p->transition[0].target=-1;
  error=advance_player_sample(o,bank,owner);
 }
 o->selected=NULL;o->selected_mask=0;
 if(error)return error;
 if(kind!=0x42)do{
  if(!ssx3_native_sound_sequence_retire_ready(o,index,now,&progress,&error))return error?error:EIO;
 }while(progress);
 return 0;
}
static int sequence_stream_continuation_active(const struct ssx3_native_sound_sequence_owner *o)
{
 for(unsigned i=0;i<24;i++){
  const struct ssx3_high_stream *s=o->high->slots[i];
  if(!s||s->manual||!s->registry||s->registry->actor!=o->actor||!s->registry->slots||s->low_handle<0||(size_t)s->low_handle>=s->registry->capacity)continue;
  const struct ssx3_audio_stream_slot *slot=&s->registry->slots[s->low_handle];
  if(slot->operations||slot->retiring||slot->reset_pending||slot->starting||slot->transition_pending)return 1;
 }
 return 0;
}
static int sequence_periodic(struct ssx3_native_sound_sequence_owner *o,uint8_t kind)
{
 if(!o||!o->actor||!o->high){fprintf(stderr,"sound sequence callback: kind=%u owner admission failed\n",(unsigned)kind);return EINVAL;}
 int error=ssx3_native_audio_actor_lock(o->actor);if(error){fprintf(stderr,"sound sequence callback: kind=%u actor lock error=%d\n",(unsigned)kind,error);return error;}
 const char *stage="refresh";int failed_bank=-1;
 if(o->all_paused||!o->initialized||o->dispatching||o->selected_mask||sequence_stream_continuation_active(o))goto done;
 o->dispatching=1;
 o->dispatch_kind=kind;
 uint32_t now=sound_clock(o);o->sequence_now=now;
 error=ssx3_high_stream_refresh_all(o->high,o->actor);
 if(!error){
  stage="bank";
  for(unsigned i=0;i<BANKS;i++)if(o->banks[i].backing){
   error=sequence_bank_tick(o,i,now,kind);if(error){failed_bank=(int)i;break;}
  }
 }
 if(!error){stage="invalidate";error=ssx3_high_stream_invalidate(o->high,o->actor);}
 o->dispatching=0;
 if(error)fprintf(stderr,"sound sequence callback: kind=%u stage=%s bank=%d error=%d\n",(unsigned)kind,stage,failed_bank,error);
done: {int e=ssx3_native_audio_actor_unlock(o->actor);if(e&&!error)fprintf(stderr,"sound sequence callback: kind=%u actor unlock error=%d\n",(unsigned)kind,e);return error?error:e;}
}
static void sequence_audio_tick(void *context)
{
 struct ssx3_native_sound_sequence_owner *o=context;int error=sequence_periodic(o,0x42);
 if(error){int expected=0;atomic_compare_exchange_strong(&o->tick->error,&expected,error);}
}
static uint32_t sequence_process_tick(void *context,uint32_t argument,uint32_t lateness)
{
 (void)argument;(void)lateness;struct ssx3_native_sound_sequence_owner *o=context;
 int error=sequence_periodic(o,0x20);
 if(error){int expected=0;atomic_compare_exchange_strong(&ssx3_native_game_scheduler_callbacks(o->scheduler)->error,&expected,error);}
 return 0;
}
static int install_callbacks(struct ssx3_native_sound_sequence_owner *o)
{
 if(!o->audio_installed){int committed=0;
  int error=ssx3_audio_tick_register(o->tick,(struct ssx3_audio_tick_hook){sequence_audio_tick,o},&committed);
  if(committed)o->audio_installed=1;if(error)return error;if(!committed)return ENOTSUP;
 }
 if(!o->process_installed){struct ssx3_process_callbacks *callbacks=ssx3_native_game_scheduler_callbacks(o->scheduler);
  if(!ssx3_process_callbacks_register(callbacks,sequence_process_tick,o,5,100))return ENOSPC;
  o->process_installed=1;
 }
 return 0;
}
static int remove_callbacks_continue(struct ssx3_native_sound_sequence_owner *o,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};
 if(o->audio_installed){int committed=0;
  int e=ssx3_audio_tick_unregister(o->tick,(struct ssx3_audio_tick_hook){sequence_audio_tick,o},&committed);
  if(!committed)return e?e:EBUSY;o->audio_installed=0;out->cleanup_error=e;
 }
 if(o->process_installed){ssx3_process_callbacks_remove(ssx3_native_game_scheduler_callbacks(o->scheduler),sequence_process_tick,o);o->process_installed=0;}
 out->completed=1;return out->cleanup_error;
}
static int remove_callbacks(struct ssx3_native_sound_sequence_owner *o)
{struct ssx3_sound_cancel_outcome out={0};return remove_callbacks_continue(o,&out);}
static int8_t signed_byte(uint8_t bits){int8_t out;memcpy(&out,&bits,1);return out;}
void ssx3_music_player_initialize(struct ssx3_music_player *p,struct ssx3_high_stream_table *table,
 struct ssx3_audio_channel_actor *actor,int8_t factor)
{
 memset(p,0,sizeof *p);p->table=table;p->actor=actor;p->factor=factor;
 p->volume_target=127;p->sample_selector=-1;
 p->range_previous=-1;
 for(unsigned i=0;i<3;i++)p->transition[i].from=p->transition[i].delta=p->transition[i].target=-1;
}
int ssx3_native_sound_sequence_player_create(struct ssx3_native_sound_sequence_owner *o,
 struct ssx3_native_sequence_player **out,uint32_t mask,const char *path,int32_t priority,
 const struct ssx3_audio_event_request *event,size_t tracks,unsigned chunks,void *workspace,size_t bytes,
 int32_t *game_result,int *native_error)
{
 if(!o||!out||*out||!path||!workspace||!game_result||!native_error||!o->actor||!o->high||!o->tick){if(native_error)*native_error=EINVAL;return 0;}
 *native_error=0;*game_result=-18;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(o->scheduler))){*native_error=EPERM;return 0;}
 unsigned bit=0;while(bit<24&&!(mask&(UINT32_C(1)<<bit)))++bit;if(bit==24)return 1;
 uint32_t bank_mask=mask&UINT32_C(0xff000000);unsigned bank_index=0;
 while(bank_index<BANKS&&(!o->banks[bank_index].backing||o->banks[bank_index].mask!=bank_mask))++bank_index;
 if(bank_index==BANKS)return 1;
 void *remainder=NULL;size_t remain=0;
 int error=ssx3_music_player_workspace(workspace,bytes,tracks,&remainder,&remain);
 if(error){*native_error=error;return 0;}
 if(tracks>UINT8_MAX||tracks>(SIZE_MAX-0x70u)/12u){*native_error=EOVERFLOW;return 0;}
 size_t high_prefix=(0x70u+tracks*12u)&~(size_t)15u;
 if(high_prefix>SIZE_MAX-16u||remain<high_prefix+16u){*native_error=ENOSPC;return 0;}
 char label[12];error=ssx3_music_player_display_name(mask,path,label);if(error){*native_error=error;return 0;}
 error=ssx3_native_audio_actor_lock(o->actor);if(error){*native_error=error;return 0;}
 if(o->selected_mask||o->dispatching)goto done;
 struct sound_bank *bank=&o->banks[bank_index];
 if(bank->players[bit]){*game_result=-13;goto done;}
 struct ssx3_native_sequence_player *owner=calloc(1,sizeof *owner);
 if(!owner){*native_error=ENOMEM;goto done;}
 size_t path_size=strlen(path)+1;owner->path=malloc(path_size);
 if(!owner->path){free(owner);*native_error=ENOMEM;goto done;}
 memcpy(owner->path,path,path_size);
 if(tracks){owner->tracks=calloc(tracks,sizeof *owner->tracks);owner->history=calloc(tracks,sizeof *owner->history);
  if(!owner->tracks||!owner->history){free(owner->history);free(owner->tracks);free(owner->path);free(owner);*native_error=ENOMEM;goto done;}
  owner->history_count=tracks;for(size_t i=0;i<tracks;i++)owner->history[i].handle=-1;
 }
 owner->workspace=workspace;owner->workspace_bytes=bytes;owner->bank_index=bank_index;owner->player_index=bit;
 owner->stream.tracks=owner->tracks;owner->stream.track_capacity=tracks;owner->stream.published_slot=-1;owner->stream.retained_low_slot=-1;
 ssx3_music_player_initialize(&owner->player,o->high,o->actor,process_player_factor);
 owner->player.priority=(uint16_t)priority;owner->player.synchronized=priority<50;
 owner->player.sequence_bits=((uint32_t)(uint8_t)tracks&31u)<<14;
 if(!owner->player.synchronized)owner->player.sequence_bits|=UINT32_C(0x1f0);
 owner->player.live_handle=-1;
 owner->player.stream_handle=-1;
 *out=owner;owner->owner_slot=out;bank->players[bit]=&owner->player;owner->published=1;o->selected_mask=bank_mask;
 if(ssx3_native_sound_sequence_player_count(o,UINT32_C(0x0f000000))==1){
  error=ssx3_high_stream_tables_reset(o->high,o->manual);
  if(!error)error=install_callbacks(o);
  if(error){*native_error=error;o->selected_mask=0;goto done;}
 }
 int32_t result=-13;
 if(chunks)error=ssx3_high_stream_start_direct(o->high,&owner->stream,o->streams,label,event,tracks,chunks,remainder,remain,&result);
 else error=ssx3_high_stream_start_manual(o->high,&owner->stream,label,event,tracks,&result);
 owner->player.stream_handle=result;
 if(result<0){bank->players[bit]=NULL;owner->published=0;*game_result=result;}
 else *game_result=0;
 o->selected_mask=0;if(error)*native_error=error;
done: {int release=ssx3_native_audio_actor_unlock(o->actor);if(!*native_error)*native_error=release;}
 return *native_error==0;
}
/* 18BDF0 sorts the four live bank records by unsigned mask. Native event
 * arenas and player owners follow their actual bank when a record moves. */
static void sort_banks(struct ssx3_native_sound_sequence_owner *o)
{
 for(unsigned i=0;i<BANKS;i++)if(o->banks[i].backing)
  for(unsigned j=i+1;j<BANKS;j++)if(o->banks[j].backing&&o->banks[i].mask>o->banks[j].mask){
   struct ssx3_native_sound_event *seen[BANKS*QUEUE];size_t count=0;
   for(unsigned a=0;a<BANKS;a++)for(unsigned b=0;b<o->banks[a].queued;b++){
    struct ssx3_native_sound_event *event=o->banks[a].queue[b];size_t k=0;
    while(k<count&&seen[k]!=event)++k;if(k==count)seen[count++]=event;
   }
   struct sound_bank temporary=o->banks[i];o->banks[i]=o->banks[j];o->banks[j]=temporary;
   for(size_t k=0;k<count;k++){
    if(seen[k]->arena_owner==&o->banks[i])seen[k]->arena_owner=&o->banks[j];
    else if(seen[k]->arena_owner==&o->banks[j])seen[k]->arena_owner=&o->banks[i];
   }
   for(size_t k=0;k<o->banks[i].program_count;k++)o->banks[i].program_events[k].arena_owner=&o->banks[i];
   for(size_t k=0;k<o->banks[j].program_count;k++)o->banks[j].program_events[k].arena_owner=&o->banks[j];
   for(unsigned a=0;a<BANKS;a++)for(unsigned b=0;b<24;b++)if(o->banks[a].players[b]){
    struct ssx3_native_sequence_player *owner=(struct ssx3_native_sequence_player *)o->banks[a].players[b];owner->bank_index=a;
   }
  }
}
int ssx3_native_sound_sequence_player_close_continue(struct ssx3_native_sound_sequence_owner *o,
 struct ssx3_native_sequence_player **slot,struct ssx3_native_file_result *file,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!o||!slot||!*slot||!file||!o->actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(o->scheduler)))return EPERM;
 struct ssx3_native_sequence_player *owner=*slot;*out=owner->close_out;
 int error=ssx3_native_audio_actor_lock(o->actor);if(error)return error;
 int current_error=0;int *native_error=&current_error;
 int selection_acquired=0;unsigned child_pending=0;
 if(owner->pause_borrowers){*native_error=EBUSY;goto done;}
 if(o->dispatching||o->selected_mask){*native_error=EBUSY;goto done;}
 /* 18999D selects the global busy sentinel before 105A00; Source waits
  * during real stream retirement may dispatch callbacks on this same actor. */
 o->selected_mask=UINT32_MAX;selection_acquired=1;
 if(owner->published){
  if(owner->bank_index>=BANKS||owner->player_index>=24||o->banks[owner->bank_index].players[owner->player_index]!=&owner->player){*native_error=EINVAL;goto done;}
  o->banks[owner->bank_index].players[owner->player_index]=NULL;owner->published=0;
 }
 if(owner->stream.table){
  int32_t id=owner->stream.published_slot;
  if(owner->stream.manual){error=ssx3_high_stream_remove_manual(o->high,o->manual,id);if(error){*native_error=error;goto done;}}
  else {struct ssx3_sound_cancel_outcome child={0};error=ssx3_high_stream_remove_direct_continue(o->high,id,file,&child);
   if(child.operation_error&&!owner->close_out.operation_error)owner->close_out.operation_error=child.operation_error;
   if(child.cleanup_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=child.cleanup_error;
   if(!child.completed){child_pending=child.pending;*native_error=error?error:EBUSY;goto done;}
  }
 }
 if(owner->pending_event){struct ssx3_native_sound_event *event=owner->pending_event;
  owner->pending_event=NULL;owner->pending_command=NULL;--event->native_leases;free_unqueued(event);}
 if(owner->bank_index<BANKS){
  struct sound_bank *bank=&o->banks[owner->bank_index];int any=0;
  for(unsigned i=0;i<24;i++)if(bank->players[i]){any=1;break;}
  if(!any&&bank->backing){
   /* 189A57 clears the loaded-bank pointer; native decoded records can be
    * retired only after the actual event borrowers have stopped using them.
    * Its inactive queue is no longer visited; a later bank initialization
    * resets it without delivering queued-event completion callbacks. */
   for(unsigned a=0;a<BANKS;a++)for(unsigned b=0;b<o->banks[a].queued;b++)
    if(&o->banks[a]!=bank&&o->banks[a].queue[b]->arena_owner==bank){*native_error=EBUSY;goto done;}
   for(unsigned a=0;a<BANKS;a++)for(unsigned b=0;b<24;b++)if(o->banks[a].players[b]){
    struct ssx3_native_sequence_player *borrower=(struct ssx3_native_sequence_player *)o->banks[a].players[b];
    if(borrower->pending_event&&borrower->pending_event->arena_owner==bank){*native_error=EBUSY;goto done;}
   }
   for(size_t i=0;i<bank->program_count;i++){
    struct ssx3_native_sound_event *event=&bank->program_events[i];unsigned own_leases=0;
    for(unsigned j=0;j<bank->queued;j++)if(bank->queue[j]==event)++own_leases;
    if(event->native_leases!=own_leases){*native_error=EBUSY;goto done;}
   }
   while(bank->queued)retire_owned_event(bank,0);
   free_programs(bank);bank->mask=0;owner->bank_index=BANKS;sort_banks(o);
  }
  else owner->bank_index=BANKS;
 }
 if(!ssx3_native_sound_sequence_player_count(o,UINT32_C(0x0f000000))){
  struct ssx3_sound_cancel_outcome child={0};error=remove_callbacks_continue(o,&child);
  if(child.cleanup_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=child.cleanup_error;
  if(!child.completed){*native_error=error?error:EBUSY;goto done;}
 }
 if(owner->owner_slot&&*owner->owner_slot==owner)*owner->owner_slot=NULL;
 *out=owner->close_out;out->completed=1;
 free(owner->history);free(owner->tracks);free(owner->path);free(owner);*slot=NULL;
done: {if(selection_acquired){o->selected=NULL;o->selected_mask=0;}
 if(!out->completed)*out=owner->close_out;
 int release=ssx3_native_audio_actor_unlock(o->actor);
 if(release&&!out->cleanup_error)out->cleanup_error=release;
 if(!out->completed&&out->cleanup_error&&!owner->close_out.cleanup_error)owner->close_out.cleanup_error=out->cleanup_error;
 if(!*native_error)*native_error=release;
 if(!out->completed&&!out->operation_error&&!out->cleanup_error)out->pending=child_pending;}
 return out->completed?out->cleanup_error:current_error?current_error:EBUSY;
}
int ssx3_native_sound_sequence_player_close(struct ssx3_native_sound_sequence_owner *o,
 struct ssx3_native_sequence_player **slot,struct ssx3_native_file_result *file,int *native_error)
{
 if(!native_error)return 0;*native_error=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_native_sound_sequence_player_close_continue(o,slot,file,&out);
 *native_error=out.operation_error?out.operation_error:e;return *native_error==0;
}
/*18B9E0/189AC0/102DD0 select the first bit of the first matching bank,
 * even when that bit is vacant.189980's removal search is intentionally
 * different: it searches live matching player bits across banks. */
static struct ssx3_native_sequence_player *first_addressed_player(struct ssx3_native_sound_sequence_owner *o,uint32_t mask)
{
 for(unsigned i=0;i<BANKS;i++){
  struct sound_bank *bank=&o->banks[i];
  if(!bank->backing||!(bank->mask&mask&UINT32_C(0xf0000000))||
     !(bank->mask&mask&UINT32_C(0x0f000000)))continue;
  for(unsigned bit=0;bit<24;bit++)if(mask&(UINT32_C(1)<<bit))
   return (struct ssx3_native_sequence_player *)bank->players[bit];
 }
 return NULL;
}
int ssx3_native_sound_sequence_assign_manual(struct ssx3_native_sound_sequence_owner *o,uint32_t mask,
 int32_t key,int32_t bank,int32_t *result,int *completed,int *error)
{
 if(!o||!o->actor||!o->manual||!result||!completed||!error){if(error)*error=EINVAL;return 0;}
 *error=0;*result=-18;*completed=0;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(o->scheduler))){*error=EPERM;return 0;}
 *error=ssx3_native_audio_actor_lock(o->actor);if(*error)return 0;
 if(!o->initialized||o->selected_mask||o->dispatching){*completed=1;goto done;}
 o->selected_mask=UINT32_MAX;
 struct ssx3_native_sequence_player *player=first_addressed_player(o,mask);
 if(!player)*result=0;
 else {
  /* 18BA60's optional descriptor table is zeroed by this title's bank
   * construction, and the connected audio actors do not publish it.
   * The authenticated computed copies stop before that field; whole-bank
   * sorting only moves it. Thus this title path goes directly to 105770. */
  *result=ssx3_manual_stream_assign(o->manual,player->player.stream_handle,key,bank);
 }
 o->selected_mask=0;*completed=1;
done: {int release=ssx3_native_audio_actor_unlock(o->actor);if(!*error)*error=release;}
 return *error==0;
}
static int addressed_low_stream(struct ssx3_native_sound_sequence_owner *o,uint32_t mask,int32_t *low)
{
 *low=-1;
 struct ssx3_native_sequence_player *player=first_addressed_player(o,mask);if(!player)return 0;
 int32_t high=player->player.stream_handle;if(high<0)return 0;
 if((size_t)high>=sizeof o->high->slots/sizeof o->high->slots[0]||o->high->slots[high]!=&player->stream)return EFAULT;
 *low=player->stream.low_handle;return 0;
}
int ssx3_native_sound_sequence_primary_stream(struct ssx3_native_sound_sequence_owner *o,int32_t *low)
{
 if(!o||!o->actor||!o->streams||!o->high||!low)return EINVAL;
 int error=ssx3_native_audio_actor_lock(o->actor);if(error)return error;
 *low=-1;
 if(!o->initialized||o->selected_mask||o->dispatching)error=ENODATA;
 else error=addressed_low_stream(o,UINT32_C(0x11000001),low);
 if(!error&&*low<0)error=ENODATA;
 int unlock=ssx3_native_audio_actor_unlock(o->actor);return error?error:unlock;
}
int ssx3_native_sound_sequence_fade_primary_continue(struct ssx3_native_sound_sequence_owner *o,uint32_t mask,float seconds,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!o||!o->actor||!o->streams||!o->high)return EINVAL;
 int e=ssx3_native_audio_actor_lock(o->actor);if(e)return e;
 int32_t low=-1;e=addressed_low_stream(o,mask,&low);
 if(!e&&low>=0){
  uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(seconds,1000.0f));
  int32_t milliseconds;memcpy(&milliseconds,&bits,sizeof milliseconds);
  struct ssx3_audio_stream_mutation_result child=ssx3_audio_stream_ramp_volume(o->streams,low,milliseconds,0);
  e=child.native_error;out->completed=child.completed;
 }else if(!e)out->completed=1;
 out->operation_error=e;
 int unlock=ssx3_native_audio_actor_unlock(o->actor);out->cleanup_error=unlock;return e?e:unlock;
}
int ssx3_native_sound_sequence_fade_primary(struct ssx3_native_sound_sequence_owner *o,uint32_t mask,float seconds,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_native_sound_sequence_fade_primary_continue(o,mask,seconds,&out);*error=out.operation_error?out.operation_error:e;return *error==0;
}
int ssx3_native_sound_sequence_primary_elapsed(struct ssx3_native_sound_sequence_owner *o,int32_t *elapsed)
{
 if(!o||!o->actor||!o->streams||!o->high||!elapsed)return EINVAL;
 int error=ssx3_native_audio_actor_lock(o->actor);if(error)return error;
 int32_t low=-1;*elapsed=0;
 if(!o->initialized||o->selected_mask||o->dispatching)error=ENODATA;
 if(!error)error=addressed_low_stream(o,UINT32_C(0x11000001),&low);
 if(!error&&low>=0){
  struct ssx3_audio_stream_query_result stream=ssx3_audio_stream_query(o->streams,low);
  error=stream.native_error;
  if(!error&&stream.game_result>=0){
   int32_t handle;memcpy(&handle,&stream.first_track_handle,sizeof handle);
   struct ssx3_audio_track_query_result track=ssx3_audio_stream_track_query(o->streams,handle);
   error=track.native_error;
   if(!error&&track.game_result>=0&&track.state==2)*elapsed=track.elapsed_ms;
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(o->actor);return error?error:unlock;
}
int ssx3_native_sound_sequence_primary_sample(struct ssx3_native_sound_sequence_owner *o,int32_t *sample)
{
 if(!o||!o->actor||!o->high||!sample)return EINVAL;
 int error=ssx3_native_audio_actor_lock(o->actor);if(error)return error;
 /* The Source failed-entry branch leaves this output unwritten. */
 if(!o->initialized||o->selected_mask||o->dispatching)error=ENODATA;
 else {
  *sample=-1;
  struct ssx3_native_sequence_player *p=first_addressed_player(o,UINT32_C(0x11000001));
  if(p){
   int32_t high=p->player.stream_handle;
   if(high>=0){
    if((size_t)high>=sizeof o->high->slots/sizeof o->high->slots[0]||o->high->slots[high]!=&p->stream)error=EFAULT;
    else {
     struct ssx3_high_stream *s=&p->stream;
     if(s->flag_one)error=ssx3_high_stream_refresh_all(o->high,o->actor);
     if(!error&&(s->finished?s->finished:s->status)>=0)*sample=p->player.sample_selector;
    }
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(o->actor);return error?error:unlock;
}
/* 18A810 selects matching banks and writes all 24 live players, regardless
 * of the mask's low bits. The actor protects each selection and its writes. */
int ssx3_native_sound_sequence_range_parameter(struct ssx3_native_sound_sequence_owner *o,
 uint32_t mask,uint8_t value,int *error)
{
 if(!o||!o->actor||!error){if(error)*error=EINVAL;return 0;}
 *error=0;if(value>127)return 1;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(o->scheduler))){*error=EPERM;return 0;}
 *error=ssx3_native_audio_actor_lock(o->actor);if(*error)return 0;
 if(o->initialized&&!o->selected_mask&&!o->dispatching){
  o->selected_mask=UINT32_MAX;
  for(unsigned i=0;i<BANKS;i++){
   struct sound_bank *b=&o->banks[i];uint32_t selected=b->mask&mask;
   if(!b->backing||!(selected&UINT32_C(0xf0000000))||!(selected&UINT32_C(0x0f000000)))continue;
   o->selected=b;o->selected_mask=b->mask;
   for(unsigned j=0;j<24;j++)if(b->players[j]){
    struct ssx3_music_player *player=b->players[j];
    player->range_parameter_previous=player->range_parameter;player->range_parameter=value;
   }
  }
  o->selected=NULL;o->selected_mask=0;
 }
 int unlock=ssx3_native_audio_actor_unlock(o->actor);if(!*error)*error=unlock;return *error==0;
}
/*103870 updates its cached value only when the real primary low stream
 * exists. A native lower failure retains that already committed source store. */
int ssx3_native_sound_sequence_primary_filter(struct ssx3_native_sound_sequence_owner *o,
 int32_t cutoff,int32_t *cached,int *error)
{
 if(!o||!o->actor||!o->streams||!o->high||!cached||!error){if(error)*error=EINVAL;return 0;}
 *error=0;if(cutoff<0)cutoff=0;else if(cutoff>=65535)cutoff=65535;
 if(*cached==cutoff)return 1;
 *error=ssx3_native_audio_actor_lock(o->actor);if(*error)return 0;
 int32_t low=-1;*error=addressed_low_stream(o,UINT32_C(0x11000001),&low);
 if(!*error&&low>=0){
  *cached=cutoff;
  struct ssx3_audio_stream_mutation_result result=ssx3_audio_stream_set_filter(o->streams,low,cutoff);
  *error=result.native_error;
 }
 int unlock=ssx3_native_audio_actor_unlock(o->actor);if(!*error)*error=unlock;return *error==0;
}
/*103A6C: comparison/conversion occurs only after the actual signed stream
 * lookup succeeds. Unordered values select127 as the original branches do. */
int ssx3_native_sound_sequence_primary_volume(struct ssx3_native_sound_sequence_owner *o,
 float volume,int *error)
{
 if(!o||!o->actor||!o->streams||!o->high||!error){if(error)*error=EINVAL;return 0;}
 *error=ssx3_native_audio_actor_lock(o->actor);if(*error)return 0;
 int32_t low=-1;*error=addressed_low_stream(o,UINT32_C(0x11000001),&low);
 if(!*error&&low>=0){
  if(ssx3_native_original_compare_f32(volume,127.0f)!=SSX3_NUM_LESS)volume=127.0f;
  else if(ssx3_native_original_compare_f32(0.0f,volume)==SSX3_NUM_GREATER)volume=0.0f;
  uint8_t raw=(uint8_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(volume));
  int8_t value;memcpy(&value,&raw,sizeof value);
  struct ssx3_audio_stream_mutation_result result=ssx3_audio_stream_set_volume(o->streams,low,value);
  *error=result.native_error;
 }
 int unlock=ssx3_native_audio_actor_unlock(o->actor);if(!*error)*error=unlock;return *error==0;
}
/*1037F0/103830 use the primary stream's live low handle directly. This
 * bypasses106310's saved high-stream factor, exactly as the Source caller. */
int ssx3_native_sound_sequence_primary_pause(struct ssx3_native_sound_sequence_owner *o,
 int pause,int *completed,int *error)
{
 if(!o||!o->actor||!o->streams||!o->high||!completed||!error){if(error)*error=EINVAL;return 0;}
 *completed=0;*error=ssx3_native_audio_actor_lock(o->actor);if(*error)return 0;
 int32_t low=-1;*error=addressed_low_stream(o,UINT32_C(0x11000001),&low);
 if(!*error&&low>=0){
  struct ssx3_audio_stream_mutation_result result=ssx3_audio_stream_set_factor(o->streams,low,pause?0:4096);
  *error=result.native_error;*completed=result.completed;
 }else if(!*error)*completed=1;
 int unlock=ssx3_native_audio_actor_unlock(o->actor);if(!*error)*error=unlock;return *error==0;
}
/*18AA10 owns the selection while traversing each live matching player.
 * The real high-stream operation precedes the player's paused-byte store. */
static int apply_player_factor(struct ssx3_music_player *p,int8_t factor)
{
 p->factor=factor;
 if(p->transition[0].target>=0)return 0;
 if(!p->table||!p->actor||p->stream_handle<0||p->stream_handle>=24||!p->table->slots[p->stream_handle])return EINVAL;
 int32_t volume=(int32_t)p->volume_target*(int32_t)p->factor/100,ignored;
 return ssx3_high_stream_set_volume(p->table->slots[p->stream_handle],p->actor,volume,&ignored);
}
/*18B670: signed low-byte clamp, optional process default publication, then
 * real18B000 effects on every matching live player, in physical order. */
int ssx3_native_sound_sequence_set_factor(struct ssx3_native_sound_sequence_owner *o,
 uint32_t mask,int8_t factor,int *error)
{
 if(!o||!o->actor||!error){if(error)*error=EINVAL;return 0;}
 *error=0;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(o->scheduler))){*error=EPERM;return 0;}
 *error=ssx3_native_audio_actor_lock(o->actor);if(*error)return 0;
 if(o->initialized&&!o->selected_mask){
  o->selected_mask=UINT32_MAX;
  if(factor>100)factor=100;else if(factor<0)factor=0;
  if(mask==UINT32_MAX)process_player_factor=factor;
  for(unsigned i=0;i<BANKS&&!*error;i++){
   struct sound_bank *bank=&o->banks[i];uint32_t selected=bank->mask&mask;
   if(!bank->backing||!(selected&UINT32_C(0xf0000000))||!(selected&UINT32_C(0x0f000000)))continue;
   o->selected=bank;o->selected_mask=bank->mask;
   for(unsigned bit=0;bit<24&&!*error;bit++)if((mask&(UINT32_C(1)<<bit))&&bank->players[bit])
    *error=apply_player_factor(bank->players[bit],factor);
  }
  o->selected=NULL;o->selected_mask=0;
 }
 int unlock=ssx3_native_audio_actor_unlock(o->actor);if(!*error)*error=unlock;return *error==0;
}
static int pause_mask_release(struct ssx3_native_sound_sequence_owner *o)
{
 int first=o->pause_mask.error;
 for(unsigned i=0;i<o->pause_mask.count;i++)--o->pause_mask.targets[i].player->pause_borrowers;
 memset(&o->pause_mask,0,sizeof o->pause_mask);return first;
}
int ssx3_native_sound_sequence_pause_mask_attempt(struct ssx3_native_sound_sequence_owner *o,
 const void *caller,uint32_t mask,uint8_t pause,int *completed,int *error)
{
 if(!o||!caller||!o->actor||!o->high||!completed||!error){if(error)*error=EINVAL;return 0;}
 *error=0;*completed=0;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(o->scheduler))){*error=EPERM;return 0;}
 *error=ssx3_native_audio_actor_lock(o->actor);if(*error)return 0;
 int selected=0;
 if(o->pause_mask.active){
  if(o->pause_mask.caller!=caller||o->pause_mask.cancel||o->pause_mask.mask!=mask||o->pause_mask.requested!=pause){*error=EBUSY;goto out;}
  if(o->selected_mask){*error=o->pause_mask.error?o->pause_mask.error:EBUSY;goto out;}
 }else {
  if(!o->initialized||o->selected_mask){*completed=1;goto out;}
  o->pause_mask.active=1;o->pause_mask.caller=caller;o->pause_mask.mask=mask;o->pause_mask.requested=pause;o->pause_mask.all_paused=o->all_paused;
  for(unsigned i=0;i<BANKS;i++){
   struct sound_bank *bank=&o->banks[i];uint32_t match=bank->mask&mask;
   if(!bank->backing||!(match&UINT32_C(0xf0000000))||!(match&UINT32_C(0x0f000000)))continue;
   for(unsigned bit=0;bit<24;bit++)if((mask&(UINT32_C(1)<<bit))&&bank->players[bit]){
    struct ssx3_native_sequence_player *player=(struct ssx3_native_sequence_player *)bank->players[bit];
    unsigned n=o->pause_mask.count++;
    o->pause_mask.targets[n].player=player;o->pause_mask.targets[n].saved_factor=player->stream.saved_factor;
    o->pause_mask.targets[n].pitch=player->stream.event.layer.pitch_scale;o->pause_mask.targets[n].paused=player->player.paused;
    ++player->pause_borrowers;
   }
  }
  if(mask==UINT32_MAX)o->all_paused=pause;
 }
 o->selected_mask=UINT32_MAX;selected=1;
 while(o->pause_mask.cursor<o->pause_mask.count){
  unsigned n=o->pause_mask.cursor;struct ssx3_native_sequence_player *player=o->pause_mask.targets[n].player;
  o->selected=&o->banks[player->bank_index];o->selected_mask=o->selected->mask;o->pause_mask.targets[n].started=1;
  int done=0,e=ssx3_high_stream_pause_attempt(&player->stream,o->actor,pause,&done);
  if(done){player->player.paused=pause;++o->pause_mask.cursor;}
  if(e||!done){if(e&&(done||(e!=EBUSY&&e!=EAGAIN))&&!o->pause_mask.error)o->pause_mask.error=e;
   *error=o->pause_mask.error?o->pause_mask.error:e?e:EBUSY;break;}
 }
 if(o->pause_mask.cursor==o->pause_mask.count){int first=pause_mask_release(o);*completed=1;if(first)*error=first;}
out:
 if(selected){o->selected=NULL;o->selected_mask=0;}
 {int unlock=ssx3_native_audio_actor_unlock(o->actor);if(!*error)*error=unlock;
  if(unlock&&o->pause_mask.active&&o->pause_mask.caller==caller&&!o->pause_mask.error)o->pause_mask.error=unlock;}
 return *error==0;
}
int ssx3_native_sound_sequence_pause_mask_attempt_continue(struct ssx3_native_sound_sequence_owner *o,const void *caller,
 uint32_t mask,uint8_t pause,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};int completed=0,native=0;
 int ok=ssx3_native_sound_sequence_pause_mask_attempt(o,caller,mask,pause,&completed,&native);out->completed=(unsigned)completed;
 if(completed)out->operation_error=ok?0:native?native:EIO;
 else if(o&&o->pause_mask.active&&o->pause_mask.caller==caller&&!o->pause_mask.cancel)out->operation_error=o->pause_mask.error;
 return ok?completed?0:EBUSY:native?native:EIO;
}
int ssx3_native_sound_sequence_pause_mask_pending(struct ssx3_native_sound_sequence_owner *o,const void *caller,int *pending)
{
 if(!o||!caller||!pending||!o->actor)return EINVAL;*pending=0;
 int e=ssx3_native_audio_actor_lock(o->actor);if(e)return e;
 *pending=o->pause_mask.active&&o->pause_mask.caller==caller&&!o->pause_mask.cancel&&!o->pause_mask.error;
 int unlock=ssx3_native_audio_actor_unlock(o->actor);return unlock;
}
int ssx3_native_sound_sequence_pause_mask_cancel_continue(struct ssx3_native_sound_sequence_owner *o,const void *caller,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!o||!caller||!o->actor||!o->high)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(o->scheduler)))return EPERM;
 if(o->pause_mask.active&&o->pause_mask.caller==caller){
  if(o->pause_mask.cancel)*out=o->pause_mask.cancel_out;else out->operation_error=o->pause_mask.error;
 }
 int error=ssx3_native_audio_actor_lock(o->actor);if(error)return error;
 int selected=0;
 if(!o->pause_mask.active||o->pause_mask.caller!=caller){out->completed=1;goto done;}
 if(o->pause_mask.cancel)*out=o->pause_mask.cancel_out;else out->operation_error=o->pause_mask.error;
 if(o->selected_mask){error=EBUSY;goto done;}
 if(!o->pause_mask.cancel){
  o->pause_mask.cancel=1;o->pause_mask.cancel_out.operation_error=o->pause_mask.error;o->pause_mask.error=0;
  o->pause_mask.cursor=o->pause_mask.count;
 }
 o->selected_mask=UINT32_MAX;selected=1;
 while(o->pause_mask.cursor){unsigned n=o->pause_mask.cursor-1;
  if(!o->pause_mask.targets[n].started){--o->pause_mask.cursor;continue;}
  struct ssx3_native_sequence_player *player=o->pause_mask.targets[n].player;
  o->selected=&o->banks[player->bank_index];o->selected_mask=o->selected->mask;
  uint32_t saved=player->stream.saved_factor;
  if(!o->pause_mask.targets[n].paused)player->stream.saved_factor=o->pause_mask.targets[n].pitch;
  int completed=0;error=ssx3_high_stream_pause_attempt(&player->stream,o->actor,o->pause_mask.targets[n].paused,&completed);
  if(completed){
   player->player.paused=o->pause_mask.targets[n].paused;player->stream.saved_factor=o->pause_mask.targets[n].saved_factor;
   player->stream.event.layer.pitch_scale=o->pause_mask.targets[n].pitch;o->pause_mask.targets[n].started=0;--o->pause_mask.cursor;
   if(error&&!o->pause_mask.cancel_out.cleanup_error)o->pause_mask.cancel_out.cleanup_error=error;
  }else{player->stream.saved_factor=saved;break;}
 }
 *out=o->pause_mask.cancel_out;
 if(!o->pause_mask.cursor){
  if(o->pause_mask.mask==UINT32_MAX)o->all_paused=o->pause_mask.all_paused;
  (void)pause_mask_release(o);out->completed=1;
 }
done:
 if(selected){o->selected=NULL;o->selected_mask=0;}
 {int unlock=ssx3_native_audio_actor_unlock(o->actor);
  if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;
  if(unlock&&!out->completed&&o->pause_mask.active&&o->pause_mask.caller==caller&&o->pause_mask.cancel&&!o->pause_mask.cancel_out.cleanup_error)o->pause_mask.cancel_out.cleanup_error=unlock;
  if(!error)error=unlock;
 }
 return out->completed?out->cleanup_error:error?error:EBUSY;
}
int ssx3_native_sound_sequence_pause_mask_cancel(struct ssx3_native_sound_sequence_owner *o,const void *caller,int *completed,int *error)
{
 if(!completed||!error){if(error)*error=EINVAL;return 0;}*completed=0;*error=0;
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_sound_sequence_pause_mask_cancel_continue(o,caller,&out);
 *completed=(int)out.completed;*error=out.operation_error?out.operation_error:e;return *error==0;
}
int ssx3_native_sound_sequence_remove_mask_continue(struct ssx3_native_sound_sequence_owner *o,uint32_t mask,
 struct ssx3_native_sequence_player **retained,struct ssx3_native_file_result *file,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!o||!retained||!file||!o->actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(o->scheduler)))return EPERM;
 int e=ssx3_native_audio_actor_lock(o->actor);if(e)return e;
 if(!*retained){
  for(unsigned i=0;i<BANKS&&!*retained;i++){
   struct sound_bank *bank=&o->banks[i];uint32_t selected=bank->mask&mask;
   if(!bank->backing||!(selected&UINT32_C(0xf0000000))||!(selected&UINT32_C(0x0f000000)))continue;
   for(unsigned j=0;j<24;j++)if((mask&(UINT32_C(1)<<j))&&bank->players[j]){*retained=(struct ssx3_native_sequence_player *)bank->players[j];break;}
  }
 }
 if(*retained)e=ssx3_native_sound_sequence_player_close_continue(o,retained,file,out);else out->completed=1;
 int unlock=ssx3_native_audio_actor_unlock(o->actor);
 if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;
 if(out->operation_error||out->cleanup_error)out->pending=0;
 if(!out->completed&&*retained&&out->cleanup_error&&!(*retained)->close_out.cleanup_error)(*retained)->close_out.cleanup_error=out->cleanup_error;
 return out->completed?out->cleanup_error:e?e:unlock?unlock:EBUSY;
}
int ssx3_native_sound_sequence_remove_mask(struct ssx3_native_sound_sequence_owner *o,uint32_t mask,
 struct ssx3_native_sequence_player **retained,struct ssx3_native_file_result *file,int *completed,int *error)
{
 if(!completed||!error){if(error)*error=EINVAL;return 0;}*completed=0;*error=0;
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_sound_sequence_remove_mask_continue(o,mask,retained,file,&out);
 *completed=(int)out.completed;*error=out.operation_error?out.operation_error:e;return *error==0;
}
int ssx3_native_sound_sequence_launch_file(struct ssx3_native_sound_sequence_owner *o,
 struct ssx3_native_sequence_player *owner,int32_t sample,int32_t *game_result,int *native_error)
{
 if(!o||!owner||!game_result||!native_error||!o->actor){if(native_error)*native_error=EINVAL;return 0;}
 *native_error=0;*game_result=-1;
 if(!owner->published||owner->bank_index>=BANKS||owner->player_index>=24){*native_error=EINVAL;return 0;}
 struct sound_bank *bank=&o->banks[owner->bank_index];struct ssx3_music_player *p=&owner->player;
 if(bank->players[owner->player_index]!=p){*native_error=EINVAL;return 0;}
 if(owner->queued_committed){
  if(owner->queued_advance){
   if(owner->queued_step<(int)owner->queued_limit&&owner->queued_repeat)
    p->sequence_bits=(p->sequence_bits&~UINT32_C(0x1f0))|(((uint32_t)(owner->queued_step+1)&31u)<<4);
   else p->sequence_bits&=UINT32_C(0xfffffe0f);
  }
  struct sound_player_history *h=&owner->history[owner->queued_index];
  h->handle=p->live_handle;h->sample=owner->queued_sample;h->length=(int32_t)owner->queued_history_length;h->step=owner->queued_step;
  unsigned index=owner->queued_index+1;if(index>=owner->queued_count)index=0;
  p->sequence_bits=(p->sequence_bits&~UINT32_C(0xf80000))|(index<<19);
  owner->queued_committed=0;*game_result=p->live_handle;return 1;
 }
 if(sample<0){
  p->live_handle=-1;p->sample_selector=-1;p->current_sample=NULL;
  p->sequence_bits&=UINT32_C(0xfffffe0f);*game_result=0;return 1;
 }
 if((size_t)sample>=bank->sample_count){*native_error=EINVAL;return 0;}
 struct ssx3_native_sequence_sample *record=&bank->samples[sample];
 if(record->marker<=0){*native_error=ENOTSUP;return 0;}
 size_t extent=(size_t)(record->marker-1),selected=record->selected_sample;
 unsigned count=(p->sequence_bits>>14)&31u,index=(p->sequence_bits>>19)&31u;
 if(extent>=bank->extent_count||selected>=bank->sample_count||!count||count>owner->history_count||
    index>=owner->history_count){*native_error=EINVAL;return 0;}
 struct ssx3_high_stream *stream=&owner->stream;
 if(stream->table!=o->high||(!stream->manual&&!stream->registry)||!owner->path){*native_error=EINVAL;return 0;}
 struct ssx3_music_player *dominant=bank->dominant_index>=0&&bank->dominant_index<24?
  bank->players[bank->dominant_index]:NULL;
 const struct ssx3_native_sequence_sample *selected_record=&bank->samples[selected];
 int step=(int)((p->sequence_bits>>4)&31u);if(step&16)step-=32;
 int original_step=0,prebuffer=0;
 unsigned mode=(selected_record->control>>8)&3u;int new_step=0;
 struct sound_timing timing={0};
 if(stream->flag_one){*native_error=ssx3_high_stream_refresh_all(o->high,o->actor);if(*native_error)return 0;}
 int32_t active=0;
 for(unsigned i=0;i<count;i++)if(stream->tracks[i].handle>=0&&stream->tracks[i].progress>=0){
  uint32_t sum=(uint32_t)active+(uint32_t)stream->tracks[i].progress;memcpy(&active,&sum,sizeof active);
 }
 if(p->synchronized){
  if(step<=0&&dominant&&dominant->current_sample){
   *native_error=dominant_timing(o,bank,dominant,&timing);
   if(*native_error)return 0;
   if(mode==1){unsigned divisor=timing.mode&15u;if(!divisor){*native_error=EDOM;return 0;}
    step=(int)(((uint32_t)timing.beat+1u)%divisor)+1;}
   else if(mode==2){if(!timing.period){*native_error=EDOM;return 0;}
    step=(int)(((record->shape>>24)&15u)*((record->shape>>20)&15u)-timing.position/timing.period+1u);}
   else if(mode==3)step=1;
   else step=0;
   new_step=1;
  }else if(step<=0){step=mode?0:1;new_step=1;
  }
  if(new_step){step=(int)((unsigned)step&31u);if(step&16)step-=32;original_step=step;}
  if(step<=0){step=1;p->sequence_bits=(p->sequence_bits&~UINT32_C(0x1f0))|UINT32_C(0x10);}
  else p->sequence_bits=(p->sequence_bits&~UINT32_C(0x1f0))|(((uint32_t)step&31u)<<4);
 }else{
  if(active<=0){if(!p->last_start)p->last_start=o->sequence_now;prebuffer=-1;}
  p->sequence_bits|=UINT32_C(0x1f0);step=-1;
 }
 double product=ssx3_native_pc24_mul_registers((double)p->factor,(double)p->volume_target);
 product=ssx3_native_pc24_mul_registers(product,0.01);
 uint32_t volume_bits=ssx3_native_pc24_integer_low_word(product);int32_t volume;memcpy(&volume,&volume_bits,sizeof volume);
 if(volume<0)volume=stream->volume;
 p->current_sample=&bank->samples[selected];
 p->track_length=bank->extents[extent].length;p->track_interval=p->track_length;
 int perform_queue=1;
 if(p->synchronized&&dominant&&dominant!=p&&mode){
  unsigned subdivision=(record->shape>>20)&15u,groups=(record->shape>>24)&15u;
  if(subdivision)p->track_interval/=subdivision;
  if(groups){unsigned divisor=groups*subdivision;if(!divisor){*native_error=EDOM;return 0;}p->track_length/=divisor;}
  if(new_step){
   if(mode==1||mode==3){
    p->track_deadline=0;p->wait_until=((o->sequence_now+timing.remaining_period)/10u)*10u;
    *game_result=-9999;return 1;
   }
   if(mode==2){
    uint32_t delay=timing.remaining_period;
    if(original_step<0)delay-=(uint32_t)original_step*timing.period;
    p->track_deadline=o->sequence_now+delay;
   }
  }else{
   int had_wait=p->wait_until!=0;
   if(had_wait&&p->wait_until>=o->sequence_now+5u){*game_result=-9999;return 1;}
   p->wait_until=0;
   *native_error=dominant_timing(o,bank,dominant,&timing);if(*native_error)return 0;
   if(timing.beat<0){timing.remaining_period=UINT32_MAX;timing.period=0;}
   int32_t remainder;memcpy(&remainder,&timing.remaining_period,sizeof remainder);
   uint32_t half_source=had_wait?timing.period:p->track_length;
   int32_t interval;memcpy(&interval,&half_source,sizeof interval);
   int32_t half=interval/2;
   if(remainder<=half)remainder=(int32_t)((uint32_t)remainder+timing.period);
   p->track_deadline=o->sequence_now+(uint32_t)remainder;
  }
  if(o->sequence_now-o->last_synchronized_start<(p->track_length>>1))perform_queue=0;
 }else if(p->synchronized)p->track_deadline=0;
 int8_t source_volume=signed_byte((uint8_t)volume);
 if(perform_queue&&source_volume>=0){
  stream->event.layer.volume=source_volume;
  int32_t ignored;*native_error=ssx3_high_stream_set_volume(stream,o->actor,source_volume,&ignored);
  if(*native_error)return 0;
 }
 uint32_t offset_bits=bank->extents[extent].offset<<7;int32_t offset;memcpy(&offset,&offset_bits,sizeof offset);
 if(perform_queue){
  if(stream->manual)
   *native_error=ssx3_high_stream_queue_manual(stream,o->manual,o->streams->device,o->scheduler,o->frequency,
    bank->extents[extent].offset,step,(int32_t)p->track_length,game_result);
  else if(stream->memory&&(uint32_t)offset<stream->memory_size)
   *native_error=ssx3_high_stream_queue_memory(stream,(uint32_t)offset,prebuffer,(int32_t)p->track_length,0,game_result);
  else *native_error=ssx3_high_stream_queue_file(stream,owner->path,offset,prebuffer,(int32_t)p->track_length,0,game_result);
  p->live_handle=*game_result;
  if(p->synchronized&&dominant&&dominant!=p&&mode){
   if(!*native_error||*game_result>=0)o->last_synchronized_start=o->sequence_now;
   if(!*native_error){
    unsigned limit=((record->shape>>24)&15u)*((record->shape>>20)&15u);
    if(step<(int)limit&&(record->auxiliary&2u))
     p->sequence_bits=(p->sequence_bits&~UINT32_C(0x1f0))|(((uint32_t)(step+1)&31u)<<4);
    else p->sequence_bits&=UINT32_C(0xfffffe0f);
   }
  }
 }else *game_result=p->live_handle;
 /* 18D851 clears +4C only on the synchronized path. The unsynchronized
  * 18D918 queue keeps its start time for 18BE80 to release prebuffer. */
 if(p->synchronized)p->last_start=0;
 if(*native_error){
  if(*game_result>=0){owner->queued_committed=1;owner->queued_sample=sample;owner->queued_step=step;
   owner->queued_index=index;owner->queued_count=count;
   owner->queued_history_length=bank->extents[extent].length;
   owner->queued_advance=p->synchronized&&dominant&&dominant!=p&&mode;
   owner->queued_limit=((record->shape>>24)&15u)*((record->shape>>20)&15u);
   owner->queued_repeat=(record->auxiliary&2u)!=0;}
  return 0;
 }
 if(*game_result>=0&&count){
  struct sound_player_history *h=&owner->history[index];h->handle=*game_result;h->sample=sample;
  h->length=(int32_t)bank->extents[extent].length;h->step=step;
  index++;if(index>=count)index=0;
  p->sequence_bits=(p->sequence_bits&~UINT32_C(0xf80000))|(index<<19);
 }
 return 1;
}
/* 18D3C0 creates the actual deferred launch in the selected bank. */
static int redirect_sample(struct ssx3_native_sound_sequence_owner *o,struct sound_bank *bank,
 int32_t sample,const struct ssx3_native_sequence_sample *record)
{
 if(record->stream_index>=24||!bank->players[record->stream_index])return 0;
 uint32_t targets=UINT32_C(0x11000000)|(UINT32_C(1)<<record->stream_index);
 struct ssx3_native_sound_command commands[2]={{0}};unsigned count=0;uint32_t argument=0;
 if(bank->dominant_index>=0&&bank->dominant_index<24&&bank->players[bank->dominant_index]){
  struct sound_timing timing;int e=dominant_timing(o,bank,bank->players[bank->dominant_index],&timing);
  if(e)return e;
  argument=timing.position-10u;
  commands[count++]=(struct ssx3_native_sound_command){.targets=targets,.operation=UINT32_C(0x200),
   .argument=argument};
 }
 commands[count++]=(struct ssx3_native_sound_command){.targets=targets,
  .operation=UINT32_C(0x400)|((record->descriptor>>21)&63u),
  .argument=(argument&UINT32_C(0xff000000))|UINT32_C(0xff0000)|((uint32_t)sample&UINT32_C(0xffff))};
 struct ssx3_native_sound_program program={.metadata=count<<16,.command_count=count,.commands=commands};
 int error=0;struct ssx3_native_sound_event *event=copy_program(bank,&program,&error);
 if(!event)return error?error:ENOSPC;
 event->generated_program=program;event->generated_program.commands=event->commands;
 event->program=&event->generated_program;
 (void)queue_event(o,targets,event);free_unqueued(event);return 0;
}
/* 18DC60 snapshots the player and the selected queue before advancing. */
static int advance_player_sample(struct ssx3_native_sound_sequence_owner *o,struct sound_bank *bank,
 struct ssx3_native_sequence_player *owner)
{
 struct ssx3_music_player *p=&owner->player,snapshot=*p;unsigned queued=bank->queued;
 if(p->sample_selector<0||(size_t)p->sample_selector>=bank->sample_count)return EINVAL;
 struct ssx3_native_sequence_sample *current=&bank->samples[p->sample_selector];
 int step=(int)((p->sequence_bits>>4)&31u);if(step&16)step-=32;
 int next_step=p->synchronized?1:-1;int32_t selected;int error;
 unsigned limit=((current->shape>>24)&15u)*((current->shape>>20)&15u);
 if(step>0&&(current->auxiliary&2u)&&(unsigned)step<=limit){selected=p->sample_selector;next_step=step;}
 else{error=next_sample(bank,p->sample_selector,p->range_parameter,&selected);if(error)return error;}
 if(selected>=0){error=resolve_sample(o,bank,p->sample_selector,selected,p->range_parameter,&selected);if(error)return error;}
 const struct ssx3_native_sequence_sample *record;
 if(selected==-1){if(!bank->sentinel_valid)return EINVAL;record=&bank->sentinel;}
 else{if(selected<0||(size_t)selected>=bank->sample_count)return EINVAL;record=&bank->samples[selected];}
 if(record->stream_index>=24)return EINVAL;
 p->sequence_bits=(p->sequence_bits&~UINT32_C(0x1f0))|(((uint32_t)next_step&31u)<<4);
 if(bank->players[record->stream_index]&&bank->players[record->stream_index]!=p){
  p->sample_selector=-1;return redirect_sample(o,bank,selected,record);
 }
 p->sample_selector=(int16_t)selected;int32_t result=-8;
 if(!ssx3_native_sound_sequence_launch_file(o,owner,selected,&result,&error))return error?error:EIO;
 if(result<0&&result!=-9999){
  while(bank->queued>queued)retire_owned_event(bank,bank->queued-1);
  *p=snapshot;
 }
 return 0;
}
/* 18C600/633/666 -> 18B0A0/D0/100. Actual high-stream state is read at
 * the original getter; only 106140 triggers the shared refresh. */
static int begin_transition(struct sound_bank *bank,struct ssx3_music_player *p,
 unsigned which,uint32_t argument,uint32_t now)
{
 unsigned raw=(argument>>8)&127u;
 int32_t delta=raw&64u?(int32_t)raw-128:(int32_t)raw;
 bank->transition_time[which]=argument>>16;bank->transition_delta[which]=delta;
 if(!p->table||!p->actor||p->stream_handle<0||p->stream_handle>=24)return EINVAL;
 struct ssx3_high_stream *stream=p->table->slots[p->stream_handle];
 if(!stream)return EINVAL;
 p->transition[which].start=now;
 p->transition[which].delta=signed_byte((uint8_t)delta);
 if(which==0&&stream->flag_one){
  int error=ssx3_high_stream_refresh_all(p->table,p->actor);if(error)return error;
  stream=p->table->slots[p->stream_handle];if(!stream)return EINVAL;
 }
 int32_t current=which==0?stream->voice_priority:which==1?stream->elapsed:stream->volume;
 p->transition[which].from=signed_byte((uint8_t)current);
 p->transition[which].target=signed_byte((uint8_t)argument);
 if(which==0)p->volume_target=p->transition[which].target;
 return 0;
}
/* 18C200 derives actual playback state from the live wait and stream timing. */
static int player_playback_state(struct ssx3_native_sound_sequence_owner *o,struct sound_bank *bank,
 struct ssx3_music_player *p,int32_t *state)
{
 *state=2;
 if(p->last_start){*state=o->sequence_now<p->last_start?3:4;return 0;}
 if(p->sample_selector<0)return 0;
 struct sound_timing timing;int error=dominant_timing(o,bank,p,&timing);if(error)return error;
 *state=7;
 if(timing.beat>=0&&timing.position<=p->priority+bank->process_interval)*state=5;
 return 0;
}
static int compare_signed(int32_t actual,int32_t wanted,unsigned comparison)
{
 switch(comparison){case 0:return 1;case 1:return actual==wanted;case 2:return actual!=wanted;
 case 3:return actual>wanted;case 4:return actual<wanted;case 5:return actual>=wanted;
 case 6:return actual<=wanted;default:return 0;}
}
static int compare_unsigned(uint32_t actual,uint32_t wanted,unsigned comparison)
{
 switch(comparison){case 0:return 1;case 1:return actual==wanted;case 2:return actual!=wanted;
 case 3:return actual>wanted;case 4:return actual<wanted;case 5:return actual>=wanted;
 case 6:return actual<=wanted;default:return 0;}
}
/* The original branch directives mutate subsequent commands in this same
 * owned program. The metadata count includes the final command. */
static void skip_ordinary_commands(struct ssx3_native_sound_event *event,size_t index,size_t count)
{
 for(size_t i=index+1;i<count;i++){
  struct ssx3_native_sound_command *next=&event->commands[i];
  if(((next->operation>>8)&255u)==1)break;
  next->operation|=UINT32_C(0x04000000);
 }
}
static void skip_conditional_commands(struct ssx3_native_sound_event *event,size_t index,size_t count)
{
 int depth=0,budget=1;
 for(size_t i=index+1;i<count&&budget>=0;i++){
  struct ssx3_native_sound_command *next=&event->commands[i];
  if(((next->operation>>8)&255u)==1){
   unsigned block=(next->operation>>20)&3u;
   if(block==1)++depth;
   else if(block==2||block==3){int previous=depth--;if(previous<=0)--budget;}
  }
  if(budget<=0)next->operation|=UINT32_C(0x04000000);
 }
}
static int conditional_command(struct ssx3_native_sound_sequence_owner *o,struct sound_bank *bank,
 struct ssx3_native_sound_event *event,size_t index,size_t count,struct ssx3_music_player *p,uint32_t argument)
{
 struct ssx3_native_sound_command *command=&event->commands[index];
 unsigned kind=(command->operation>>16)&15u,comparison=(command->operation>>23)&7u;
 int passes=0,error=0;
 if(kind==0)passes=1;
 else if(kind==1){
  int32_t state;error=player_playback_state(o,bank,p,&state);if(error)return error;
  if(argument==6){
   command->operation=(command->operation&UINT32_C(0xfff2ffff))|UINT32_C(0x04420000);
   command->argument=(uint16_t)p->sample_selector;passes=1;
  }else passes=argument==(uint32_t)state||(argument==5&&state==2);
 }else if(kind==2){
  int16_t selected;uint16_t raw=(uint16_t)argument;memcpy(&selected,&raw,sizeof selected);
  if(selected<0||(size_t)selected>=bank->sample_count)return EINVAL;
  const struct ssx3_native_sequence_sample *target=&bank->samples[selected];
  if(comparison==0)passes=1;
  else if(comparison<=6){
   int32_t mode=(int32_t)(argument>>16);
   if(mode==0)passes=compare_signed(p->sample_selector,selected,comparison);
   else if(mode==1&&target->marker==0&&p->current_sample)
    passes=compare_unsigned(p->current_sample->control&UINT32_C(0xfff00000),target->control&UINT32_C(0xfff00000),comparison);
   else if(mode==2&&p->current_sample)
    passes=compare_unsigned(p->current_sample->group,(uint32_t)(int32_t)selected,comparison);
  }
 }else if(kind==3){
  int32_t wanted;memcpy(&wanted,&argument,sizeof wanted);
  passes=compare_signed(p->volume_target,wanted,comparison);
 }else if(kind==4||kind==5){
  if(!p->table||p->stream_handle<0||p->stream_handle>=24)return EINVAL;
  struct ssx3_high_stream *stream=p->table->slots[p->stream_handle];
  int32_t actual=stream?(kind==4?stream->elapsed:stream->volume):-8,wanted;
  memcpy(&wanted,&argument,sizeof wanted);passes=compare_signed(actual,wanted,comparison);
 }
 if(passes)command->operation|=UINT32_C(0x04000000);
 if(!(command->operation&UINT32_C(0x04000000)))skip_ordinary_commands(event,index,count);
 if(command->operation&UINT32_C(0x00400000))command->operation^=UINT32_C(0x04000000);
 unsigned block=(command->operation>>20)&3u;
 if(block==1||block==2){
  if(command->operation&UINT32_C(0x04000000))skip_conditional_commands(event,index,count);
  command->operation|=UINT32_C(0x04000000);
 }
 return 0;
}
int ssx3_native_sound_sequence_retire_ready(struct ssx3_native_sound_sequence_owner *o,
 unsigned bank_index,uint32_t now,unsigned *progress,int *error)
{
 if(!o||!progress||!error||bank_index>=BANKS||!o->banks[bank_index].backing){if(error)*error=EINVAL;return 0;}
 *error=0;*progress=0;
 if(o->selected_mask){*error=EBUSY;return 0;}
 struct sound_bank *bank=&o->banks[bank_index];
 o->sequence_now=now;
 o->selected=bank;o->selected_mask=bank->mask;
 for(unsigned i=0;i<bank->queued;){
  struct ssx3_native_sound_event *event=bank->queue[i];
  unsigned count=(*event->metadata_ref>>16)&63u,done=(*event->metadata_ref>>22)&63u;
  int expired=*event->duration_ref&&event->start_time+*event->duration_ref<now;
  if(expired||done>=count){
   for(unsigned a=0;a<BANKS&&!*error;a++)for(unsigned j=0;j<24;j++)if(o->banks[a].players[j]){
    struct ssx3_native_sequence_player *player=(struct ssx3_native_sequence_player *)o->banks[a].players[j];
    for(size_t k=0;k<event->program->command_count;k++)if(player->pending_command==&event->commands[k]){*error=EBUSY;break;}
    if(*error)break;
   }
   if(*error){fprintf(stderr,"sound sequence event retirement: bank=%u queue=%u done=%u count=%u error=%d\n",bank_index,i,done,count,*error);break;}
   if((event->arena_owner!=bank||!event->arena_live)&&o->borrower_retire){
    ssx3_native_sound_borrower_retire callback=o->borrower_retire;
    void *context=o->callback_context;
    ++event->native_leases;
    callback(context,event,expired?1:3);
    --event->native_leases;
   }
   retire_owned_event(bank,i);continue;
  }
  /* 18A4B0 normalizes each due time before testing the command's existing
   * completion bit. The cursor and last-time writes happen per command. */
  int pending=0;
  while(done<count){
   struct ssx3_native_sound_command *command=&event->commands[done];
   if(command->time){
    if(command->time<event->start_time)command->time+=now;
    if(command->time<now)command->operation|=UINT32_C(0x04000000);
   }
   if(!(command->operation&UINT32_C(0x04000000))){
    unsigned opcode=(command->operation>>8)&255u;
    if(opcode==2||opcode==3||opcode==0||opcode>16){
     /* 18C315/18C334 traverse players with the live, mutable command:
      * an earlier player can turn opcode 3 into opcode 2 for a later one. */
     uint32_t category=(bank->mask&command->targets)&UINT32_C(0xff000000);
     uint32_t wait_argument=command->argument; /* 18C2AC's call-entry snapshot */
     for(unsigned bit=0;bit<24;bit++)if(command->targets&(UINT32_C(1)<<bit)){
      struct ssx3_music_player *p=find_player(o,category,bit);if(!p)continue;
      unsigned current_opcode=(command->operation>>8)&255u;
      if(current_opcode==3){
       if(!p->table||!p->actor||p->stream_handle<0||p->stream_handle>=24){*error=EINVAL;break;}
       /* 105AF0 dirties only this live high-stream query. */
       if(p->table->slots[p->stream_handle])p->table->slots[p->stream_handle]->flag_one=1;
       struct sound_timing timing;
       *error=dominant_timing(o,bank,p,&timing);if(*error)break;
       if(timing.beat<0)continue;
       unsigned kind=(command->argument>>4)&15u;
       command->operation=(command->operation&~UINT32_C(0xff00))|UINT32_C(0x0200);
       if(kind==0)command->argument=timing.remaining_period;
       else if(kind==1)command->argument=timing.remaining_interval;
       else if(kind==2)command->argument=timing.position;
       else if(kind==3){
        uint32_t control=bank->samples[p->sample_selector].control;
        if(!(command->argument&15u))
         command->argument=(((control&UINT32_C(0xfff001ff))|UINT32_C(0x100))>>8)|
          (command->argument&UINT32_C(0xff000ff1));
        if((command->argument&UINT32_C(0x00fff000))==((control>>8)&UINT32_C(0x00fff000)))
         command->operation=(command->operation&~UINT32_C(0xff00))|UINT32_C(0x0300);
        else {command->argument=timing.position;event->last_time=now;}
       }
       /* The source does not test the new wait against this same player. */
       continue;
      }
      if(current_opcode!=2||wait_argument<=now-event->last_time)
       command->operation|=UINT32_C(0x04000000);
     }
     if(*error)break;
     if(!(command->operation&UINT32_C(0x04000000))){pending=1;break;}
    }else if(opcode==1){
     uint32_t category=(bank->mask&command->targets)&UINT32_C(0xff000000);
     uint32_t argument=command->argument; /* shared call-entry snapshot */
     for(unsigned bit=0;bit<24;bit++)if(command->targets&(UINT32_C(1)<<bit)){
      struct ssx3_music_player *p=find_player(o,category,bit);if(!p)continue;
      *error=conditional_command(o,bank,event,done,count,p,argument);if(*error)break;
     }
     if(*error)break;
     if(!(command->operation&UINT32_C(0x04000000))){pending=1;break;}
    }else if(opcode==4){
     /* 18C409 snapshots the player before 18DA00/18D500. Admit the
      * ordinary positive-marker, unsynchronized file case only after its
      * source selector and both chained 18D350 remaps have resolved. */
     uint32_t category=(bank->mask&command->targets)&UINT32_C(0xff000000);int found=0;
     uint16_t raw=(uint16_t)command->argument;int16_t original_desired;memcpy(&original_desired,&raw,sizeof original_desired);
     int32_t original_group=signed_byte((uint8_t)(command->argument>>16));
     for(unsigned bit=0;bit<24;bit++)if(command->targets&(UINT32_C(1)<<bit)){
      struct ssx3_music_player *p=find_player(o,category,bit);if(!p)continue;
      found=1;
      struct ssx3_native_sequence_player *player=(struct ssx3_native_sequence_player *)p;
      if(player->pending_command&&player->pending_command!=command){*error=EBUSY;break;}
      int32_t game_result;
      if(player->queued_committed){
       if(!ssx3_native_sound_sequence_launch_file(o,player,p->sample_selector,&game_result,error))break;
       goto launch_finished;
      }
      if(!p->synchronized&&!(command->argument&UINT32_C(0x01000000))&&p->last_start){
       int32_t state;*error=player_playback_state(o,bank,p,&state);if(*error)break;
       if(state!=2&&state!=5){pending=1;break;}
      }
      int32_t desired=original_desired,group=original_group;
      if(desired<=-16&&desired>-32)desired=bank->control_values[(unsigned)(-desired)&15u];
      if(group<=-16&&desired>-32)group=bank->control_values[(unsigned)(-group)&15u];
      /* 18C45A/18C507: invalid and unmatched selectors become the real
       * -1 sample, including ordinal zero; 18DA00 may still remap it. */
      if(desired<0||(size_t)desired>bank->sample_count)desired=-1;
      else if(group==-32)group=bank->dominant_group;
      if(group>=0){
       size_t i=0;int32_t ordinal=desired;
       for(;i<bank->sample_count;i++)if(bank->samples[i].group==(uint8_t)group&&bank->samples[i].marker==0)
        if(--ordinal==0)break;
       desired=i==bank->sample_count?-1:(int32_t)i;
      }
      if(!player->pending_command){
       if(event->native_leases==UINT_MAX){*error=EOVERFLOW;break;}
       player->command_snapshot=*p;player->pending_command=command;player->pending_event=event;++event->native_leases;
      }
      int32_t selected;
      if((command->argument&UINT32_C(0x01000000))&&!player->reset_completed){
       int completed=0;*error=ssx3_high_stream_stop(&player->stream,o->actor,&completed);
       if(completed)player->reset_completed=1;if(*error)break;
      }
      *error=resolve_sample(o,bank,p->sample_selector,desired,p->range_parameter,&selected);
      if(*error)break;
      if(selected<-1||(selected>=0&&((size_t)selected>=bank->sample_count||bank->samples[selected].marker<=0))){*error=ENOTSUP;break;}
      p->sample_selector=(int16_t)selected;
      if(!ssx3_native_sound_sequence_launch_file(o,player,selected,&game_result,error))break;
launch_finished:
      player->reset_completed=0;
      if(game_result<0&&game_result!=-9999)*p=player->command_snapshot;
      player->pending_command=NULL;player->pending_event=NULL;--event->native_leases;
      if(game_result<0){pending=1;break;}
      command->operation|=UINT32_C(0x04000000);
     }
     if(*error)break;if(!found||pending){pending=1;break;}
    }else if(opcode==5){
     uint32_t category=(bank->mask&command->targets)&UINT32_C(0xff000000);int found=0;
     for(unsigned bit=0;bit<24;bit++)if(command->targets&(UINT32_C(1)<<bit)){
      struct ssx3_music_player *p=find_player(o,category,bit);if(!p)continue;
      found=1;if(!p->table||!p->actor||p->stream_handle<0||p->stream_handle>=24||!p->table->slots[p->stream_handle]){*error=EINVAL;break;}
      int pause=(int)(command->argument&1u);
      *error=ssx3_high_stream_pause(p->table->slots[p->stream_handle],p->actor,pause);
      if(*error)break;p->paused=(uint8_t)pause;
      command->operation|=UINT32_C(0x04000000);
     }
     if(*error)break;if(!found){pending=1;break;}
    }else if(opcode==7||opcode==8){
     /* 18C699/18C6B8 preserve signed byte arguments and ignore the lower
      * signed game result. Native failures still retain this command. */
     uint32_t category=(bank->mask&command->targets)&UINT32_C(0xff000000);int found=0;
     int8_t value=signed_byte((uint8_t)command->argument);
     int8_t lane=signed_byte((uint8_t)(command->argument>>8));
     for(unsigned bit=0;bit<24;bit++)if(command->targets&(UINT32_C(1)<<bit)){
      struct ssx3_music_player *p=find_player(o,category,bit);if(!p)continue;
      found=1;
      if(!p->table||!p->actor||p->stream_handle<0||p->stream_handle>=24){*error=EINVAL;break;}
      int32_t game_result=-8;
      if(p->table->slots[p->stream_handle]){
       struct ssx3_high_stream *stream=p->table->slots[p->stream_handle];
       *error=opcode==7?ssx3_high_stream_set_send(stream,p->actor,lane,value,&game_result):
        ssx3_high_stream_set_level(stream,p->actor,value,&game_result);
       if(*error)break;
      }
      command->operation|=UINT32_C(0x04000000);
     }
     if(*error)break;if(!found){pending=1;break;}
    }else if(opcode==10){
     uint32_t category=(bank->mask&command->targets)&UINT32_C(0xff000000);
     int found=0;int index=(int)signed_byte((uint8_t)(command->argument>>8));
     for(unsigned bit=0;bit<24;bit++)if(command->targets&(UINT32_C(1)<<bit)){
      struct ssx3_music_player *p=find_player(o,category,bit);if(!p)continue;
      found=1;
      if(index>=0&&index<16){
       uint16_t value=(uint16_t)command->argument;
       if(value==UINT16_C(0xffdf))memcpy(&value,&p->sample_selector,2);
       else if(value==UINT16_C(0xffe0))value=(uint16_t)bank->dominant_group;
       memcpy(&bank->control_values[index],&value,2);
      }
      command->operation|=UINT32_C(0x04000000);
     }
     if(!found){pending=1;break;}
    }else if(opcode==6||opcode==11||opcode==16){
     uint32_t category=(bank->mask&command->targets)&UINT32_C(0xff000000);
     unsigned which=opcode==6?0u:opcode==11?1u:2u;int found=0;
     for(unsigned bit=0;bit<24;bit++)if(command->targets&(UINT32_C(1)<<bit)){
      struct ssx3_music_player *p=find_player(o,category,bit);if(!p)continue;
      found=1;*error=begin_transition(bank,p,which,command->argument,now);if(*error)break;
      command->operation|=UINT32_C(0x04000000);
     }
     if(*error)break;
     if(!found){pending=1;break;}
    }else if(opcode==9){
     /* 18C73E stores the requested factor before 18B000. An inactive
      * transition makes no 106530 call; the active branch retains the store
      * until its actual live-volume owner is available. */
     uint32_t category=(bank->mask&command->targets)&UINT32_C(0xff000000);int found=0;
     for(unsigned bit=0;bit<24;bit++)if(command->targets&(UINT32_C(1)<<bit)){
      struct ssx3_music_player *p=find_player(o,category,bit);if(!p)continue;
      found=1;*error=apply_player_factor(p,signed_byte((uint8_t)command->argument));
      if(*error)break; /*18B000 ignores106530's signed game result.*/
      command->operation|=UINT32_C(0x04000000);
     }
     if(*error)break;
     if(!found){pending=1;break;}
    }else if(opcode==12){
     /* 18C6CF resolves the original signed event selector, copies the real
      * bank program into its owned arena, then enqueues it under bank mask. */
     uint32_t category=(bank->mask&command->targets)&UINT32_C(0xff000000);
     int index=(int)signed_byte((uint8_t)command->argument),found=0;
     for(unsigned bit=0;bit<24;bit++)if((command->targets&(UINT32_C(1)<<bit))&&find_player(o,category,bit)){
      found=1;
      if(index<0||(size_t)index>=bank->program_count){*error=EINVAL;break;}
      struct ssx3_native_sound_event *child=copy_program(bank,&bank->programs[index],error);
      if(!child){if(!*error)*error=ENOSPC;break;}
      (void)queue_event(o,bank->mask,child);free_unqueued(child);
      command->operation|=UINT32_C(0x04000000);
     }
     if(*error)break;
     if(!found){pending=1;break;}
    }else if(opcode>=13&&opcode<=15){
     /* 18C700 / 18A430 / 18A470 mutate the real decoded bank programs,
      * once for each selected player in the source traversal order. */
     uint32_t category=(bank->mask&command->targets)&UINT32_C(0xff000000);
     int found=0;
     for(unsigned bit=0;bit<24;bit++)if((command->targets&(UINT32_C(1)<<bit))&&find_player(o,category,bit)){
      found=1;unsigned source=command->argument&255u;
      if(source==255u){
       for(size_t j=0;j<bank->program_count;j++)bank->programs[j].metadata&=~UINT32_C(0x20000000);
      }else {
       if(source>=128u||source>=bank->program_count){*error=EINVAL;break;}
       unsigned target=bank->programs[source].metadata&255u;
       if(target>=bank->program_count){*error=EINVAL;break;}
       uint32_t *metadata=&bank->programs[target].metadata;
       *metadata=(*metadata&~UINT32_C(0x20000000))|((command->argument&UINT32_C(0x100))<<21);
      }
      command->operation|=UINT32_C(0x04000000);
     }
     if(*error)break;
     if(!found){pending=1;break;}
    }else {
     /* Other operations retain their real pending command until their native
      * channel/voice effects have been reconstructed. */
     *error=ENOTSUP;break;
    }
   }
   done=(done+1u)&63u;++*progress;
   *event->metadata_ref=(*event->metadata_ref&~UINT32_C(0x0fc00000))|(done<<22);
   event->last_time=now;
  }
  if(*error){
   if(done<count){const struct ssx3_native_sound_command *failed=&event->commands[done];
    fprintf(stderr,"sound sequence command: bank=%u queue=%u done=%u count=%u op=0x%08x targets=0x%08x arg=0x%08x error=%d\n",
     bank_index,i,done,count,failed->operation,failed->targets,failed->argument,*error);
   }else fprintf(stderr,"sound sequence event: bank=%u queue=%u done=%u count=%u error=%d\n",bank_index,i,done,count,*error);
   break;
  }
  if(pending){++i;continue;}
  ++i;
 }
 o->selected=NULL;o->selected_mask=0;
 return *error==0;
}
int ssx3_native_sound_sequence_close(struct ssx3_native_sound_sequence_owner **owner,int *error)
{
 if(!owner||!*owner||!error){if(error)*error=EINVAL;return 0;}*error=0;
 if((*owner)->pause_mask.active){*error=EBUSY;return 0;}
 for(unsigned i=0;i<BANKS;i++){
  if((*owner)->banks[i].queued){*error=EBUSY;return 0;}
  for(unsigned j=0;j<24;j++)if((*owner)->banks[i].players[j]){*error=EBUSY;return 0;}
  for(size_t j=0;j<(*owner)->banks[i].program_count;j++)if((*owner)->banks[i].program_events[j].native_leases){*error=EBUSY;return 0;}
 }
 if((*owner)->audio_installed||(*owner)->process_installed){
  if(!(*owner)->actor||!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks((*owner)->scheduler))){*error=EPERM;return 0;}
  *error=ssx3_native_audio_actor_lock((*owner)->actor);if(*error)return 0;
  if((*owner)->dispatching||(*owner)->selected_mask)*error=EBUSY;
  else *error=remove_callbacks(*owner);
  {int release=ssx3_native_audio_actor_unlock((*owner)->actor);if(!*error)*error=release;}
  if(*error)return 0;
 }
 for(unsigned i=0;i<BANKS;i++)free_programs(&(*owner)->banks[i]);
 free(*owner);*owner=NULL;return 1;
}
unsigned ssx3_native_sound_sequence_player_count(const struct ssx3_native_sound_sequence_owner *o,uint32_t mask)
{
 if(!o)return 0;
 unsigned count=0;
 for(unsigned i=0;i<BANKS;i++)if((mask&(UINT32_C(0x01000000)<<i))&&o->banks[i].backing)
  for(unsigned j=0;j<24;j++)if(o->banks[i].players[j])count++;
 return count;
}

/* Actual event execution, queue retirement, external borrower callbacks, and
 * real voice/stream dispatch are connected in the continuing sequencer work.
 * Do not activate this owner before those paths exist. */
