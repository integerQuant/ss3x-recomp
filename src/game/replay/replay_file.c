#include "replay/replay_file.h"
#include "replay/replay_timed_state.h"
#include "replay/replay_file_codec.h"
#include "replay/replay_original_file.h"
#include "replay/replay_original.h"
#include "replay/replay_owner.h"
#include "replay/replay_timeline.h"
#include "replay/replay_frames.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/saves/game_save_restore.h"
#include "player/manager/manager.h"
#include "scripts/world/process.h"
#include "gameplay/world/game_world_parent.h"
#include "scripts/world/program.h"
#include "grid/resources/record12.h"
#include "grid/world/collision_cache.h"
#include "replay/player_ai_timing.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
enum {FRAME_STANDARD_TAG=0x11111113,FRAME_TIMED_TAG=0x11111114,FRAME_XBOX_FADE_TAG=0x11111115};
enum {EXPANSION_LIMIT=32*SSX3_REPLAY_MIB,FILE_PREFIX=SSX3_GAME_SAVE_STATE_BYTES,FRAME_CAPACITY=0x14000,INPUT_CAPACITY=4096};
struct ssx3_replay_file_capture {struct ssx3_replay_frame *loans[16];unsigned count;unsigned char *bytes;const struct ssx3_wscript_program **programs;size_t program_count,program_capacity;struct ssx3_grid_record12 **collisions;size_t collision_count,collision_capacity;int error;};
struct ssx3_replay_file_image {struct ssx3_replay_timed_state *candidate;struct ssx3_replay_original_file *original;struct ssx3_wscript_program_catalog *catalog;const struct ssx3_wscript_program **programs;size_t program_count;uint32_t *program_uses,*program_identities;struct ssx3_grid_record12 **collisions;size_t collision_count;uint32_t *collision_uses;struct ssx3_replay_frame frames[16];struct ssx3_replay_input_record *input[2];uint32_t counts[2],frame_count;int error;unsigned failed;};
struct writer {unsigned char *bytes;size_t size,at,expanded;};
struct reader {const unsigned char *bytes;size_t size,at,expanded;};
static uint32_t get32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(unsigned char *p,uint32_t v)
{p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);}
static int write_bytes(struct writer *w,const void *p,size_t n)
{if(w->at>w->size||n>w->size-w->at)return ENOSPC;if(n)memcpy(w->bytes+w->at,p,n);w->at+=n;return 0;}
static int write32(struct writer *w,uint32_t v)
{unsigned char p[4];put32(p,v);return write_bytes(w,p,4);}
static int read_bytes(struct reader *r,void *p,size_t n)
{if(r->at>r->size||n>r->size-r->at)return EILSEQ;if(n)memcpy(p,r->bytes+r->at,n);r->at+=n;return 0;}
static int read32(struct reader *r,uint32_t *v)
{unsigned char p[4];int e=read_bytes(r,p,4);if(!e)*v=get32(p);return e;}
static uint32_t checksum(const unsigned char *p,size_t n)
{uint32_t sum=0xdeadbeefu;for(size_t i=0;i<n;i++){int8_t value;memcpy(&value,p+i,1);sum+=(uint32_t)(int32_t)value;}return sum;}
static int write_block(struct writer *w,const void *data,size_t bytes)
{
 if(bytes>EXPANSION_LIMIT-w->expanded)return ENOSPC;w->expanded+=bytes;void *packed=NULL;size_t length=0;int e=0;
 if(bytes){e=ssx3_replay_file_pack(data,bytes,&packed,&length);if(e)return e;}
 unsigned codec=packed&&length<bytes;if(!codec)length=bytes;
 e=write32(w,(uint32_t)length);if(!e)e=write32(w,(uint32_t)bytes);if(!e)e=write32(w,codec);if(!e)e=write_bytes(w,codec?packed:data,length);free(packed);return e;
}
static int read_block(struct reader *r,void *data,size_t expected)
{
 uint32_t length,raw,codec;int e=read32(r,&length);if(!e)e=read32(r,&raw);if(!e)e=read32(r,&codec);if(e)return e;
 if(raw>EXPANSION_LIMIT-r->expanded)return EILSEQ;r->expanded+=raw;
 if(raw!=expected||r->at>r->size||length>r->size-r->at||codec>1)return EILSEQ;
 if(codec){if(!raw)return EILSEQ;e=ssx3_replay_file_unpack(r->bytes+r->at,length,data,expected);}else {if(length!=raw)return EILSEQ;if(raw)memcpy(data,r->bytes+r->at,raw);}
 if(!e)r->at+=length;return e;
}
static int seal(unsigned char *data,size_t capacity,size_t used,size_t *bytes,int timed)
{
 if(!data||!bytes||used<64)return EINVAL;*bytes=0;
 if(used>SSX3_REPLAY_MAX_BYTES-FILE_PREFIX-8)return ENOSPC;
 size_t size=ssx3_replay_payload_size(FILE_PREFIX+used+8);
 if(!size||size>capacity)return ENOSPC;
 unsigned char *h=data+FILE_PREFIX;size_t tail=size-FILE_PREFIX-8;
 if(memcmp(h,timed?"SSX3RT01":"SSX3RP01",8))return EILSEQ;
 put32(h+8,size==SSX3_REPLAY_LEGACY_BYTES?3:4);put32(h+48,(uint32_t)used);
 memset(h+used,0,tail-used);put32(data+size-8,(uint32_t)tail);put32(data+size-4,checksum(h,tail));
 *bytes=size;return 0;
}
int ssx3_native_replay_file_seal(unsigned char *data,size_t capacity,size_t used,size_t *bytes)
{return seal(data,capacity,used,bytes,0);}
static int decode_header(const void *data,size_t bytes,const unsigned char **header,int timed)
{
 if(!data||!header||!ssx3_replay_payload_valid(bytes))return EINVAL;
 if(get32((const unsigned char *)data+FILE_PREFIX-4)!=(uint32_t)ssx3_game_save_checksum(data,FILE_PREFIX-4))return EBADMSG;const unsigned char *p=(const unsigned char *)data+FILE_PREFIX;
 if(memcmp(p,timed?"SSX3RT01":"SSX3RP01",8))return !timed&&bytes==SSX3_REPLAY_LEGACY_BYTES?ENOTSUP:EILSEQ;
 unsigned version=get32(p+8);
 if((version==4)!=(bytes!=SSX3_REPLAY_LEGACY_BYTES))return EILSEQ;
 if(version==4){
  size_t used=get32(p+48);
  if(used>bytes-FILE_PREFIX-8)return EILSEQ;
  size_t required=FILE_PREFIX+used+8;
  if(required<=SSX3_REPLAY_LEGACY_BYTES)return EILSEQ;
  if(required!=bytes){
   if(bytes<2*SSX3_REPLAY_MIB||bytes>6*SSX3_REPLAY_MIB||bytes%SSX3_REPLAY_MIB||
      (bytes>2*SSX3_REPLAY_MIB&&required<=bytes-SSX3_REPLAY_MIB))return EILSEQ;
   for(size_t i=used;i<bytes-FILE_PREFIX-8;i++)if(p[i])return EILSEQ;
  }
 }
 if(version<1||version>4||get32(p+52)!=1||get32(p+56)!=(version>=3?2u:1u)||(version<3&&get32(p+60)))return ENOTSUP;
 size_t tail=bytes-FILE_PREFIX-8;
 if(get32((const unsigned char *)data+bytes-8)!=tail||get32((const unsigned char *)data+bytes-4)!=checksum(p,tail))return EBADMSG;
 if((version>=3&&get32(p+60)>tail/20)||get32(p+12)>10||!get32(p+12)||get32(p+32)>2||get32(p+44)>tail/28||get32(p+48)<64||get32(p+48)>tail)return EILSEQ;
 *header=p;return 0;
}
static int timed_slot(const void *data,size_t size)
{return data&&ssx3_replay_payload_valid(size)&&!memcmp((const unsigned char *)data+FILE_PREFIX,"SSX3RT01",8);}
int ssx3_native_replay_file_timing_pack(const void *base,size_t bytes,const struct ssx3_replay_timing_stream *stream,
 void **out,size_t *length)
{
 if(!out||*out||!length)return EINVAL;
 const unsigned char *header=NULL;
 int e=decode_header(base,bytes,&header,0);if(e)return e;
 if(get32(header+8)<3)return ENOTSUP;
 void *encoded=NULL;size_t n=0;
 e=ssx3_replay_timing_encode(stream,&encoded,&n);if(e)return e;
 size_t track=64+bytes-FILE_PREFIX,end=track+n+4,size=ssx3_replay_payload_size(FILE_PREFIX+end+8);
 if(!size){free(encoded);return ENOSPC;}
 unsigned char *slot=malloc(size);if(!slot){free(encoded);return ENOMEM;}
 memcpy(slot,base,FILE_PREFIX+64);
 unsigned char *h=slot+FILE_PREFIX;memcpy(h,"SSX3RT01",8);
 memcpy(h+64,header,bytes-FILE_PREFIX);
 memcpy(h+track,encoded,n);free(encoded);put32(h+end-4,(uint32_t)bytes);
 e=seal(slot,size,end,&size,1);
 if(e){free(slot);return e;}
 *out=slot;*length=size;return 0;
}
int ssx3_native_replay_file_timing_open(const void *data,size_t bytes,struct ssx3_replay_timing_stream *stream,
 void **base,size_t *base_size)
{
 if(!base_size||!base||*base||!stream)return EINVAL;
 const unsigned char *h=NULL;int e=decode_header(data,bytes,&h,1);if(e)return e;
 size_t end=get32(h+48),original=get32(h+end-4);
 if(get32(h+8)!=4||!ssx3_replay_payload_valid(original)||FILE_PREFIX+end+8!=bytes)return EILSEQ;
 size_t track=64+original-FILE_PREFIX;
 if(track>end-4||memcmp(h+12,h+64+12,36)||memcmp(h+52,h+64+52,12))return EILSEQ;
 unsigned char *copy=malloc(original);if(!copy)return ENOMEM;
 memcpy(copy,data,FILE_PREFIX);memcpy(copy+FILE_PREFIX,h+64,original-FILE_PREFIX);
 const unsigned char *header=NULL;e=decode_header(copy,original,&header,0);
 if(!e&&get32(header+8)<3)e=ENOTSUP;
 if(!e)e=ssx3_replay_timing_decode(h+track,end-4-track,stream);
 if(e){free(copy);return e;}
 *base=copy;*base_size=original;return 0;
}
static int timed_layout(const unsigned char *h,const struct ssx3_replay_timing_stream *track)
{
 if(!track->checkpoint_count||!get32(h+32))return ENOTSUP;
 if(track->checkpoint_count!=get32(h+12)||get32(h+20)>1||get32(h+24)<get32(h+28))return EILSEQ;
 if(!get32(h+20)&&get32(h+24)!=get32(h+28))return EILSEQ;
 return ssx3_replay_timing_layout(track,get32(h+28));
}
static void header_fields(const unsigned char *p,struct ssx3_replay_file_header *out)
{
 out->frames=get32(p+12);uint32_t v=get32(p+32);memcpy(&out->humans,&v,4);
 v=get32(p+36);memcpy(out->participants,&v,4);v=get32(p+40);memcpy(out->participants+1,&v,4);
}
static int extended_preflight(const void *,size_t,struct ssx3_replay_file_header *);
int ssx3_native_replay_file_admit_extended(const void *data,size_t bytes)
{
 if(!data||!ssx3_replay_payload_valid(bytes)||bytes==SSX3_REPLAY_LEGACY_BYTES)return EINVAL;
 return extended_preflight(data,bytes,NULL);
}
int ssx3_native_replay_file_peek(const void *data,size_t bytes,struct ssx3_replay_file_header *out)
{
 if(!out)return EINVAL;
 if(timed_slot(data,bytes))return extended_preflight(data,bytes,out);
 const unsigned char *p=NULL;int e=decode_header(data,bytes,&p,0);if(e==ENOTSUP)return ssx3_replay_original_file_peek(data,bytes,out);if(e)return e;
 header_fields(p,out);return 0;
}
int ssx3_native_replay_file_capture_close_continue(struct ssx3_native_replay *r,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r)return EINVAL;
 struct ssx3_replay_file_capture *c=r->file_capture;if(!c){out->completed=1;return 0;}out->operation_error=c->error;
 for(unsigned i=0;i<c->count;i++)if(c->loans[i]){if(!c->loans[i]->reference_borrowers)return EINVAL;
  --c->loans[i]->reference_borrowers;c->loans[i]=NULL;}
 free(c->bytes);free(c->programs);free(c->collisions);free(c);r->file_capture=NULL;out->completed=1;return 0;
}
int ssx3_native_replay_file_capture_close(struct ssx3_native_replay *r,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int error=ssx3_native_replay_file_capture_close_continue(r,&out);
 *done=out.completed;return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;
}
static struct ssx3_grid_metadata *current_metadata(struct ssx3_native_gameplay_state *g,unsigned category)
{
 if(!g->wscript_queue->map_process||!g->wscript_queue->map_process->parent)return NULL;
 struct ssx3_grid_metadata_parent *p=&g->wscript_queue->map_process->parent->metadata;
 return p->slots&&category<p->count&&p->slots[category].state==3?p->slots[category].value:NULL;
}
static int program_id(struct ssx3_replay_file_capture *c,const struct ssx3_wscript_program *p,uint32_t *id)
{
 if(!p||!id)return EINVAL;for(size_t i=0;i<c->program_count;i++)if(c->programs[i]==p){*id=(uint32_t)i;return 0;}
 if(c->program_count>=UINT32_MAX)return EOVERFLOW;
 if(c->program_count==c->program_capacity){size_t n=c->program_capacity?c->program_capacity*2:16;if(n<c->program_capacity||n>SIZE_MAX/sizeof *c->programs)return EOVERFLOW;const struct ssx3_wscript_program **list=realloc(c->programs,n*sizeof *list);if(!list)return ENOMEM;c->programs=list;c->program_capacity=n;}
 *id=(uint32_t)c->program_count;c->programs[c->program_count++]=p;return 0;
}
static int collision_id(struct ssx3_replay_file_capture *c,struct ssx3_grid_record12 *definition,uint32_t *id)
{
 if(!definition||!id)return EINVAL;for(size_t i=0;i<c->collision_count;i++)if(c->collisions[i]==definition){*id=(uint32_t)i;return 0;}
 if(c->collision_count>=UINT32_MAX)return EOVERFLOW;
 if(c->collision_count==c->collision_capacity){size_t n=c->collision_capacity?c->collision_capacity*2:8;if(n<c->collision_capacity||n>SIZE_MAX/sizeof *c->collisions)return EOVERFLOW;
  struct ssx3_grid_record12 **list=realloc(c->collisions,n*sizeof *list);if(!list)return ENOMEM;c->collisions=list;c->collision_capacity=n;}
 *id=(uint32_t)c->collision_count;c->collisions[c->collision_count++]=definition;return 0;
}
static struct ssx3_grid_collision_cache *current_collision_cache(struct ssx3_native_gameplay_state *g)
{
 return g->wscript_queue->map_process&&g->wscript_queue->map_process->parent?g->wscript_queue->map_process->parent->grid.world.collision_cache:NULL;
}
int ssx3_native_replay_file_encode(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,void **bytes,size_t *length)
{
 if(!r||!r->constructed||!g||g->replay!=r||!g->players||!g->wscript_queue||!g->process||!g->process->frontend||!g->process->frontend->services||!bytes||!length)return EINVAL;*bytes=NULL;*length=0;
 if(r->physical_writer||r->physical_inputs.pending_active)return EBUSY;
 int timed=r->physical_inputs.count!=0;
 if(timed&&(!r->physical_inputs.checkpoint_count||r->physical_inputs.checkpoint_count!=r->frames.recorded.count||
    r->physical_inputs.read_mask||r->physical_inputs.cursor||r->saved_frame))return ENOTSUP;
 if(r->file_capture)return r->file_capture->error?r->file_capture->error:EBUSY;
 if(r->timeline||r->seek||r->saved_restore||r->control_exit_pending||r->recording_pending||r->recording_frame_error||(r->file_image&&r->file_image->failed)||g->replay_restore_active)return EBUSY;
 if(g->players->human_count<0||g->players->human_count>2)return ERANGE;
 struct ssx3_replay_file_capture *c=calloc(1,sizeof *c);if(!c)return ENOMEM;r->file_capture=c;int e=0;
 for(struct ssx3_replay_frame *f=r->frames.recorded.first;f;f=f->next){if(f==r->saved_frame)continue;
  if(c->count>=10||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!f->payload||!f->bytes||f->bytes>(timed?SSX3_REPLAY_TIMED_FRAME_CAPACITY:FRAME_CAPACITY)||f->bytes>f->capacity||f->reference_borrowers==UINT_MAX){e=EILSEQ;goto fail;}
  if(timed&&f->xbox_fade_records){e=EILSEQ;goto fail;}
  if(timed){e=ssx3_replay_timed_state_validate(f,&r->physical_inputs,c->count);if(e)goto fail;}
  else if(f->timing!=SSX3_FRAME_STANDARD){e=ENOTSUP;goto fail;}
  c->loans[c->count++]=f;++f->reference_borrowers;
  const struct ssx3_replay_frame *dictionary=f->reference_owner?f->reference_owner:f;
  if(dictionary->reference_owner||dictionary->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||dictionary->program_count>UINT32_MAX||(dictionary->program_count&&!dictionary->program_refs)||dictionary->program_count>dictionary->program_capacity){e=EILSEQ;goto fail;}
  for(size_t i=0;i<dictionary->program_count;i++){uint32_t id;e=program_id(c,dictionary->program_refs[i],&id);if(e)goto fail;}
  if(dictionary->collision_count>UINT32_MAX||dictionary->collision_count>dictionary->collision_capacity||(dictionary->collision_count&&!dictionary->collision_refs)){e=EILSEQ;goto fail;}
  for(size_t i=0;i<dictionary->collision_count;i++){uint32_t id;e=collision_id(c,dictionary->collision_refs[i],&id);if(e)goto fail;}}
 if(!c->count){e=ENODATA;goto fail;}c->bytes=calloc(1,SSX3_REPLAY_MAX_BYTES);if(!c->bytes){e=ENOMEM;goto fail;}
 const void *prefix=NULL;size_t prefix_size=0;int native=0;
 if(!ssx3_game_services_encode_state(g->process->frontend->services,&g->process->frontend->frontend_rules,&prefix,&prefix_size,&native)){e=native?native:EIO;goto fail;}
 if(!prefix||prefix_size!=FILE_PREFIX){e=EILSEQ;goto fail;}memcpy(c->bytes,prefix,FILE_PREFIX);
 unsigned char *h=c->bytes+FILE_PREFIX;memcpy(h,"SSX3RP01",8);put32(h+8,3);put32(h+12,c->count);put32(h+16,(uint32_t)r->recording_keyframe_interval);put32(h+20,r->input_capacity_stop);put32(h+24,r->reset_3c4);put32(h+28,r->reset_3c8);put32(h+32,(uint32_t)g->players->human_count);put32(h+36,(uint32_t)g->players->source_20);put32(h+40,(uint32_t)g->players->source_24);put32(h+44,(uint32_t)c->program_count);put32(h+52,1);put32(h+56,2);put32(h+60,(uint32_t)c->collision_count);
 struct writer w={h,SSX3_REPLAY_MAX_BYTES-FILE_PREFIX-8,64,0};
 for(size_t i=0;i<c->program_count;i++){struct ssx3_wscript_program_file_source source;void *code=NULL;size_t code_bytes=0;e=ssx3_wscript_program_export(c->programs[i],&g->wscript_queue->programs,g->wscript_queue->map_process&&g->wscript_queue->map_process->parent?&g->wscript_queue->map_process->parent->metadata:NULL,&source,&code,&code_bytes);if(e)goto fail;
  uint32_t identity=(uint32_t)i;const void *key=ssx3_wscript_program_source_identity(c->programs[i]);for(size_t j=0;j<i;j++)if(ssx3_wscript_program_source_identity(c->programs[j])==key){identity=(uint32_t)j;break;}
  e=write32(&w,source.world_identity);if(!e)e=write32(&w,source.category);if(!e)e=write32(&w,source.offset);if(!e)e=write32(&w,source.active);if(!e)e=write32(&w,identity);if(!e)e=write32(&w,(uint32_t)code_bytes);if(!e)e=write_block(&w,code,code_bytes);free(code);if(e)goto fail;}
 for(size_t i=0;i<c->collision_count;i++){uint32_t selector;const void *body=NULL;size_t size=0;e=ssx3_grid_record12_replay_export(c->collisions[i],&selector,&body,&size);if(e)goto fail;
  if(size>UINT32_MAX){e=EOVERFLOW;goto fail;}e=write32(&w,selector);if(!e)e=write32(&w,(uint32_t)size);if(!e)e=write_block(&w,body,size);if(e)goto fail;}
 for(unsigned i=0;i<c->count;i++){struct ssx3_replay_frame *f=c->loans[i];const struct ssx3_replay_frame *dictionary=f->reference_owner?f->reference_owner:f;e=write32(&w,timed?FRAME_TIMED_TAG:f->xbox_fade_records?FRAME_XBOX_FADE_TAG:FRAME_STANDARD_TAG);if(!e)e=write32(&w,f->bytes);if(!e)e=write32(&w,(uint32_t)f->tick);if(!e)e=write32(&w,(uint32_t)f->sequence);if(!e)e=write32(&w,f->flags);for(unsigned j=0;!e&&j<4;j++)e=write32(&w,(uint32_t)f->offsets[j]);if(!e)e=write32(&w,(uint32_t)dictionary->program_count);
  for(size_t j=0;!e&&j<dictionary->program_count;j++){uint32_t id;e=program_id(c,dictionary->program_refs[j],&id);if(!e)e=write32(&w,id);}if(!e)e=write32(&w,(uint32_t)dictionary->collision_count);
  for(size_t j=0;!e&&j<dictionary->collision_count;j++){uint32_t id;e=collision_id(c,dictionary->collision_refs[j],&id);if(!e)e=write32(&w,id);}if(!e)e=write_block(&w,f->payload,f->bytes);if(e)goto fail;}
 for(unsigned i=0;i<2;i++){struct ssx3_replay_input_channel *ch=NULL;e=ssx3_native_replay_human_channel(r,g,i,&ch);if(e)goto fail;
  uint32_t count=ch?(uint32_t)ch->count:0;if((timed&&count)||count>INPUT_CAPACITY||(count&&!ch->records)){e=EILSEQ;goto fail;}
  unsigned char records[INPUT_CAPACITY*8];for(uint32_t j=0;j<count;j++){if(!(ch->records[j].first&4095u)){e=EILSEQ;goto fail;}put32(records+8*j,ch->records[j].first);put32(records+8*j+4,ch->records[j].second);}
  e=write32(&w,i);if(!e)e=write32(&w,count);if(!e)e=write_block(&w,records,(size_t)count*8);if(e)goto fail;}
 size_t size=0;e=ssx3_native_replay_file_seal(c->bytes,SSX3_REPLAY_MAX_BYTES,w.at,&size);if(e)goto fail;
 if(timed){
  void *slot=NULL;size_t n=0;
  e=timed_layout(h,&r->physical_inputs);if(e)goto fail;
  e=ssx3_native_replay_file_timing_pack(c->bytes,size,&r->physical_inputs,&slot,&n);if(e)goto fail;
  free(c->bytes);c->bytes=slot;size=n;
 }
 if(size!=SSX3_REPLAY_LEGACY_BYTES){e=ssx3_native_replay_file_admit_extended(c->bytes,size);if(e)goto fail;}
 void *trimmed=realloc(c->bytes,size);
 *bytes=trimmed?trimmed:c->bytes;*length=size;c->bytes=NULL;int done=0;e=ssx3_native_replay_file_capture_close(r,&done);if(e||!done){free(*bytes);*bytes=NULL;*length=0;return e?e:EBUSY;}return 0;
fail:c->error=e;return e;
}
static int image_close(struct ssx3_replay_file_image *image)
{
 if(!image)return 0;
 int pending=ssx3_replay_timed_state_close(&image->candidate);if(pending)return pending;
 int original_error=ssx3_replay_original_file_close(&image->original);if(original_error)return original_error;for(unsigned i=0;i<16;i++){int e=ssx3_replay_frame_close(&image->frames[i]);if(e)return e;}
 for(size_t i=0;i<image->program_count;i++)if(image->programs[i]){ssx3_wscript_program_import_release(image->programs[i],image);ssx3_wscript_program_release(image->programs[i]);}
 for(size_t i=0;i<image->collision_count;i++)ssx3_grid_record12_read_release(image->collisions[i]);free(image->collisions);free(image->collision_uses);
 free(image->programs);free(image->program_uses);free(image->program_identities);free(image->input[0]);free(image->input[1]);free(image);return 0;
}
int ssx3_native_replay_file_image_close(struct ssx3_native_replay *r)
{
 if(!r)return EINVAL;if(!r->file_image)return 0;if(r->timeline||r->seek||r->saved_restore)return EBUSY;
 int e=image_close(r->file_image);if(!e)r->file_image=NULL;return e;
}
int ssx3_native_replay_file_capture_pending(const struct ssx3_native_replay *r)
{return r&&r->file_capture&&!r->file_capture->error;}
int ssx3_native_replay_file_playback(const struct ssx3_native_replay *r)
{return r&&r->file_image&&!r->file_image->failed&&r->input_gate_601;}
int ssx3_native_replay_file_publish_pending(const struct ssx3_native_replay *r,int error)
{return r&&r->file_publish_wait&&!r->file_publish_error&&(error==EBUSY||error==EAGAIN);}
struct program_key {uintptr_t key;uint32_t representative;};
static int compare_program_key(const void *a,const void *b)
{
 const struct program_key *x=a,*y=b;
 return (x->key>y->key)-(x->key<y->key);
}
static int check_program_identities(const struct ssx3_replay_file_image *image)
{
 size_t n=image->program_count;
 if(n<2)return 0;
 struct program_key *keys=calloc(n,sizeof *keys);if(!keys)return ENOMEM;
 for(size_t i=0;i<n;i++){
  keys[i].key=(uintptr_t)ssx3_wscript_program_source_identity(image->programs[i]);
  keys[i].representative=image->program_identities[i];
 }
 qsort(keys,n,sizeof *keys,compare_program_key);
 int e=0;
 for(size_t i=1;i<n;i++)if(keys[i-1].key==keys[i].key&&keys[i-1].representative!=keys[i].representative){e=EILSEQ;break;}
 free(keys);return e;
}
static int read_native_image(struct ssx3_replay_file_image *image,const unsigned char *h,
 const struct ssx3_replay_timing_stream *track,struct ssx3_native_gameplay_state *g,struct ssx3_grid_collision_cache *cache)
{
 size_t count=get32(h+44);int e=0;
 image->programs=count?calloc(count,sizeof *image->programs):NULL;image->program_uses=count?calloc(count,sizeof *image->program_uses):NULL;image->program_identities=count?calloc(count,sizeof *image->program_identities):NULL;if(count&&(!image->programs||!image->program_uses||!image->program_identities)){e=ENOMEM;goto fail;}
 unsigned version=get32(h+8);struct reader q={h,get32(h+48),64,0};
 for(size_t i=0;i<count;i++){struct ssx3_wscript_program_file_source source;uint32_t n,identity=(uint32_t)i;e=read32(&q,&source.world_identity);if(!e)e=read32(&q,&source.category);if(!e)e=read32(&q,&source.offset);if(!e)e=read32(&q,&source.active);if(!e&&version>=2)e=read32(&q,&identity);if(!e)e=read32(&q,&n);if(e)goto fail;if(identity>i||n<16||n>EXPANSION_LIMIT-q.expanded||q.at>q.size||q.size-q.at<12){e=EILSEQ;goto fail;}uint32_t stored=get32(q.bytes+q.at),codec=get32(q.bytes+q.at+8);if(stored>q.size-q.at-12||(codec==0&&stored!=n)||(codec==1&&(uint64_t)n>(uint64_t)stored*257u)||codec>1){e=EILSEQ;goto fail;}
  void *code=malloc(n);if(!code){e=ENOMEM;goto fail;}e=read_block(&q,code,n);if(!e)e=ssx3_wscript_program_catalog_import(image->catalog,&source,code,n,image,g?current_metadata(g,source.category):NULL,&image->programs[i]);free(code);if(e)goto fail;
  if(!ssx3_wscript_program_retain(image->programs[i])){e=EOVERFLOW;image->programs[i]=NULL;goto fail;}image->program_count++;
  image->program_identities[i]=identity==(uint32_t)i?identity:image->program_identities[identity];
  if(version>=2){e=ssx3_wscript_program_import_identity(image->programs[i],image->programs[identity],image);if(e)goto fail;}}
 if(version>=2){e=check_program_identities(image);if(e)goto fail;}
 if(version>=3){size_t n=get32(h+60);image->collisions=n?calloc(n,sizeof *image->collisions):NULL;image->collision_uses=n?calloc(n,sizeof *image->collision_uses):NULL;if(n&&(!image->collisions||!image->collision_uses)){e=ENOMEM;goto fail;}
  for(size_t i=0;i<n;i++){uint32_t selector,raw;e=read32(&q,&selector);if(!e)e=read32(&q,&raw);if(e)goto fail;
   if(raw<16||raw>EXPANSION_LIMIT-q.expanded||q.at>q.size||q.size-q.at<12){e=EILSEQ;goto fail;}uint32_t stored=get32(q.bytes+q.at),codec=get32(q.bytes+q.at+8);
   if(stored>q.size-q.at-12||(codec==0&&stored!=raw)||(codec==1&&(uint64_t)raw>(uint64_t)stored*257u)||codec>1){e=EILSEQ;goto fail;}
   void *body=malloc(raw);if(!body){e=ENOMEM;goto fail;}e=read_block(&q,body,raw);if(!e)e=ssx3_grid_record12_replay_import(&image->collisions[i],cache,selector,body,raw);free(body);if(e)goto fail;image->collision_count++;}}
 for(unsigned i=0;i<image->frame_count;i++){uint32_t magic,n,word,refs;struct ssx3_replay_frame *f=&image->frames[i];e=read32(&q,&magic);if(!e)e=read32(&q,&n);if(e)goto fail;if((track?magic!=FRAME_TIMED_TAG:magic!=FRAME_STANDARD_TAG&&magic!=FRAME_XBOX_FADE_TAG)||!n||n>(track?SSX3_REPLAY_TIMED_FRAME_CAPACITY:FRAME_CAPACITY)){e=EILSEQ;goto fail;}
  e=ssx3_replay_frame_allocate(f,track?SSX3_REPLAY_TIMED_FRAME_CAPACITY:FRAME_CAPACITY);if(e)goto fail;f->encoding=SSX3_REPLAY_FRAME_NATIVE_V1;f->timing=track?SSX3_FRAME_SPLIT:SSX3_FRAME_STANDARD;f->xbox_fade_records=magic==FRAME_XBOX_FADE_TAG;
  e=read32(&q,&word);if(!e)memcpy(&f->tick,&word,4);if(!e)e=read32(&q,&word);if(!e)memcpy(&f->sequence,&word,4);if(!e)e=read32(&q,&f->flags);for(unsigned j=0;!e&&j<4;j++){e=read32(&q,&word);if(!e)memcpy(f->offsets+j,&word,4);}if(!e)e=read32(&q,&refs);if(e)goto fail;
  if(refs>count||refs>(q.size-q.at)/4){e=EILSEQ;goto fail;}for(uint32_t j=0;j<refs;j++){uint32_t id,local;e=read32(&q,&id);if(e)goto fail;if(id>=count){e=EILSEQ;goto fail;}++image->program_uses[id];e=ssx3_replay_frame_program_id(f,image->programs[id],&local);if(e)goto fail;if(local!=j+1u){e=EILSEQ;goto fail;}}
  if(version>=3){uint32_t collision_refs;e=read32(&q,&collision_refs);if(e)goto fail;if(collision_refs>image->collision_count||q.at>q.size||collision_refs>(q.size-q.at)/4){e=EILSEQ;goto fail;}
   for(uint32_t j=0;j<collision_refs;j++){uint32_t id,local;e=read32(&q,&id);if(e)goto fail;if(id>=image->collision_count){e=EILSEQ;goto fail;}++image->collision_uses[id];e=ssx3_replay_frame_collision_id(f,image->collisions[id],&local);if(e)goto fail;if(local!=j+1u){e=EILSEQ;goto fail;}}}
  e=read_block(&q,f->payload,n);if(e)goto fail;f->bytes=n;f->write_cursor=f->payload+n;f->read_cursor=f->payload;if(i&&f->tick<image->frames[i-1].tick){e=EILSEQ;goto fail;}}
 for(unsigned i=0;i<2;i++){uint32_t slot,n;e=read32(&q,&slot);if(!e)e=read32(&q,&n);if(e)goto fail;if(slot!=i||(track&&n)||n>INPUT_CAPACITY||(i>=get32(h+32)&&n)){e=EILSEQ;goto fail;}image->counts[i]=n;
  unsigned char records[INPUT_CAPACITY*8];e=read_block(&q,records,(size_t)n*8);if(e)goto fail;if(n){image->input[i]=malloc((size_t)n*sizeof *image->input[i]);if(!image->input[i]){e=ENOMEM;goto fail;}for(uint32_t j=0;j<n;j++){image->input[i][j].first=get32(records+8*j);image->input[i][j].second=get32(records+8*j+4);if(!(image->input[i][j].first&4095u)){e=EILSEQ;goto fail;}}}}
 for(size_t i=0;i<count;i++)if(!image->program_uses[i]){e=EILSEQ;goto fail;}
 for(size_t i=0;i<image->collision_count;i++)if(!image->collision_uses[i]){e=EILSEQ;goto fail;}
 if(q.at!=q.size||get32(h+20)>1){e=EILSEQ;goto fail;}
 struct ssx3_player_replay_bindings riders={.humans=get32(h+32)};
 if(track){
  const unsigned char *state=h-FILE_PREFIX;
  if(get32(state+13*4)!=riders.humans||!riders.humans||riders.humans>2)return EILSEQ;
  for(unsigned i=0;i<riders.humans;i++){
   uint32_t slot=get32(state+4*i);if(slot>=6)return EILSEQ;
   const unsigned char *selection=state+0x4c+32*slot;
   riders.ports[i]=get32(selection+12);
   if(riders.ports[i]>=4||selection[20]>=10||selection[22]>=2)return EILSEQ;
  }
  for(unsigned i=0;i<image->frame_count;i++){
   e=ssx3_replay_timed_state_validate(&image->frames[i],track,i);if(e)goto fail;
   e=ssx3_replay_timed_state_open(&image->candidate,&image->frames[i],track,1,cache);if(e)goto fail;
   const struct ssx3_replay_timed_state *candidate=image->candidate;
   if(candidate->cursor!=track->checkpoints[i].index+1||!candidate->grid.bodies||
      candidate->frame.tick!=image->frames[i].tick||candidate->frame.timing!=SSX3_FRAME_ASSEMBLED){e=EILSEQ;goto fail;}
   e=ssx3_player_ai_timing_roster(candidate->ai,candidate->ai_size,&candidate->step,&candidate->image,&riders);if(e)goto fail;
   if(g){
    e=ssx3_replay_timed_state_check_players(g,image->candidate);
    if(e==EBUSY||e==EAGAIN)g->replay->file_publish_wait=1;
    if(e)goto fail;
   }
   e=ssx3_replay_timed_state_close(&image->candidate);if(e)goto fail;
  }
 }
 for(size_t i=0;i<image->program_count;i++){
  e=ssx3_wscript_program_import_admit(image->programs[i],image);if(e)goto fail;
 }
fail:return e;
}
static int extended_preflight(const void *data,size_t bytes,struct ssx3_replay_file_header *out)
{
 struct ssx3_replay_timing_stream track={0};size_t size=0;void *base=NULL;
 struct ssx3_wscript_program_catalog catalog={0};
 struct ssx3_grid_collision_cache cache={0};
 struct ssx3_replay_file_image *image=NULL;
 const unsigned char *h=NULL;int e=0;
 if(timed_slot(data,bytes)){
  e=ssx3_native_replay_file_timing_open(data,bytes,&track,&base,&size);if(e)return e;
  h=(const unsigned char *)base+FILE_PREFIX;
  e=timed_layout(h,&track);if(e)goto done;
 }else{
  e=decode_header(data,bytes,&h,0);if(e)return e;
  if(!get32(h+32))return EILSEQ;
 }
 e=ssx3_grid_collision_cache_open(&cache);if(e)goto done;
 image=calloc(1,sizeof *image);if(!image){e=ENOMEM;goto done;}
 image->catalog=&catalog;image->frame_count=get32(h+12);
 e=read_native_image(image,h,base?&track:NULL,NULL,&cache);
done:
 {
  int closed=image_close(image);if(!e)e=closed;
  ssx3_wscript_program_catalog_close(&catalog);
  closed=ssx3_grid_collision_cache_close(&cache);if(!e)e=closed;
 }
 if(!e&&out)header_fields(h,out);
 free(base);ssx3_replay_timing_close(&track);return e;
}
static int publish_failure(struct ssx3_native_replay *r,int e)
{r->file_publish_wait=0;r->file_publish_error=e;return e;}
static int publish(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,const void *bytes,size_t size,int *accepted,
 struct ssx3_replay_timing_stream *track)
{
 if(!r||!r->constructed||!g||g->replay!=r||!g->players||!g->wscript_queue||!accepted)return EINVAL;*accepted=0;
 r->file_publish_wait=0;if(r->file_publish_error)return r->file_publish_error;
 if(r->physical_writer||r->physical_inputs.pending_active||r->physical_inputs.read_mask){r->file_publish_wait=1;return EBUSY;}
 if(r->physical_inputs.count||r->timed_request||r->timed_position)return publish_failure(r,ENOTSUP);
 if(track&&(r->state==14||r->state==15||r->saved_frame||g->schedule.active||g->schedule.starting||
    g->schedule.aborting||g->schedule.releasing||g->players->domain_timing.owner||g->update_frame.handoff_generation||
    g->replay_restore_damaged))return publish_failure(r,ENOTSUP);
 if(track&&(!track->checkpoint_count||track->checkpoint_count>SSX3_INPUT_CHECKPOINTS))return publish_failure(r,ENOTSUP);
 const unsigned char *h=NULL;struct ssx3_replay_file_header file_header;int e=decode_header(bytes,size,&h,0),original=0;
 if(e==ENOTSUP){e=ssx3_replay_original_file_peek(bytes,size,&file_header);if(!e){original=1;h=(const unsigned char *)bytes+FILE_PREFIX;}}else if(!e)e=ssx3_native_replay_file_peek(bytes,size,&file_header);if(e)return publish_failure(r,e);
 if(r->file_image)return publish_failure(r,EBUSY);
 if(r->recording_load_error)return publish_failure(r,r->recording_load_error);
 if(r->recording_frame_error)return publish_failure(r,r->recording_frame_error);
 if(r->file_capture&&r->file_capture->error)return publish_failure(r,r->file_capture->error);if(r->timeline&&r->timeline->error)return publish_failure(r,r->timeline->error);if(r->seek&&r->seek->error)return publish_failure(r,r->seek->error);if(r->saved_restore&&r->saved_restore->error)return publish_failure(r,r->saved_restore->error);
 if(r->file_capture||r->timeline||r->seek||r->saved_restore||r->recording_pending||r->control_exit_pending||g->replay_restore_active){r->file_publish_wait=1;return EBUSY;}
 if(!r->recording_initialized||r->frames.frame_count!=10)return publish_failure(r,ENODATA);
 e=ssx3_replay_frames_can_close(&r->frames);if(e){if(e==EBUSY||e==EAGAIN){r->file_publish_wait=1;return e;}return publish_failure(r,e);}
 if(track&&(original||file_header.frames!=track->checkpoint_count))return publish_failure(r,EILSEQ);
 if(track){e=timed_layout(h,track);if(e)return publish_failure(r,e);}
 if(file_header.humans!=g->players->human_count||file_header.participants[0]!=g->players->source_20||file_header.participants[1]!=g->players->source_24)return publish_failure(r,EILSEQ);
 struct ssx3_replay_file_image *image=calloc(1,sizeof *image);if(!image)return publish_failure(r,ENOMEM);image->catalog=&g->wscript_queue->programs;image->frame_count=file_header.frames;
 if(original){e=ssx3_replay_original_file_open(&image->original,bytes,size);if(e)goto fail;
  for(unsigned i=0;i<image->frame_count;i++){e=ssx3_replay_frame_allocate(&image->frames[i],FRAME_CAPACITY);if(!e)e=ssx3_replay_original_frame(g,&image->original->frames[i],&image->frames[i]);if(e)goto fail;}
  for(unsigned i=0;i<2;i++){image->counts[i]=image->original->counts[i];image->input[i]=image->original->inputs[i];image->original->inputs[i]=NULL;}
  e=ssx3_replay_original_file_close(&image->original);if(e)goto fail;goto parsed;}
 e=read_native_image(image,h,track,g,current_collision_cache(g));if(e)goto fail;
parsed:;
 struct ssx3_replay_input_channel *channels[2]={NULL,NULL};for(unsigned i=0;i<2;i++){e=ssx3_native_replay_human_channel(r,g,i,&channels[i]);if(e)goto fail;if(channels[i]&&!channels[i]->records){e=ENODATA;goto fail;}}
 e=ssx3_native_replay_reset_recording(r,g->players->human_count);if(e)goto fail;
 ssx3_replay_frame_list_reset(&r->frames.recorded);ssx3_replay_frame_list_reset(&r->frames.available);
 for(int32_t i=0;i<r->frames.frame_count;i++){if((uint32_t)i<image->frame_count){e=ssx3_replay_frame_close(&r->frames.frame[i]);if(e)goto committed_fail;r->frames.frame[i]=image->frames[i];ssx3_replay_frame_initialize(&image->frames[i]);ssx3_replay_frame_list_append(&r->frames.recorded,&r->frames.frame[i]);}else ssx3_replay_frame_list_append(&r->frames.available,&r->frames.frame[i]);}
 for(unsigned i=0;i<2;i++)if(channels[i]){struct ssx3_replay_input_channel *ch=channels[i];if(image->counts[i])memcpy(ch->records,image->input[i],image->counts[i]*sizeof *ch->records);ch->count=(int32_t)image->counts[i];ch->cursor=ch->remaining=0;}
 for(size_t i=0;i<image->program_count;i++){e=ssx3_wscript_program_import_publish(image->programs[i],image);if(e)goto committed_fail;}
 if(track){
  r->physical_inputs=*track;*track=(struct ssx3_replay_timing_stream){0};
  r->physical_generation=0;
 }
 uint32_t interval=get32(h+(original?8:16));memcpy(&r->recording_keyframe_interval,&interval,4);r->input_gate_601=1;r->input_capacity_stop=(uint8_t)get32(h+(original?12:20));r->reset_3c4=get32(h+(original?16:24));r->reset_3c8=get32(h+(original?20:28));r->state=8;r->reset_608=1;r->file_image=image;*accepted=1;return 0;
committed_fail:image->error=e;image->failed=1;r->file_image=image;g->replay_restore_damaged=1;return publish_failure(r,e);
fail:{
 int close=image_close(image);
 if(close){image->error=e?e:close;image->failed=1;r->file_image=image;}
 else if(r->file_publish_wait)return e;
 return publish_failure(r,e?e:close);
}
}

int ssx3_native_replay_file_publish(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,const void *bytes,size_t size,int *accepted)
{
 if(!timed_slot(bytes,size))return publish(r,g,bytes,size,accepted,NULL);
 if(!r||!r->constructed||!g||g->replay!=r||!g->players||!g->wscript_queue||!accepted)return EINVAL;
 *accepted=0;if(r->file_publish_error)return r->file_publish_error;
 struct ssx3_replay_timing_stream track={0};size_t n=0;void *base=NULL;
 int e=ssx3_native_replay_file_timing_open(bytes,size,&track,&base,&n);
 if(!e)e=publish(r,g,base,n,accepted,&track);
 else e=publish_failure(r,e);
 free(base);ssx3_replay_timing_close(&track);return e;
}
