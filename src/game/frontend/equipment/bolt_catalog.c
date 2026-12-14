#include "frontend/equipment/bolt_catalog.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)p[0]|(uint16_t)p[1]<<8;}
static uint32_t u32(const unsigned char *p){return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
static int16_t i16(const unsigned char *p){uint16_t b=u16(p);int16_t v;memcpy(&v,&b,2);return v;}
static int8_t i8(const unsigned char *p){int8_t v;memcpy(&v,p,1);return v;}
static void release_decoded(struct ssx3_bolt_catalog *owner)
{
 free(owner->records);free(owner->details);free(owner->strings);free(owner->constraints);
 owner->constraints=NULL;
 owner->records=NULL;owner->details=NULL;owner->strings=NULL;
 for(unsigned i=0;i<3;i++){free(owner->auxiliary[i]);owner->auxiliary[i]=NULL;owner->auxiliary_count[i]=0;}
 owner->record_count=owner->string_bytes=0;owner->loaded=0;
 memset(owner->action_modes,0,sizeof owner->action_modes);
 memset(owner->primary,0,sizeof owner->primary);
 memset(owner->auxiliary_modes,0,sizeof owner->auxiliary_modes);
}
static int table(const unsigned char *bytes,size_t size,size_t *at,size_t width,
                 size_t *offset,size_t *count)
{
 if(*at>size||size-*at<4)return 0;
 uint32_t n=u32(bytes+*at);*at+=4;
 if(n>INT32_MAX||(size_t)n>(size-*at)/width)return 0;
 *offset=*at;*count=n;*at+=(size_t)n*width;return 1;
}
static int ranges(const unsigned char *bytes,size_t offset,size_t count,size_t width,
                  struct ssx3_bolt_span spans[SSX3_BOLT_MODES])
{
 int last=-1;unsigned char closed[SSX3_BOLT_MODES]={0};
 for(size_t i=0;i<count;i++) {
  int mode=i8(bytes+offset+i*width);
  if(mode<0||mode>=(int)SSX3_BOLT_MODES)return 0;
  /* Source count/first tables require each mode's records to be contiguous. */
  if(mode!=last){if(closed[mode])return 0;if(last>=0)closed[last]=1;spans[mode].first=i;last=mode;}
  ++spans[mode].count;
 }
 return 1;
}
enum ssx3_bolt_result ssx3_bolt_catalog_decode(struct ssx3_bolt_catalog *owner,const void *input,size_t size)
{
 if(!owner||!input||owner->loaded||owner->records||owner->details||owner->strings)return SSX3_BOLT_INVALID;
 const unsigned char *bytes=input;
 if(size<8)return SSX3_BOLT_INVALID;
 uint32_t identifiers=u32(bytes);
 if(identifiers>INT32_MAX-1)return SSX3_BOLT_INVALID;
 size_t at=4,offset[4],count[4];const size_t widths[4]={56,12,8,8};
 struct ssx3_bolt_catalog decoded={0};
 for(unsigned i=0;i<4;i++)if(!table(bytes,size,&at,widths[i],&offset[i],&count[i]))return SSX3_BOLT_INVALID;
 /*5749F skips the serialized string-table length before resolving1-based
  * offsets. The actual available file suffix bounds every string once. */
 if(size-at<4)return SSX3_BOLT_INVALID;
 at+=4;decoded.string_bytes=size-at;
 decoded.identifier_count=identifiers+(identifiers&1u);
 if(!ranges(bytes,offset[0],count[0],widths[0],decoded.primary))return SSX3_BOLT_INVALID;
 for(unsigned i=0;i<3;i++)if(!ranges(bytes,offset[i+1],count[i+1],widths[i+1],decoded.auxiliary_modes[i]))return SSX3_BOLT_INVALID;
 if(count[0]){
  decoded.records=calloc(count[0],sizeof *decoded.records);
  decoded.details=calloc(count[0],sizeof *decoded.details);
  if(!decoded.records||!decoded.details)goto nomem;
 }
 if(decoded.string_bytes){decoded.strings=malloc(decoded.string_bytes);if(!decoded.strings)goto nomem;memcpy(decoded.strings,bytes+at,decoded.string_bytes);}
 decoded.record_count=count[0];
 for(size_t i=0;i<count[0];i++) {
  const unsigned char *p=bytes+offset[0]+i*56;
  struct ssx3_particle_action_record *record=&decoded.records[i];
  record->equipment_id=i16(p+4);record->preset=i8(p+17);
  record->attachments[0]=i8(p+18);record->attachments[1]=i8(p+19);
  struct ssx3_bolt_detail *detail=&decoded.details[i];
  detail->mode=i8(p);detail->mesh_variant=i8(p+1);detail->type=i8(p+2);
  detail->texture_match=i8(p+3);detail->scene_group=i8(p+16);
  detail->group=i16(p+6);detail->parent=i16(p+8);detail->sort_key=i16(p+10);detail->equipment_points=i16(p+12);detail->cost=i16(p+14);detail->flags=u32(p+52);
  for(unsigned j=0;j<8;j++) {
   uint32_t ref=u32(p+20+j*4);
   if(!ref){detail->names[j]=NULL;continue;}
   size_t index=(size_t)ref-1;
   if(index>=decoded.string_bytes||!memchr(decoded.strings+index,0,decoded.string_bytes-index))goto invalid;
   detail->names[j]=decoded.strings+index;
  }
 }
 if(count[1]){decoded.constraints=calloc(count[1],sizeof *decoded.constraints);if(!decoded.constraints)goto nomem;}
 decoded.auxiliary_count[0]=count[1];
 for(size_t i=0;i<count[1];i++) {
  const unsigned char *p=bytes+offset[1]+i*12;
  decoded.constraints[i]=(struct ssx3_bolt_constraint){
   .trigger=i16(p+2),.condition=i16(p+6),.target=i16(p+10),
   .trigger_value=p[1],.condition_value=p[5],.target_value=p[9]};
 }
 for(unsigned t=1;t<3;t++) {
  if(count[t+1]){decoded.auxiliary[t]=calloc(count[t+1],sizeof *decoded.auxiliary[t]);if(!decoded.auxiliary[t])goto nomem;}
  decoded.auxiliary_count[t]=count[t+1];
  for(size_t i=0;i<count[t+1];i++) {
   const unsigned char *p=bytes+offset[t+1]+i*widths[t+1];
   struct ssx3_bolt_auxiliary *a=&decoded.auxiliary[t][i];
   a->mode=i8(p);a->flags=p[1];a->selector=i16(p+2);
   a->relation=i16(p+4);a->identifier=i16(p+6);
   a->payload=widths[t+1]==12?u32(p+8):0;
  }
 }
 for(unsigned i=0;i<SSX3_BOLT_MODES;i++)if(decoded.primary[i].count)
  decoded.action_modes[i]=(struct ssx3_particle_action_span){decoded.records+decoded.primary[i].first,decoded.primary[i].count};
 decoded.loaded=1;
 /* Loading state is a distinct real operation owner and survives decoding. */
 decoded.loading_bytes=owner->loading_bytes;decoded.loading_size=owner->loading_size;
 decoded.loading_file=owner->loading_file;decoded.loading_priority=owner->loading_priority;
 decoded.last_failure=owner->last_failure;*owner=decoded;return SSX3_BOLT_OK;
nomem:release_decoded(&decoded);return SSX3_BOLT_NOMEM;
invalid:release_decoded(&decoded);return SSX3_BOLT_INVALID;
}
/* Pure decoded owners can be retired after their real loading operation
 * has released all bytes/files, and after equipment children have closed. */
enum ssx3_bolt_result ssx3_bolt_catalog_close_decoded(struct ssx3_bolt_catalog *owner)
{
 if(!owner)return SSX3_BOLT_INVALID;
 if(owner->equipment_owners||owner->borrowers||owner->loading_file||owner->loading_bytes)return SSX3_BOLT_BUSY;
 release_decoded(owner);return SSX3_BOLT_OK;
}

enum ssx3_bolt_result ssx3_bolt_catalog_replace(struct ssx3_bolt_catalog *owner,
 struct ssx3_bolt_catalog *replacement)
{
 if(!owner||!replacement||!owner->loaded||!replacement->loaded||owner->borrowers||
    owner->equipment_owners!=30||replacement->equipment_owners||replacement->borrowers||replacement->loading_file||replacement->loading_bytes)
  return SSX3_BOLT_INVALID;
 unsigned equipment_owners=owner->equipment_owners;
 unsigned char *loading_bytes=owner->loading_bytes;size_t loading_size=owner->loading_size;
 struct ssx3_native_file *loading_file=owner->loading_file;int priority=owner->loading_priority;
 struct ssx3_native_file_result failure=owner->last_failure;
 release_decoded(owner);*owner=*replacement;*replacement=(struct ssx3_bolt_catalog){0};
 owner->equipment_owners=equipment_owners;owner->loading_bytes=loading_bytes;owner->loading_size=loading_size;
 owner->loading_file=loading_file;owner->loading_priority=priority;owner->last_failure=failure;
 return SSX3_BOLT_OK;
}
