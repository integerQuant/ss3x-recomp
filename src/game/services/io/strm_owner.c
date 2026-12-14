#define _POSIX_C_SOURCE 200809L
#include "platform/common/aligned.h"
#include "services/io/strm_owner.h"
#include "services/io/scene_backing.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* These are the source parser (1776B0) and queued-file advance (1778E0).
 * They operate on the same real owner; neither fabricates a completion. */
int ssx3_native_strm_advance_file(struct ssx3_native_strm *);

static void cleanup_failure(struct ssx3_native_strm *owner,int error)
{if(error){int expected=0;atomic_compare_exchange_strong(&owner->cleanup_error,&expected,error);}}
static char *copy_path(const char *path)
{size_t n=strlen(path)+1;char *copy=malloc(n);if(copy)memcpy(copy,path,n);return copy;}

static uint32_t load_le32(const uint8_t *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int32_t signed_bits(uint32_t bits)
{int32_t value;memcpy(&value,&bits,sizeof value);return value;}

static void reclaim_files(struct ssx3_native_strm *owner)
{
 while(owner->first_file&&owner->first_file!=owner->current_file&&
       owner->first_file->completed&&!owner->first_file->segment_refs&&!owner->first_file->external_refs){
  struct ssx3_native_strm_file_entry *entry=owner->first_file;
  owner->first_file=entry->next;if(owner->last_file==entry)owner->last_file=NULL;
  owner->file_count--;ssx3_scene_backing_release(&entry->memory);free(entry->path);free(entry);
 }
}

/* Reclaim only the oldest consecutive returned spans. Later returned
 * segments cannot make the ring reusable ahead of a live earlier reader. */
static void reclaim(struct ssx3_native_strm *owner)
{
 while(owner->first_segment&&owner->first_segment->returned){
  struct ssx3_native_strm_segment *segment=owner->first_segment;
  size_t offset=(size_t)(segment->bytes-owner->ring);
  owner->free_at=offset+segment->extent;
  if(owner->free_at==owner->ring_size)owner->free_at=0;
  owner->first_segment=segment->next;
  if(!owner->first_segment)owner->last_segment=NULL;
  if(segment->file){segment->file->segment_refs--;segment->file=NULL;}
  segment->reclaimed=true;if(!segment->pins)free(segment);
 }
 reclaim_files(owner);
}

/* 1776B0: read complete chunk headers in source order, select the first
 * matching route and retain its ring segment until the real reader returns
 * it. A high length byte is the source's end-marker representation. */
int ssx3_native_strm_parse(struct ssx3_native_strm *owner,bool *stop)
{
 if(!owner||!stop)return EINVAL;*stop=false;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 if(owner->stopping||owner->retirement_kind){pthread_mutex_unlock(&owner->lock);return 0;}
 if(owner->calls==UINT_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
 struct ssx3_native_strm_file_entry *file=owner->current_file;
 if(!file){pthread_mutex_unlock(&owner->lock);return EINVAL;}
 if(file->segment_refs==SIZE_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
 file->segment_refs++;
 owner->calls++;
 while(owner->read_at>=owner->parse_at&&owner->read_at-owner->parse_at>=8){
  if(owner->stopping||file->canceled)break;
  uint8_t *bytes=owner->ring+owner->parse_at;
  uint32_t tag=load_le32(bytes),length_word=load_le32(bytes+4);
  size_t extent=length_word;
  if(length_word&UINT32_C(0xff000000)){tag=file->stop_tag;extent=8;}
  if(extent<8){error=EINVAL;break;}
  if(extent>owner->read_at-owner->parse_at)break;
  bool end=tag==file->stop_tag;
  if(end){size_t pad=(128-(owner->parse_at+extent)%128)%128;
   if(pad>owner->ring_size-owner->parse_at-extent){error=EINVAL;break;}extent+=pad;}
  struct ssx3_native_strm_segment *segment=calloc(1,sizeof(*segment));
  if(!segment){error=ENOMEM;break;}
  if(owner->segment_pins==SIZE_MAX||file->segment_refs==SIZE_MAX){free(segment);error=EOVERFLOW;break;}
  segment->owner=owner;segment->file=file;
  if(segment->file)segment->file->segment_refs++;
  segment->bytes=bytes;segment->extent=extent;segment->tag=tag;
  unsigned route=0;while(route<owner->route_count&&
   (tag&owner->routes[route].mask)!=owner->routes[route].value)route++;
  if(owner->last_segment)owner->last_segment->next=segment;else owner->first_segment=segment;
  owner->last_segment=segment;
  if(route==owner->route_count||owner->routes[route].target<0){segment->tag=UINT32_MAX-1u;segment->returned=true;}
  else {struct ssx3_native_strm_route *r=&owner->routes[owner->routes[route].target-1];
   if(r->last)r->last->route_next=segment;else r->first=segment;r->last=segment;
   uint32_t previous=owner->produced;owner->produced+=(uint32_t)extent;
   if(signed_bits(previous)<signed_bits(owner->threshold)&&signed_bits(owner->produced)>=signed_bits(owner->threshold))owner->boosted=false;}
  /* The parser compares the live tag after dropping the routing lock. Its
   * local loan preserves the segment if a consumer returns it in between. */
  segment->pins++;owner->segment_pins++;
  owner->parse_at+=extent;reclaim(owner);
  error=pthread_mutex_unlock(&owner->lock);if(error)return error;
  error=pthread_mutex_lock(&owner->lock);if(error)return error;
  bool live_end=segment->tag==file->stop_tag;
  segment->pins--;owner->segment_pins--;
  if(segment->reclaimed&&!segment->pins)free(segment);
  if(live_end){*stop=true;break;}
 }
 file->segment_refs--;reclaim_files(owner);
 owner->calls--;pthread_cond_broadcast(&owner->changed);
 int unlock_error=pthread_mutex_unlock(&owner->lock);
 return error?error:unlock_error;
}

/* 1781D0's file-backed branch. Unparsed bytes may move to the start of the
 * ring; handed-out segment bytes never move. A returned native padding span
 * records the wrap until earlier segment loans have actually returned. */
int ssx3_native_strm_fill(struct ssx3_native_strm *owner)
{
 if(!owner)return EINVAL;
 int error;
retry:
 error=pthread_mutex_lock(&owner->lock);if(error)return error;
 if(owner->stopping||owner->retirement_kind||owner->active||owner->orphan){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 if(owner->native_error){error=owner->native_error;pthread_mutex_unlock(&owner->lock);return error;}
 if(owner->current_file&&owner->current_file->canceled){
  owner->read_at=owner->parse_at;pthread_mutex_unlock(&owner->lock);
  return ssx3_native_strm_advance_file(owner);
 }
 if(!owner->ring||(!owner->file&&(!owner->current_file||!owner->current_file->memory))||owner->ring_size<128||!owner->min_read||
    owner->parse_at>owner->read_at||owner->read_at>owner->ring_size||owner->free_at>owner->ring_size){
  pthread_mutex_unlock(&owner->lock);return EINVAL;
 }
 reclaim(owner);
 size_t available=0;
 if(owner->free_at>owner->read_at){
  size_t gap=owner->free_at-owner->read_at;
  if(gap>129)available=gap-129;
 }else{
  size_t tail=owner->ring_size-owner->read_at;
  if(tail>128)available=tail-128;
  if(available<owner->min_read){
   size_t unread=owner->read_at-owner->parse_at;
   if(owner->free_at<=128||owner->free_at-128<=unread){owner->state=2;pthread_mutex_unlock(&owner->lock);return 0;}
   size_t alignment=(128-(unread&127u))&127u;
   if(alignment>owner->free_at||unread>=owner->free_at-alignment){owner->state=2;pthread_mutex_unlock(&owner->lock);return 0;}
   bool had_segments=owner->first_segment!=NULL;
   struct ssx3_native_strm_segment *padding=NULL;
   size_t old_parse=owner->parse_at;
   if(had_segments&&old_parse<owner->ring_size){
    padding=calloc(1,sizeof(*padding));
    if(!padding){pthread_mutex_unlock(&owner->lock);return ENOMEM;}
    if(owner->current_file&&owner->current_file->segment_refs==SIZE_MAX){free(padding);pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
    padding->owner=owner;padding->file=owner->current_file;
    if(padding->file)padding->file->segment_refs++;
    padding->bytes=owner->ring+old_parse;
    padding->extent=owner->ring_size-old_parse;padding->returned=true;
   }
   memmove(owner->ring+alignment,owner->ring+old_parse,unread);
   if(padding){owner->last_segment->next=padding;owner->last_segment=padding;}
   owner->parse_at=alignment;owner->read_at=alignment+unread;
   if(!had_segments)owner->free_at=alignment;
   if(owner->free_at>owner->read_at)available=owner->free_at-owner->read_at-1;
   else {size_t space=owner->ring_size-owner->read_at;available=space>128?space-128:0;}
  }
 }
 if(available<owner->min_read){owner->state=2;pthread_mutex_unlock(&owner->lock);return 0;}
 if(owner->current_file&&owner->current_file->memory){
  struct ssx3_native_strm_file_entry *entry=owner->current_file;
  size_t remaining=entry->memory_size-entry->memory_cursor;
  size_t count=remaining<available?remaining:available;
  const uint8_t *source=(const uint8_t *)ssx3_scene_backing_data(entry->memory)+entry->memory_offset+entry->memory_cursor;
  if(owner->calls==UINT_MAX||entry->segment_refs==SIZE_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
  entry->segment_refs++;
  memcpy(owner->ring+owner->read_at,source,count);
  entry->memory_cursor+=count;owner->read_at+=count;owner->state=1;
  bool end=entry->memory_cursor==entry->memory_size;
  owner->calls++;error=pthread_mutex_unlock(&owner->lock);if(error)return error;
  bool stop=false;int operation=ssx3_native_strm_parse(owner,&stop);
  int lock_error=pthread_mutex_lock(&owner->lock);if(lock_error)return lock_error;
  bool still_current=owner->current_file==entry;
  entry->segment_refs--;owner->calls--;reclaim_files(owner);pthread_cond_broadcast(&owner->changed);
  error=pthread_mutex_unlock(&owner->lock);if(operation)return operation;if(error)return error;
  if(!still_current)return 0;
  if(end||stop)return ssx3_native_strm_advance_file(owner);
  goto retry;
 }
 uint8_t *destination=owner->ring+owner->read_at;
 int32_t offset=owner->file_at;unsigned char priority=owner->priority;
 if(owner->calls==UINT_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
 owner->inflight_bytes=available;owner->state=1;owner->calls++;
 error=pthread_mutex_unlock(&owner->lock);if(error)return error;
 int submitted=ssx3_native_strm_submit_read(owner,offset,destination,available,priority);
 error=pthread_mutex_lock(&owner->lock);if(error)return error;
 owner->calls--;pthread_cond_broadcast(&owner->changed);
 error=pthread_mutex_unlock(&owner->lock);return submitted?submitted:error;
}

static void strm_failure(struct ssx3_native_strm *owner,struct ssx3_native_file_result result)
{
 pthread_mutex_lock(&owner->lock);
 if(owner->failure.status==SSX3_NATIVE_FILE_OK&&!owner->failure.native_error)owner->failure=result;
 if(!owner->native_error)owner->native_error=result.native_error?result.native_error:EIO;
 pthread_cond_broadcast(&owner->changed);pthread_mutex_unlock(&owner->lock);
}

void ssx3_native_strm_io_failure(struct ssx3_native_strm *owner,enum ssx3_native_file_job job,struct ssx3_native_file_result result,bool cleanup)
{
 if(!cleanup){strm_failure(owner,result);return;}
 int error=result.native_error?result.native_error:result.status==SSX3_NATIVE_FILE_OK?0:EIO;
 pthread_mutex_lock(&owner->lock);
 if(error){int expected=0;if(atomic_compare_exchange_strong(&owner->cleanup_error,&expected,error))owner->cleanup_failure=result;}
 if(error)owner->pending_error=error;
 pthread_cond_broadcast(&owner->changed);pthread_mutex_unlock(&owner->lock);(void)job;
}
static void retirement_snapshot(struct ssx3_native_strm *owner,struct ssx3_native_strm_retirement *out)
{out->operation_error=owner->native_error;out->cleanup_error=owner->cleanup_error;out->pending_io=owner->active||owner->orphan||owner->joining||owner->callbacks||owner->launchers;}
int ssx3_native_strm_retirement_status(struct ssx3_native_strm *owner,struct ssx3_native_strm_retirement *out)
{
 if(!owner||!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;retirement_snapshot(owner,out);return pthread_mutex_unlock(&owner->lock);
}
/* OPEN/READ/CLOSE results are delivered only by the real native file actor.
 * 178100 parses completed bytes before deciding whether to advance the file
 * queue or submit the next read. The request has already been retired. */
void ssx3_native_strm_file_completed(struct ssx3_native_strm *owner,enum ssx3_native_file_job job,struct ssx3_native_file_result result,bool cleanup,int worker_error)
{
 if(job==SSX3_NATIVE_FILE_OPEN){
  char *path=NULL;
  pthread_mutex_lock(&owner->lock);
  if(result.file&&result.status==SSX3_NATIVE_FILE_OK&&owner->pending_path)path=copy_path(owner->pending_path);
  owner->file=result.file;
  if(path){free(owner->open_path);owner->open_path=path;}
  pthread_mutex_unlock(&owner->lock);
  if(result.file&&result.status==SSX3_NATIVE_FILE_OK&&!path){
   strm_failure(owner,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=ENOMEM});return;
  }
 }
 /* The I/O owner clears a CLOSE handle only when real retirement consumed
  * it. A late native error must not retain an already freed file pointer. */
 if(result.status!=SSX3_NATIVE_FILE_OK||result.native_error)ssx3_native_strm_io_failure(owner,job,result,cleanup);
 if(worker_error){struct ssx3_native_file_result infrastructure=result;infrastructure.native_error=worker_error;ssx3_native_strm_io_failure(owner,job,infrastructure,false);}
 if(result.status!=SSX3_NATIVE_FILE_OK||result.native_error||worker_error)return;
 pthread_mutex_lock(&owner->lock);bool stopping=owner->stopping||owner->retirement_kind;
 bool canceled=owner->current_file&&owner->current_file->canceled;
 pthread_mutex_unlock(&owner->lock);
 if(stopping&&job!=SSX3_NATIVE_FILE_READ)return;
 /* The completed OPEN/CLOSE/READ remains a genuine file result. Once the
  * matching file was canceled, discard its unparsed bytes and advance only
  * after that real callback has retired the request. */
 if(canceled){
  pthread_mutex_lock(&owner->lock);owner->read_at=owner->parse_at;pthread_mutex_unlock(&owner->lock);
  int e=ssx3_native_strm_advance_file(owner);
  if(e)strm_failure(owner,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=e});
  return;
 }
 int error=0;
 if(job==SSX3_NATIVE_FILE_OPEN){
  if(!result.file)error=EIO;else error=ssx3_native_strm_fill(owner);
 }else if(job==SSX3_NATIVE_FILE_CLOSE){
  const char *path;unsigned char priority;
  pthread_mutex_lock(&owner->lock);path=owner->stopping?NULL:owner->pending_path;priority=owner->priority;pthread_mutex_unlock(&owner->lock);
  if(path)error=ssx3_native_strm_submit_open(owner,path,priority);
 }else if(job==SSX3_NATIVE_FILE_READ){
  bool stop=false,short_read=false;
  pthread_mutex_lock(&owner->lock);
  if(result.transferred>owner->inflight_bytes||owner->read_at>owner->ring_size||
     result.transferred>owner->ring_size-owner->read_at)error=EOVERFLOW;
  else {uint32_t bits;memcpy(&bits,&owner->file_at,sizeof bits);
        bits+=(uint32_t)result.transferred;memcpy(&owner->file_at,&bits,sizeof bits);
        owner->read_at+=result.transferred;
        short_read=result.transferred<owner->inflight_bytes;}
  pthread_mutex_unlock(&owner->lock);
  if(stopping){if(error)strm_failure(owner,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error});return;}
  if(!error)error=ssx3_native_strm_parse(owner,&stop);
  if(!error){
   pthread_mutex_lock(&owner->lock);canceled=owner->current_file&&owner->current_file->canceled;
   if(canceled)owner->read_at=owner->parse_at;pthread_mutex_unlock(&owner->lock);
   if(short_read||stop||canceled)error=ssx3_native_strm_advance_file(owner);
   else {pthread_mutex_lock(&owner->lock);owner->priority=(unsigned char)(owner->boost_priority-1u);
    pthread_mutex_unlock(&owner->lock);error=ssx3_native_strm_fill(owner);}
  }
 }
 if(error)strm_failure(owner,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error});
}

/* 178490: return the actual ring allocation, then resume the existing read
 * only if the producer had stopped for ring capacity. The caller must retain
 * the owner through this call and any resulting file operation. */
static int segment_return_continue(struct ssx3_native_strm_segment *segment,struct ssx3_native_strm_retirement *out,int legacy)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!segment||!segment->owner)return EINVAL;struct ssx3_native_strm *owner=segment->owner;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;retirement_snapshot(owner,out);out->cleanup_error=0;
 if(segment->returned){out->completed=1;int unlock=pthread_mutex_unlock(&owner->lock);out->cleanup_error=unlock;cleanup_failure(owner,unlock);return unlock;}
 if(!segment->handed_out){pthread_mutex_unlock(&owner->lock);return EINVAL;}
 if(owner->calls==UINT_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
 segment->tag=UINT32_MAX-1u;segment->returned=true;out->completed=1;
 uint32_t previous=owner->produced;owner->produced-=(uint32_t)segment->extent;
 bool boost=signed_bits(previous)>=signed_bits(owner->threshold)&&signed_bits(owner->produced)<signed_bits(owner->threshold);
 owner->calls++;error=pthread_mutex_unlock(&owner->lock);if(error){out->cleanup_error=error;cleanup_failure(owner,error);return error;}
 if(boost)error=ssx3_native_strm_enable_boost(owner);
 if(error)out->cleanup_error=error;
 int state_error=pthread_mutex_lock(&owner->lock);if(state_error){if(!out->cleanup_error)out->cleanup_error=state_error;cleanup_failure(owner,out->cleanup_error);return state_error;}
 bool resume=owner->state==2&&!owner->stopping&&!owner->retirement_kind;
 if(resume){owner->state=1;owner->priority=owner->boosted?owner->boost_priority:owner->normal_priority;}
 state_error=pthread_mutex_unlock(&owner->lock);if(state_error){if(!out->cleanup_error)out->cleanup_error=state_error;cleanup_failure(owner,out->cleanup_error);return state_error;}
 int operation=0;if(resume){operation=ssx3_native_strm_fill(owner);if(operation)strm_failure(owner,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=operation});}
 if(legacy&&error)strm_failure(owner,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=error});
 int lock_error=pthread_mutex_lock(&owner->lock);if(lock_error){if(!out->cleanup_error)out->cleanup_error=lock_error;cleanup_failure(owner,out->cleanup_error);return lock_error;}
 out->operation_error=owner->native_error;owner->calls--;reclaim(owner);pthread_cond_broadcast(&owner->changed);
 int unlock=pthread_mutex_unlock(&owner->lock);if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;cleanup_failure(owner,out->cleanup_error);
 return legacy?error?error:operation?operation:unlock:out->cleanup_error;
}
int ssx3_native_strm_segment_return_continue(struct ssx3_native_strm_segment *segment,struct ssx3_native_strm_retirement *out)
{return segment_return_continue(segment,out,0);}
int ssx3_native_strm_segment_return(struct ssx3_native_strm_segment *segment)
{struct ssx3_native_strm_retirement out={0};return segment_return_continue(segment,&out,1);}

int ssx3_native_strm_segment_pin_attempt(struct ssx3_native_strm_segment *segment,bool *committed)
{
 if(!committed)return EINVAL;*committed=false;
 if(!segment||!segment->owner)return EINVAL;struct ssx3_native_strm *owner=segment->owner;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 if(segment->pins==SIZE_MAX||owner->segment_pins==SIZE_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
 segment->pins++;owner->segment_pins++;*committed=true;return pthread_mutex_unlock(&owner->lock);
}
int ssx3_native_strm_segment_pin(struct ssx3_native_strm_segment *segment)
{
 bool committed;return ssx3_native_strm_segment_pin_attempt(segment,&committed);
}
int ssx3_native_strm_segment_unpin_attempt(struct ssx3_native_strm_segment *segment,bool *committed)
{
 if(!committed)return EINVAL;*committed=false;
 if(!segment||!segment->owner)return EINVAL;struct ssx3_native_strm *owner=segment->owner;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 if(!segment->pins||!owner->segment_pins){pthread_mutex_unlock(&owner->lock);return EINVAL;}
 segment->pins--;owner->segment_pins--;*committed=true;bool release=segment->reclaimed&&!segment->pins;
 error=pthread_mutex_unlock(&owner->lock);if(release)free(segment);return error;
}
int ssx3_native_strm_segment_unpin(struct ssx3_native_strm_segment *segment)
{
 bool committed;return ssx3_native_strm_segment_unpin_attempt(segment,&committed);
}

/* 177ED0: transfer the next routed allocation to its real consumer. */
int ssx3_native_strm_take(struct ssx3_native_strm *owner,unsigned route,struct ssx3_native_strm_segment **out)
{
 if(!owner||!out||route>=owner->output_count)return EINVAL;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 if(owner->retirement_kind||owner->stopping){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 struct ssx3_native_strm_route *r=&owner->routes[route];
 struct ssx3_native_strm_segment *segment=r->first;
 if(segment){r->first=segment->route_next;if(!r->first)r->last=NULL;
  segment->route_next=NULL;segment->handed_out=true;}
 *out=segment;int failure=segment?0:owner->native_error;
 error=pthread_mutex_unlock(&owner->lock);return error?error:failure;
}
int ssx3_native_strm_finished(struct ssx3_native_strm *owner,unsigned route,bool *finished)
{
 if(!owner||!finished||route>=owner->output_count)return EINVAL;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 *finished=owner->state==0&&!owner->routes[route].first;
 int failure=owner->native_error;error=pthread_mutex_unlock(&owner->lock);return error?error:failure;
}

int ssx3_native_strm_open(struct ssx3_native_strm **out,struct ssx3_native_file_channel *channel,size_t ring_size,unsigned file_capacity,const struct ssx3_native_strm_route *routes,unsigned route_count,unsigned output_count)
{
 if(!out||*out||!channel||ring_size<0x1800||ring_size>INT32_MAX||file_capacity<2||file_capacity>256||!routes||!route_count||route_count>16||!output_count||output_count>route_count)return EINVAL;
 for(unsigned i=0;i<route_count;i++)if((routes[i].target<1&&routes[i].target!=-1&&routes[i].target!=-2)||routes[i].target>(int)output_count)return EINVAL;
 struct ssx3_native_strm *owner=calloc(1,sizeof(*owner));if(!owner)return ENOMEM;
 void *memory=NULL;int error=ssx3_host_allocate_128(&memory,ring_size);
 if(error){free(owner);return error;}
 pthread_mutexattr_t attr;error=pthread_mutexattr_init(&attr);
 if(error){ssx3_host_release_128(memory);free(owner);return error;}
 error=pthread_mutexattr_settype(&attr,PTHREAD_MUTEX_RECURSIVE);
 if(!error)error=pthread_mutex_init(&owner->lock,&attr);
 pthread_mutexattr_destroy(&attr);
 if(error){ssx3_host_release_128(memory);free(owner);return error;}
 error=pthread_cond_init(&owner->changed,NULL);
 if(error){pthread_mutex_destroy(&owner->lock);ssx3_host_release_128(memory);free(owner);return error;}
 atomic_init(&owner->cleanup_error,0);owner->channel=channel;owner->ring=memory;owner->ring_size=ring_size;
 owner->file_capacity=file_capacity;owner->route_count=route_count;owner->output_count=output_count;
 /* 177B5F compares the admitted file-slot count (2..256), so only the
  * 0x800 branch is reachable under this constructor's own checks. */
 owner->min_read=0x800;
 owner->normal_priority=150;owner->boost_priority=50;owner->priority=50;
 for(unsigned i=0;i<route_count;i++){owner->routes[i].mask=routes[i].mask;owner->routes[i].value=routes[i].value;owner->routes[i].target=routes[i].target;}
 *out=owner;return 0;
}
static int enqueue_file(struct ssx3_native_strm *owner,const char *path,int32_t offset,uint32_t stop_tag,
 struct ssx3_native_strm_file_entry **out,bool *committed)
{
 if(committed)*committed=false;
 if(!owner||!path)return EINVAL;
 struct ssx3_native_strm_file_entry *entry=calloc(1,sizeof(*entry));if(!entry)return ENOMEM;
 entry->path=copy_path(path);if(!entry->path){free(entry);return ENOMEM;}
 entry->offset=offset;entry->stop_tag=stop_tag;entry->external_refs=out?1u:0u;
 int error=pthread_mutex_lock(&owner->lock);if(error){free(entry->path);free(entry);return error;}
 if(owner->stopping||owner->retirement_kind||owner->file_count==owner->file_capacity){int refusal=owner->stopping||owner->retirement_kind?EBUSY:ENOSPC;pthread_mutex_unlock(&owner->lock);free(entry->path);free(entry);return refusal;}
 if(owner->last_file)owner->last_file->next=entry;else owner->first_file=entry;
 owner->last_file=entry;owner->file_count++;if(out)*out=entry;if(committed)*committed=true;
 return pthread_mutex_unlock(&owner->lock);
}
int ssx3_native_strm_enqueue_file(struct ssx3_native_strm *owner,const char *path,int32_t offset,uint32_t stop_tag)
{return enqueue_file(owner,path,offset,stop_tag,NULL,NULL);}
int ssx3_native_strm_enqueue_file_attempt(struct ssx3_native_strm *owner,const char *path,int32_t offset,uint32_t stop_tag,bool *committed)
{if(!committed)return EINVAL;return enqueue_file(owner,path,offset,stop_tag,NULL,committed);}
int ssx3_native_strm_enqueue_memory(struct ssx3_native_strm *owner,struct ssx3_scene_backing *backing,size_t offset,uint32_t stop_tag,bool *committed)
{
 if(!committed)return EINVAL;*committed=false;
 if(!owner||!backing)return EINVAL;
 size_t size=ssx3_scene_backing_size(backing);if(offset>size)return EINVAL;
 const uint8_t *data=(const uint8_t *)ssx3_scene_backing_data(backing);size_t at=offset;
 for(;;){
  if(at>size||size-at<8)return EINVAL;
  uint32_t tag=load_le32(data+at),extent=load_le32(data+at+4);
  if(extent<8||extent>size-at)return EINVAL;
  at+=extent;if(tag==stop_tag)break;
 }
 struct ssx3_native_strm_file_entry *entry=calloc(1,sizeof *entry);if(!entry)return ENOMEM;
 if(!ssx3_scene_backing_retain(backing)){free(entry);return EOVERFLOW;}
 entry->memory=backing;entry->memory_offset=offset;entry->memory_size=at-offset;entry->stop_tag=stop_tag;
 int error=pthread_mutex_lock(&owner->lock);if(error){ssx3_scene_backing_release(&entry->memory);free(entry);return error;}
 if(owner->stopping||owner->retirement_kind||owner->file_count==owner->file_capacity){int refusal=owner->stopping||owner->retirement_kind?EBUSY:ENOSPC;pthread_mutex_unlock(&owner->lock);ssx3_scene_backing_release(&entry->memory);free(entry);return refusal;}
 if(owner->last_file)owner->last_file->next=entry;else owner->first_file=entry;
 owner->last_file=entry;owner->file_count++;*committed=true;return pthread_mutex_unlock(&owner->lock);
}
int ssx3_native_strm_enqueue_owned(struct ssx3_native_strm *owner,const char *path,int32_t offset,uint32_t stop_tag,
 struct ssx3_native_strm_file_entry **out)
{if(!out||*out)return EINVAL;return enqueue_file(owner,path,offset,stop_tag,out,NULL);}


/* 1778E0: advance the file list, retaining an already-open file for the
 * same path; a different path is opened only after real close completion. */
static int advance_file_continue(struct ssx3_native_strm *owner,struct ssx3_native_strm_retirement *out)
{
 *out=(struct ssx3_native_strm_retirement){0};
 if(!owner)return EINVAL;int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 if(owner->stopping||owner->active||owner->orphan){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 struct ssx3_native_strm_file_entry *next;
 if(owner->current_file){owner->current_file->completed=true;next=owner->current_file->next;
  owner->current_file=NULL;owner->pending_path=NULL;
  while(next&&next->completed)next=next->next;reclaim_files(owner);
 }else {next=owner->first_file;while(next&&next->completed)next=next->next;}
 out->completed=1;
 if(!next){owner->state=0;pthread_cond_broadcast(&owner->changed);error=pthread_mutex_unlock(&owner->lock);out->cleanup_error=error;return error;}
 owner->current_file=next;owner->pending_path=next->path;owner->file_at=next->offset;owner->stop_tag=next->stop_tag;
 owner->read_at=owner->parse_at;owner->state=1;
 if(next->memory){error=pthread_mutex_unlock(&owner->lock);if(error){out->cleanup_error=error;return error;}
  out->operation_error=ssx3_native_strm_fill(owner);return out->operation_error;}
 bool same=owner->file&&owner->open_path&&!strcmp(owner->open_path,next->path);
 bool close_first=owner->file&&!same;unsigned char priority=owner->priority;const char *path=next->path;
 if(owner->calls==UINT_MAX){pthread_mutex_unlock(&owner->lock);out->operation_error=EOVERFLOW;return EOVERFLOW;}
 owner->calls++;error=pthread_mutex_unlock(&owner->lock);if(error){out->cleanup_error=error;return error;}
 int submitted=same?ssx3_native_strm_fill(owner):
  (close_first?ssx3_native_strm_submit_close(owner,priority):ssx3_native_strm_submit_open(owner,path,priority));
 out->operation_error=submitted;
 error=pthread_mutex_lock(&owner->lock);if(error){out->cleanup_error=error;return submitted?submitted:error;}
 owner->calls--;pthread_cond_broadcast(&owner->changed);
 error=pthread_mutex_unlock(&owner->lock);out->cleanup_error=error;return submitted?submitted:error;
}
int ssx3_native_strm_advance_file(struct ssx3_native_strm *owner)
{struct ssx3_native_strm_retirement out={0};return advance_file_continue(owner,&out);}
int ssx3_native_strm_start(struct ssx3_native_strm *owner)
{
 if(!owner)return EINVAL;int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 bool busy=owner->stopping||owner->retirement_kind||owner->state||owner->current_file||owner->active||owner->orphan;
 pthread_mutex_unlock(&owner->lock);if(busy)return EBUSY;return ssx3_native_strm_advance_file(owner);
}
int ssx3_native_strm_status(struct ssx3_native_strm *owner,struct ssx3_native_file_result *result)
{
 if(!owner||!result)return EINVAL;int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 *result=owner->failure;int failure=owner->native_error;
 error=pthread_mutex_unlock(&owner->lock);return error?error:failure;
}
int ssx3_native_strm_discard_stopped(struct ssx3_native_strm *owner)
{
 if(!owner)return EINVAL;int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 if(!owner->stopping||owner->active||owner->orphan||owner->launchers||owner->callbacks||owner->calls||owner->segment_pins){
  pthread_mutex_unlock(&owner->lock);return EBUSY;
 }
 for(struct ssx3_native_strm_segment *s=owner->first_segment;s;s=s->next)
  if(s->handed_out&&!s->returned){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 for(unsigned i=0;i<owner->output_count;i++)owner->routes[i].first=owner->routes[i].last=NULL;
 for(struct ssx3_native_strm_segment *s=owner->first_segment;s;s=s->next)s->returned=true;
 owner->produced=0;reclaim(owner);
 return pthread_mutex_unlock(&owner->lock);
}
static int reset_step(struct ssx3_native_strm *,struct ssx3_native_strm_retirement *);
static int retirement_leave(struct ssx3_native_strm *owner,struct ssx3_native_strm_retirement *out,int error)
{
 int lock=pthread_mutex_lock(&owner->lock);if(lock)return error?error:lock;
 retirement_snapshot(owner,out);owner->retirement_running=0;int unlock=pthread_mutex_unlock(&owner->lock);
 cleanup_failure(owner,unlock);out->cleanup_error=owner->cleanup_error;return error?error:unlock;
}
int ssx3_native_strm_close_continue(struct ssx3_native_strm **pointer,struct ssx3_native_file_result *result,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!pointer||!*pointer||!result)return EINVAL;struct ssx3_native_strm *owner=*pointer;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;retirement_snapshot(owner,out);
 if(owner->retirement_running||owner->calls||owner->callbacks||owner->launchers){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 for(struct ssx3_native_strm_file_entry *e=owner->first_file;e;e=e->next)if(e->cancel_active){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 if(!owner->retirement_kind){owner->cleanup_error=owner->pending_error=0;owner->cleanup_failure=(struct ssx3_native_file_result){0};owner->reset_complete=0;}
 owner->retirement_kind=2;owner->retirement_running=1;error=pthread_mutex_unlock(&owner->lock);if(error)return error;
 if(!owner->reset_complete){struct ssx3_native_strm_retirement reset={0};error=reset_step(owner,&reset);
  if(!reset.completed)return retirement_leave(owner,out,error?error:EBUSY);
 }
 error=pthread_mutex_lock(&owner->lock);if(error)return error;owner->stopping=true;retirement_snapshot(owner,out);
 if(owner->orphan||owner->active||owner->calls||owner->callbacks||owner->launchers){pthread_mutex_unlock(&owner->lock);return retirement_leave(owner,out,EBUSY);}
 reclaim(owner);
 if(owner->first_segment||owner->segment_pins){pthread_mutex_unlock(&owner->lock);return retirement_leave(owner,out,EBUSY);}
 for(struct ssx3_native_strm_file_entry *entry=owner->first_file;entry;entry=entry->next)if(entry->external_refs){pthread_mutex_unlock(&owner->lock);return retirement_leave(owner,out,EBUSY);}
 if(owner->file){unsigned char priority=owner->priority;pthread_mutex_unlock(&owner->lock);
  error=ssx3_native_strm_submit_close(owner,priority);return retirement_leave(owner,out,error?error:EAGAIN);
 }
 *result=owner->failure;
 if(result->status==SSX3_NATIVE_FILE_OK&&!result->native_error&&owner->cleanup_error)*result=owner->cleanup_failure;
 retirement_snapshot(owner,out);
 if(!owner->condition_destroyed){error=pthread_cond_destroy(&owner->changed);
  if(error){cleanup_failure(owner,error);out->cleanup_error=owner->cleanup_error;owner->retirement_running=0;pthread_mutex_unlock(&owner->lock);return error;}owner->condition_destroyed=true;}
 owner->retirement_running=0;error=pthread_mutex_unlock(&owner->lock);if(error){cleanup_failure(owner,error);out->cleanup_error=owner->cleanup_error;return error;}
 error=pthread_mutex_destroy(&owner->lock);if(error){cleanup_failure(owner,error);out->cleanup_error=owner->cleanup_error;return error;}
 struct ssx3_native_strm_file_entry *entry=owner->first_file;
 while(entry){struct ssx3_native_strm_file_entry *next=entry->next;ssx3_scene_backing_release(&entry->memory);free(entry->path);free(entry);entry=next;}
 free(owner->open_path);ssx3_host_release_128(owner->ring);free(owner);*pointer=NULL;out->completed=1;out->pending_io=0;return out->cleanup_error;
}
int ssx3_native_strm_close_attempt(struct ssx3_native_strm **pointer,struct ssx3_native_file_result *result,bool *pending)
{
 if(!pending)return EINVAL;*pending=false;struct ssx3_native_strm_retirement out={0};
 int error=ssx3_native_strm_close_continue(pointer,result,&out);*pending=out.pending_io;
 if(!out.completed)return error;
 return out.operation_error?out.operation_error:error?error:result->native_error?result->native_error:result->status==SSX3_NATIVE_FILE_OK?0:EIO;
}
int ssx3_native_strm_close(struct ssx3_native_strm **pointer,struct ssx3_native_file_result *result)
{bool pending=false;return ssx3_native_strm_close_attempt(pointer,result,&pending);}

/* 178520 removes only spans belonging to this request. Spans already handed
 * to an actor remain real loans; return EAGAIN until that actor returns them. */
static int ssx3_native_strm_cancel_owned_attempt(struct ssx3_native_strm *owner,
 struct ssx3_native_strm_file_entry *entry,bool *pending)
{
 if(!owner||!entry||!pending)return EINVAL;*pending=false;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 struct ssx3_native_strm_file_entry *found=owner->first_file;
 while(found&&found!=entry)found=found->next;
 if(!found||!entry->external_refs){pthread_mutex_unlock(&owner->lock);return EINVAL;}
 entry->canceled=true;
 if(entry!=owner->current_file)entry->completed=true;
 /* Each returned routed segment changes the live produced count separately.
  * Keep the owner and segment alive across the real priority/reader calls;
  * those calls can reenter and alter the remaining route. */
 if(owner->calls==UINT_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
 owner->calls++;
 for(unsigned i=0;i<owner->output_count;i++){
  for(;;){
   struct ssx3_native_strm_route *route=&owner->routes[i];
   struct ssx3_native_strm_segment **link=&route->first,*previous=NULL;
   while(*link&&(*link)->file!=entry){previous=*link;link=&(*link)->route_next;}
   struct ssx3_native_strm_segment *segment=*link;
   if(!segment)break;
   if(segment->pins==SIZE_MAX||owner->segment_pins==SIZE_MAX){error=EOVERFLOW;goto cancel_done;}
   bool at_head=previous==NULL;
   *link=segment->route_next;if(route->last==segment)route->last=previous;
   segment->route_next=NULL;segment->pins++;owner->segment_pins++;
   if(at_head){
    /* 177ED0/178490 consume and return the output's real head. */
    segment->handed_out=true;
    pthread_mutex_unlock(&owner->lock);
    struct ssx3_native_strm_retirement returned={0};error=ssx3_native_strm_segment_return_continue(segment,&returned);
    if(returned.cleanup_error&&!entry->cleanup_error)entry->cleanup_error=returned.cleanup_error;
    int lock_error=pthread_mutex_lock(&owner->lock);if(lock_error)return lock_error;
    if(!segment->returned){segment->handed_out=false;segment->route_next=route->first;route->first=segment;if(!route->last)route->last=segment;}
   }else{
    /* 1774C0 updates the count and priority before the marker write. */
    uint32_t previous_count=owner->produced;
    owner->produced-=(uint32_t)segment->extent;
    bool boost=signed_bits(previous_count)>=signed_bits(owner->threshold)&&
               signed_bits(owner->produced)<signed_bits(owner->threshold);
    pthread_mutex_unlock(&owner->lock);
    if(boost)error=ssx3_native_strm_enable_boost(owner);
    if(error&&!entry->cleanup_error)entry->cleanup_error=error;
    int lock_error=pthread_mutex_lock(&owner->lock);if(lock_error)return lock_error;
    segment->tag=UINT32_MAX-1u;segment->returned=true;
   }
   segment->pins--;owner->segment_pins--;
   bool release=segment->reclaimed&&!segment->pins;
   if(release)free(segment);
   if(error)goto cancel_done;
  }
 }
cancel_done:
 owner->calls--;
 if(error){pthread_cond_broadcast(&owner->changed);pthread_mutex_unlock(&owner->lock);return error;}
 reclaim(owner);
 /* Returned spans may remain physically behind an older ring loan, but no
  * longer retain this request's file metadata. Their real bytes stay in the
  * ring until normal ordered reclamation. */
 for(struct ssx3_native_strm_segment *s=owner->first_segment;s;s=s->next)
  if(s->file==entry&&s->returned){s->file=NULL;--entry->segment_refs;}
 bool current=owner->current_file==entry;
 bool can_advance=current&&!owner->active&&!owner->orphan&&!owner->launchers&&!owner->callbacks&&!owner->calls;
 if(can_advance)owner->read_at=owner->parse_at;
 bool done=!current&&entry->completed&&!entry->segment_refs;
 error=pthread_mutex_unlock(&owner->lock);if(error)return error;
 if(can_advance){
  struct ssx3_native_strm_retirement advanced={0};error=advance_file_continue(owner,&advanced);
  if(advanced.cleanup_error&&!entry->cleanup_error)entry->cleanup_error=advanced.cleanup_error;
  if(advanced.operation_error)strm_failure(owner,(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=advanced.operation_error});
  if(error&&!advanced.completed)return error;
  /* advance may have completed this very request synchronously. Recheck the
   * retained entry before reporting that an external operation must finish. */
  error=pthread_mutex_lock(&owner->lock);if(error)return error;
  done=owner->current_file!=entry&&entry->completed&&!entry->segment_refs;
  error=pthread_mutex_unlock(&owner->lock);if(error)return error;
 }
 if(!done)*pending=true;return 0;
}
int ssx3_native_strm_cancel_owned_continue(struct ssx3_native_strm *owner,struct ssx3_native_strm_file_entry *entry,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!owner||!entry)return EINVAL;int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 struct ssx3_native_strm_file_entry *found=owner->first_file;while(found&&found!=entry)found=found->next;
 if(!found||!entry->external_refs){pthread_mutex_unlock(&owner->lock);return EINVAL;}
 retirement_snapshot(owner,out);
 if(owner->retirement_kind||entry->cancel_running){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 entry->cancel_active=entry->cancel_running=true;error=pthread_mutex_unlock(&owner->lock);if(error)return error;
 bool pending=false;error=ssx3_native_strm_cancel_owned_attempt(owner,entry,&pending);
 int lock=pthread_mutex_lock(&owner->lock);if(lock)return error?error:lock;
 retirement_snapshot(owner,out);out->cleanup_error=entry->cleanup_error;entry->cancel_running=false;
 if(owner->current_file!=entry&&entry->completed&&!entry->segment_refs){out->completed=1;entry->cancel_active=false;entry->cleanup_error=0;}
 int unlock=pthread_mutex_unlock(&owner->lock);if(unlock){if(out->completed&&!out->cleanup_error)out->cleanup_error=unlock;return unlock;}
 return out->completed?out->cleanup_error:error?error:EAGAIN;
}
int ssx3_native_strm_cancel_owned(struct ssx3_native_strm *owner,struct ssx3_native_strm_file_entry *entry)
{struct ssx3_native_strm_retirement out={0};return ssx3_native_strm_cancel_owned_continue(owner,entry,&out);}

int ssx3_native_strm_release_owned(struct ssx3_native_strm *owner,
 struct ssx3_native_strm_file_entry **pointer)
{
 if(!owner||!pointer||!*pointer)return EINVAL;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;
 struct ssx3_native_strm_file_entry *entry=*pointer,*found=owner->first_file;
 while(found&&found!=entry)found=found->next;
 if(!found||!entry->external_refs){pthread_mutex_unlock(&owner->lock);return EINVAL;}
 if(entry->cancel_active||entry->cancel_running||owner->current_file==entry||!entry->completed||entry->segment_refs){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 --entry->external_refs;*pointer=NULL;reclaim_files(owner);
 return pthread_mutex_unlock(&owner->lock);
}

static int reset_step(struct ssx3_native_strm *owner,struct ssx3_native_strm_retirement *out)
{
 *out=(struct ssx3_native_strm_retirement){0};
 for(;;){int error=pthread_mutex_lock(&owner->lock);if(error)return error;
  reclaim(owner);struct ssx3_native_strm_file_entry *entry=NULL;
  for(struct ssx3_native_strm_file_entry *at=owner->first_file;at;at=at->next)
   if(!at->completed||at->segment_refs||at==owner->current_file)entry=at;
  retirement_snapshot(owner,out);
  if(!entry){bool busy=owner->active||owner->orphan||owner->launchers||owner->callbacks||owner->calls||owner->segment_pins||owner->first_segment;
   if(!busy){owner->read_at=owner->parse_at=owner->free_at=0;owner->produced=0;owner->state=0;owner->reset_complete=1;out->completed=1;}
   error=pthread_mutex_unlock(&owner->lock);return error?error:out->completed?out->cleanup_error:EAGAIN;
  }
  if(entry->external_refs==SIZE_MAX){pthread_mutex_unlock(&owner->lock);return EOVERFLOW;}
  ++entry->external_refs;error=pthread_mutex_unlock(&owner->lock);if(error)return error;
  bool pending=false;int result=ssx3_native_strm_cancel_owned_attempt(owner,entry,&pending);
  error=pthread_mutex_lock(&owner->lock);if(error)return error;
  if(entry->cleanup_error){int expected=0;if(atomic_compare_exchange_strong(&owner->cleanup_error,&expected,entry->cleanup_error))owner->cleanup_failure=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=entry->cleanup_error};}
  entry->cleanup_error=0;--entry->external_refs;reclaim_files(owner);retirement_snapshot(owner,out);
  error=pthread_mutex_unlock(&owner->lock);if(error)return error;if(result)return result;if(pending)return EAGAIN;
 }
}
int ssx3_native_strm_reset_continue(struct ssx3_native_strm *owner,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!owner)return EINVAL;
 int error=pthread_mutex_lock(&owner->lock);if(error)return error;retirement_snapshot(owner,out);
 if(owner->stopping||owner->retirement_kind==2||owner->retirement_running||owner->calls||owner->callbacks||owner->launchers){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 for(struct ssx3_native_strm_file_entry *e=owner->first_file;e;e=e->next)if(e->cancel_active){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 if(!owner->retirement_kind){owner->retirement_kind=1;owner->cleanup_error=owner->pending_error=0;owner->cleanup_failure=(struct ssx3_native_file_result){0};owner->reset_complete=0;}
 owner->retirement_running=1;error=pthread_mutex_unlock(&owner->lock);if(error)return error;
 error=reset_step(owner,out);int lock=pthread_mutex_lock(&owner->lock);if(lock)return error?error:lock;
 owner->retirement_running=0;
 if(out->completed){owner->retirement_kind=owner->reset_complete=0;owner->native_error=owner->cleanup_error=owner->pending_error=0;owner->failure=owner->cleanup_failure=(struct ssx3_native_file_result){0};}
 int unlock=pthread_mutex_unlock(&owner->lock);if(unlock){if(!out->cleanup_error)out->cleanup_error=unlock;if(!out->completed)cleanup_failure(owner,unlock);}
 return out->completed?out->cleanup_error:error?error:unlock;
}
int ssx3_native_strm_reset_join_io_continue(struct ssx3_native_strm *owner,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;unsigned no_worker_retry=0;
 for(;;){int error=ssx3_native_strm_reset_continue(owner,out);
  if(out->completed||!out->pending_io)return error;
  bool joined=false;int wait=ssx3_native_strm_join_cleanup(owner,&joined);if(wait)return wait;
  if(!joined){if(no_worker_retry++)return error?error:EAGAIN;}else no_worker_retry=0;
 }
}
int ssx3_native_strm_reset_join_io(struct ssx3_native_strm *owner,bool *complete)
{
 if(!complete)return EINVAL;struct ssx3_native_strm_retirement out={0};int error=ssx3_native_strm_reset_join_io_continue(owner,&out);*complete=out.completed;
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_native_strm_reset(struct ssx3_native_strm *owner,bool *complete)
{
 if(!complete)return EINVAL;struct ssx3_native_strm_retirement out={0};int error=ssx3_native_strm_reset_continue(owner,&out);*complete=out.completed;
 return out.completed&&out.operation_error?out.operation_error:error;
}

int ssx3_native_strm_reset_handoff_error(struct ssx3_native_strm *owner,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!owner)return EINVAL;
 int error=pthread_mutex_lock(&owner->lock);if(error){out->cleanup_error=error;return error;}
 if(!owner->retirement_kind){out->completed=1;int unlock=pthread_mutex_unlock(&owner->lock);out->cleanup_error=unlock;return unlock;}
 if(owner->retirement_kind!=1||owner->retirement_running){pthread_mutex_unlock(&owner->lock);return EBUSY;}
 int first=atomic_exchange(&owner->cleanup_error,0);
 if(first&&!owner->native_error){owner->native_error=first;owner->failure=owner->cleanup_failure;
  if(!owner->failure.native_error){owner->failure.status=SSX3_NATIVE_FILE_RESOURCE;owner->failure.native_error=first;}}
 owner->cleanup_failure=(struct ssx3_native_file_result){0};out->operation_error=first;out->completed=1;
 int unlock=pthread_mutex_unlock(&owner->lock);out->cleanup_error=unlock;return unlock;
}
