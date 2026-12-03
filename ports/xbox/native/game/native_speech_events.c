#include "native_speech_events.h"
#include "native_speech_archive.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static void free_records(struct ssx3_speech_event_record *records,size_t count)
{if(records)for(size_t i=0;i<count;i++){for(size_t k=0;k<records[i].choice_count;k++){if(records[i].choice_groups)free(records[i].choice_groups[k]);if(records[i].choice_dynamic_masks)free(records[i].choice_dynamic_masks[k]);}free(records[i].choice_groups);free(records[i].choice_dynamic_masks);free(records[i].choice_dynamic_count);free(records[i].choice_weights);free(records[i].choice_chance);free(records[i].choice_mode);free(records[i].choice_group_count);free(records[i].choice_required);free(records[i].choice_forbidden);free(records[i].condition_arguments);free(records[i].mapping_arguments);free(records[i].choice_masks);free(records[i].choice_argument_masks);free(records[i].predecessor_filter);}free(records);}
int ssx3_speech_events_register(struct ssx3_speech_events *events,struct ssx3_speech_archive *archive,const char *name,int32_t token,int *added)
{
 if(!events||!archive||!name||!added)return EINVAL;*added=0;
 int error=0;const struct ssx3_speech_archive_entry *entry=ssx3_speech_archive_find(archive,name,&error);
 if(error||!entry)return error;
 if(entry->size<24)return EINVAL;
 const unsigned char *data=archive->file.bytes+entry->offset;
 if(data[0]!=3||data[1]!=12)return 0;
 uint8_t group=data[8],category=data[9];
 for(unsigned i=0;i<8;i++)if(events->banks[i].encoded&&events->banks[i].group==group&&events->banks[i].category==category)return 0;
 unsigned index=0;while(index<8&&events->banks[index].encoded)++index;
 if(index<8){
  size_t words=(size_t)data[16]|(size_t)data[17]<<8;
  size_t flags_offset=24+((words*2+3)&~(size_t)3),count=data[18];
  if(flags_offset>entry->size||count>entry->size-flags_offset)return EINVAL;
  if(archive->event_uses==SIZE_MAX)return EOVERFLOW;
  uint8_t *flags=count?malloc(count):NULL;if(count&&!flags)return ENOMEM;
  struct ssx3_speech_event_record *records=words?calloc(words,sizeof *records):NULL;
  if(words&&!records){free(flags);return ENOMEM;}
  for(size_t j=0;j<words;j++){
   size_t entry_at=24+j*2;
   size_t offset=((size_t)data[entry_at]|(size_t)data[entry_at+1]<<8)*4;
   if(offset>entry->size||entry->size-offset<12){free_records(records,words);free(flags);return EINVAL;}
   const unsigned char *p=data+offset;
   records[j].key=(uint16_t)(p[0]|p[1]<<8);records[j].duration=(uint16_t)(p[2]|p[3]<<8);
   records[j].priority=(uint16_t)(p[4]|p[5]<<8);records[j].repeat_limit=(int8_t)p[8];records[j].chance=(int8_t)p[9];records[j].flags=p[10];
   size_t choices=p[6];if(choices>100){free_records(records,words);free(flags);return ENOTSUP;}
   if(choices>(entry->size-offset-12)/2){free_records(records,words);free(flags);return EINVAL;}
   records[j].choice_weights=choices?calloc(choices,sizeof *records[j].choice_weights):NULL;
   records[j].choice_chance=choices?malloc(choices):NULL;
   records[j].choice_mode=choices?malloc(choices):NULL;records[j].choice_group_count=choices?malloc(choices):NULL;records[j].choice_required=choices?malloc(choices):NULL;records[j].choice_forbidden=choices?malloc(choices):NULL;
   records[j].choice_groups=choices?calloc(choices,sizeof *records[j].choice_groups):NULL;
   records[j].choice_dynamic_masks=choices?calloc(choices,sizeof *records[j].choice_dynamic_masks):NULL;
   records[j].choice_dynamic_count=choices?malloc(choices):NULL;
   if(choices&&(!records[j].choice_weights||!records[j].choice_chance||!records[j].choice_mode||!records[j].choice_group_count||!records[j].choice_required||!records[j].choice_forbidden||!records[j].choice_groups||!records[j].choice_dynamic_masks||!records[j].choice_dynamic_count)){free_records(records,words);free(flags);return ENOMEM;}
   records[j].choice_count=choices;
   size_t mappings=p[7]&15u,mapping_base=12+((choices*2+3)&~(size_t)3);
   if(mapping_base>entry->size-offset||mappings>(entry->size-offset-mapping_base)/3){free_records(records,words);free(flags);return EINVAL;}
   records[j].mapping_arguments=mappings?malloc(mappings):NULL;if(mappings&&!records[j].mapping_arguments){free_records(records,words);free(flags);return ENOMEM;}
   records[j].mapping_count=mappings;for(size_t m=0;m<mappings;m++)records[j].mapping_arguments[m]=p[mapping_base+m*3+1];
   int high=(int)(int8_t)p[7];high=high>=0?high/16:-((15-high)/16);
   size_t conditions=high>0?(size_t)high:0;
   size_t condition_base=12+((choices*2+3)&~(size_t)3)+(((size_t)((p[7]&15)+1)*3)&~(size_t)3);
   if(conditions&&(condition_base>entry->size-offset||conditions>(entry->size-offset-condition_base)/3)){free_records(records,words);free(flags);return EINVAL;}
   records[j].condition_arguments=conditions?malloc(conditions):NULL;
   records[j].choice_masks=conditions&&choices?calloc(conditions*choices,sizeof *records[j].choice_masks):NULL;
   if((conditions&&!records[j].condition_arguments)||(conditions&&choices&&!records[j].choice_masks)){free_records(records,words);free(flags);return ENOMEM;}
   records[j].condition_count=conditions;
   for(size_t k=0;k<conditions;k++)records[j].condition_arguments[k]=p[condition_base+1+k*3];
   for(size_t k=0;k<choices;k++){
    size_t at=12+k*2,rel=((size_t)p[at]|(size_t)p[at+1]<<8)*4;
    if(rel>=entry->size-offset||entry->size-offset-rel<8){free_records(records,words);free(flags);return EINVAL;}
    unsigned encoded=p[rel];records[j].choice_weights[k]=(uint32_t)(encoded&31u)<<(2u*(encoded>>5));
    records[j].choice_chance[k]=p[rel+1];
    records[j].choice_mode[k]=p[rel+4]&3u;records[j].choice_group_count[k]=p[rel+4]>>2;records[j].choice_required[k]=p[rel+2];records[j].choice_forbidden[k]=p[rel+3];
    /* Dynamic masks are writable in the source asset. A malformed record
     * whose two tables overlap needs a shared alias model before admission. */
    if(conditions>p[rel+6]){free_records(records,words);free(flags);return ENOTSUP;}
    size_t dynamic_count=p[rel+5];records[j].choice_dynamic_count[k]=(uint8_t)dynamic_count;
    size_t dynamic_base=rel+8+(((size_t)(p[rel+4]>>2)+3)&~(size_t)3)+(((size_t)p[rel+6]*4+3)&~(size_t)3);
    if(dynamic_base>entry->size-offset||dynamic_count>(entry->size-offset-dynamic_base)/4){free_records(records,words);free(flags);return EINVAL;}
    records[j].choice_dynamic_masks[k]=dynamic_count?calloc(dynamic_count,sizeof **records[j].choice_dynamic_masks):NULL;
    if(dynamic_count&&!records[j].choice_dynamic_masks[k]){free_records(records,words);free(flags);return ENOMEM;}
    for(size_t m=0;m<dynamic_count;m++){const unsigned char *q=p+dynamic_base+m*4;records[j].choice_dynamic_masks[k][m]=(uint32_t)q[0]|(uint32_t)q[1]<<8|(uint32_t)q[2]<<16|(uint32_t)q[3]<<24;}
    size_t group_count=records[j].choice_group_count[k];
    if(group_count>12)group_count=0; /* 1A0DD0 declines before reading groups. */
    if(group_count>entry->size-offset-rel-8){free_records(records,words);free(flags);return EINVAL;}
    records[j].choice_groups[k]=group_count?calloc(group_count,sizeof **records[j].choice_groups):NULL;
    if(group_count&&!records[j].choice_groups[k]){free_records(records,words);free(flags);return ENOMEM;}
    for(size_t g=0;g<group_count;g++){
     size_t group_rel=rel+(size_t)p[rel+8+g]*4;
     if(group_rel>entry->size-offset||entry->size-offset-group_rel<12){free_records(records,words);free(flags);return EINVAL;}
     const unsigned char *q=p+group_rel;struct ssx3_speech_event_group *out=&records[j].choice_groups[k][g];
     out->bank_identity=(uint16_t)(q[0]|q[1]<<8);out->argument=q[2];out->bank_mode=q[3];out->layer_count=(int8_t)q[4];memcpy(out->layers,q+8,4);
     if(out->layer_count>0&&out->layer_count<=4){size_t n=(size_t)out->layer_count;
      if(entry->size-offset-group_rel<20+n*4){free_records(records,words);free(flags);return EINVAL;}
      memcpy(out->references,q+16,n);
      for(size_t l=0;l<n;l++){const unsigned char *m=q+20+l*4;out->layer_masks[l]=(uint32_t)m[0]|(uint32_t)m[1]<<8|(uint32_t)m[2]<<16|(uint32_t)m[3]<<24;}}
    }
    size_t mask_base=rel+8+(((size_t)(p[rel+4]>>2)+3)&~(size_t)3);
    if(conditions&&(mask_base>entry->size-offset||conditions>(entry->size-offset-mask_base)/4)){free_records(records,words);free(flags);return EINVAL;}
    for(size_t m=0;m<conditions;m++){const unsigned char *q=p+mask_base+m*4;
     records[j].choice_masks[k*conditions+m]=(uint32_t)q[0]|(uint32_t)q[1]<<8|(uint32_t)q[2]<<16|(uint32_t)q[3]<<24;}
   }
   if(p[10]&8u){
    int low=p[7]&15;int64_t rel=12+(((int64_t)p[6]*2+3)&~INT64_C(3))+
     (((int64_t)(low+1)*3)&~INT64_C(3))+(((int64_t)(high+1)*3)&~INT64_C(3));
    if(rel<0||(uint64_t)rel>entry->size-offset||entry->size-offset-(size_t)rel<4){free_records(records,words);free(flags);return EINVAL;}
    const unsigned char *q=p+rel;records[j].argument_selector=(uint32_t)q[0]|(uint32_t)q[1]<<8|(uint32_t)q[2]<<16|(uint32_t)q[3]<<24;
    if(choices>(entry->size-offset-(size_t)rel-4)/2){free_records(records,words);free(flags);return EINVAL;}
    records[j].choice_argument_masks=choices?malloc(choices*sizeof *records[j].choice_argument_masks):NULL;
    if(choices&&!records[j].choice_argument_masks){free_records(records,words);free(flags);return ENOMEM;}
    for(size_t k=0;k<choices;k++)records[j].choice_argument_masks[k]=(uint16_t)(q[4+k*2]|q[5+k*2]<<8);
   }
   if(p[10]&0x10u){
    int low=p[7]&15;
    int64_t rel=12+(((int64_t)p[6]*2+3)&~INT64_C(3))+
     (((int64_t)(low+1)*3)&~INT64_C(3))+(((int64_t)(high+1)*3)&~INT64_C(3));
    if(p[10]&8u)rel+=((int64_t)p[6]*2+7)&~INT64_C(3);
    if(rel<0||(uint64_t)rel>entry->size-offset||entry->size-offset-(size_t)rel<2){free_records(records,words);free(flags);return EINVAL;}
    size_t filters=p[rel];if(filters>(entry->size-offset-(size_t)rel-2)/2){free_records(records,words);free(flags);return EINVAL;}
    records[j].predecessor_filter=filters?malloc(filters*sizeof *records[j].predecessor_filter):NULL;
    if(filters&&!records[j].predecessor_filter){free_records(records,words);free(flags);return ENOMEM;}
    records[j].predecessor_filter_count=filters;
    for(size_t k=0;k<filters;k++){const unsigned char *f=p+rel+2+k*2;records[j].predecessor_filter[k]=(uint16_t)(f[0]|f[1]<<8);}
   }
  }
  ++archive->event_uses;
  struct ssx3_speech_event_bank *bank=&events->banks[index];
  bank->archive=archive;bank->encoded=data;bank->encoded_size=entry->size;
  bank->event_state=flags;bank->event_count=count;bank->records=records;bank->record_count=words;bank->group=group;bank->category=category;bank->mode_limit=(uint16_t)(data[22]|data[23]<<8);bank->duration_limit=(uint16_t)(data[20]|data[21]<<8);bank->owner_token=token;*added=1;
 }
 /* 19FF20 resets every bank owned by the supplied token, even on full. */
 for(unsigned i=0;i<8;i++)if(events->banks[i].encoded&&events->banks[i].owner_token==token&&events->banks[i].event_count)
  memset(events->banks[i].event_state,0xff,events->banks[i].event_count);
 return 0;
}
void ssx3_speech_events_remove_owner(struct ssx3_speech_events *events,int32_t token)
{
 if(!events)return;
 for(unsigned i=0;i<8;i++)if(events->banks[i].encoded&&events->banks[i].owner_token==token){
  if(events->banks[i].archive&&events->banks[i].archive->event_uses)--events->banks[i].archive->event_uses;
  free(events->banks[i].event_state);free_records(events->banks[i].records,events->banks[i].record_count);memset(&events->banks[i],0,sizeof events->banks[i]);
 }
}
void ssx3_speech_events_reset(struct ssx3_speech_events *events)
{
 if(!events)return;
 for(unsigned i=0;i<8;i++)if(events->banks[i].encoded){
  if(events->banks[i].archive&&events->banks[i].archive->event_uses)--events->banks[i].archive->event_uses;
  free(events->banks[i].event_state);free_records(events->banks[i].records,events->banks[i].record_count);memset(&events->banks[i],0,sizeof events->banks[i]);
 }
}
const struct ssx3_speech_event_record *ssx3_speech_events_find(const struct ssx3_speech_events *events,uint8_t category,uint8_t group,uint16_t key,int32_t *token)
{
 if(!events||!token)return NULL;
 for(unsigned i=0;i<8;i++){const struct ssx3_speech_event_bank *bank=&events->banks[i];
  if(!bank->encoded||bank->category!=category||bank->group!=group)continue;
  *token=bank->owner_token;
  for(size_t j=0;j<bank->record_count;j++)if(bank->records[j].key==key)return &bank->records[j];
  return NULL;
 }
 return NULL;
}
int ssx3_speech_events_mode_limit(const struct ssx3_speech_events *events,uint8_t category,uint8_t group,uint16_t *limit)
{
 if(!events||!limit)return 0;
 for(unsigned i=0;i<8;i++){const struct ssx3_speech_event_bank *bank=&events->banks[i];
  if(bank->encoded&&bank->category==category&&bank->group==group){*limit=bank->mode_limit;return 1;}}
 return 0;
}
int ssx3_speech_events_close(struct ssx3_speech_events *events)
{
 if(!events)return EINVAL;
 for(unsigned i=0;i<8;i++)if(events->banks[i].encoded)return EBUSY;
 return 0;
}
