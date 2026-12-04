#include "native_music_stream.h"
#include "native_audio_microtalk.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_native_music_stream {
 struct ssx3_native_strm *strm;
 struct ssx3_native_music_chunks chunks;
 struct ssx3_native_music_track track;
 struct ssx3_native_music_track_node *nodes;
 struct ssx3_native_eaxa_channel channel[6];
 struct ssx3_native_microtalk_channel speech[6];
 uint32_t delivered[6],track_serial;
 uint8_t table_index;
 unsigned audio_route,reset_stage,close_stage,close_running;bool external_strm;
 int operation_error,reset_error,close_error;
 struct ssx3_native_music_header header,next_header;
 struct ssx3_native_strm_segment *pending;
 bool header_ready,next_header_ready,channels_bound,continuation,chunks_closed,pending_pinned,pending_returned,pending_processed,pending_stop,stopping,events_drained,resetting;
};

/* A real refill can fail after 178490 has already returned the segment.
 * Keep a host lifetime loan until both that transition and unpin are known. */
static int return_pending_continue(struct ssx3_native_music_stream *s,struct ssx3_native_strm_retirement *out)
{
 *out=(struct ssx3_native_strm_retirement){0};
 struct ssx3_native_strm_segment *segment=s->pending;if(!segment){out->completed=1;return 0;}
 int error;
 if(!s->pending_pinned){bool committed=false;error=ssx3_native_strm_segment_pin_attempt(segment,&committed);if(committed)s->pending_pinned=true;if(error){if(committed)out->cleanup_error=error;return error;}}
 if(!s->pending_returned){
  error=ssx3_native_strm_segment_return_continue(segment,out);
  if(out->operation_error&&!s->operation_error)s->operation_error=out->operation_error;out->completed=0;
  int lock_error=pthread_mutex_lock(&s->strm->lock);if(lock_error)return lock_error;
  s->pending_returned=segment->returned;lock_error=pthread_mutex_unlock(&s->strm->lock);
  if(error||lock_error)return error?error:lock_error;
 }
 bool committed=false;error=ssx3_native_strm_segment_unpin_attempt(segment,&committed);
 if(committed){s->pending=NULL;s->pending_pinned=false;s->pending_returned=false;out->completed=1;if(error&&!out->cleanup_error)out->cleanup_error=error;}
 out->operation_error=s->operation_error;return error;
}
static int return_pending(struct ssx3_native_music_stream *s)
{struct ssx3_native_strm_retirement out={0};int error=return_pending_continue(s,&out);if(error&&!s->operation_error)s->operation_error=error;return out.completed&&out.operation_error?out.operation_error:error;}

static bool same_header(const struct ssx3_native_music_header *a,const struct ssx3_native_music_header *b)
{
 if(a->sample_rate!=b->sample_rate||a->flags!=b->flags||a->channels!=b->channels||
    a->codec!=b->codec||a->mode!=b->mode||a->platform!=b->platform||
    a->auxiliary_0a!=b->auxiliary_0a||a->auxiliary_13!=b->auxiliary_13)return false;
 for(unsigned i=0;i<6;i++)if(a->channel_delta[i]!=b->channel_delta[i])return false;
 return true;
}

static int open_storage(struct ssx3_native_music_stream **out,
 struct ssx3_native_music_chunk_events *events,unsigned track_capacity,size_t chunk_capacity)
{
 if(!out||*out||!events||!track_capacity||track_capacity>254)return EINVAL;
 struct ssx3_native_music_stream *s=calloc(1,sizeof(*s));if(!s)return ENOMEM;
 s->nodes=calloc(track_capacity,sizeof(*s->nodes));if(!s->nodes){free(s);return ENOMEM;}
 for(unsigned i=0;i<track_capacity;i++){
  struct ssx3_native_music_track_node *node=&s->nodes[i];node->owner=&s->track;
  node->next=s->track.free_first;if(node->next)node->next->previous=node;else s->track.free_last=node;
  s->track.free_first=node;s->track.free_count++;
 }
 int error=ssx3_native_music_chunks_open(&s->chunks,events,chunk_capacity,0,-1,&s->track);
 if(error){free(s->nodes);free(s);return error;}
 *out=s;return 0;
}
int ssx3_native_music_stream_open(struct ssx3_native_music_stream **out,
 struct ssx3_native_file_channel *file,struct ssx3_native_music_chunk_events *events,size_t ring_capacity,
 unsigned track_capacity,size_t chunk_capacity)
{
 if(!out||*out||!file)return EINVAL;
 struct ssx3_native_music_stream *s=NULL;
 int error=open_storage(&s,events,track_capacity,chunk_capacity);if(error)return error;
 struct ssx3_native_strm_route route={.mask=0,.value=0,.target=1};
 error=ssx3_native_strm_open(&s->strm,file,ring_capacity,track_capacity+2,&route,1,1);
 if(error){(void)ssx3_native_music_chunks_close(&s->chunks);free(s->nodes);free(s);return error;}
 *out=s;return 0;
}
int ssx3_native_music_stream_attach(struct ssx3_native_music_stream **out,
 struct ssx3_native_music_chunk_events *events,struct ssx3_native_strm *strm,unsigned route,
 unsigned tracks,size_t chunks)
{
 if(!out||*out||!strm||route>=strm->output_count)return EINVAL;
 struct ssx3_native_music_stream *s=NULL;
 int error=open_storage(&s,events,tracks,chunks);if(error)return error;
 s->strm=strm;s->audio_route=route;s->external_strm=true;*out=s;return 0;
}
static struct ssx3_native_music_queue_result queue_source(struct ssx3_native_music_stream *s,const char *path,int32_t offset,
 struct ssx3_scene_backing *backing,size_t memory_offset,int32_t prebuffer_ms)
{
 struct ssx3_native_music_queue_result out={.game_result=-1};
 if(!s||s->stopping||s->chunks_closed||s->external_strm||(!path&&!backing)){out.native_error=EINVAL;return out;}
 /* 177D60 copies at most 255 bytes into the real request; unterminated
  * longer paths need their actual admission rather than a native full path. */
 if(path&&strlen(path)>=255){out.native_error=ENOTSUP;return out;}
 struct ssx3_native_music_track_node *node=s->track.free_first;
 if(!node){out.game_result=-13;return out;}
 bool admitted=false;
 int error=backing?ssx3_native_strm_enqueue_memory(s->strm,backing,memory_offset,UINT32_C(0x6c454353),&admitted):
  ssx3_native_strm_enqueue_file_attempt(s->strm,path,offset,UINT32_C(0x6c454353),&admitted);
 if(error&&!admitted){if(error!=ENOSPC)out.native_error=error;return out;}
 /* 177D60 submits the first real operation before 18FC60 links its
  * track node. Native submission failure remains observable after the
  * already accepted request is recorded below. */
 int start_error=error?error:pthread_mutex_lock(&s->strm->lock);
 if(!start_error){
  bool idle=s->strm->state==0&&!s->strm->current_file&&!s->strm->active&&!s->strm->orphan;
  start_error=pthread_mutex_unlock(&s->strm->lock);
  if(!start_error&&idle)start_error=ssx3_native_strm_start(s->strm);
 }
 s->track.free_first=node->next;if(s->track.free_first)s->track.free_first->previous=NULL;else s->track.free_last=NULL;
 s->track.free_count--;node->next=NULL;node->previous=s->track.active_last;
 node->processed=node->total=node->remaining=node->encoded_bytes_per_second=0;node->sample_rate=0;node->data_started=false;node->packet_big_endian=false;node->prebuffer_ms=prebuffer_ms;
 s->track_serial+=0x100u;if(s->track_serial&0x80000000u)s->track_serial=0;
 node->handle=s->track_serial|s->table_index;
 if(node->previous)node->previous->next=node;else s->track.active_first=node;
 s->track.active_last=node;s->track.active_count++;out.handle=node->handle;memcpy(&out.game_result,&out.handle,sizeof out.game_result);out.committed=true;
 s->operation_error=start_error;out.native_error=start_error;
 return out;
}
struct ssx3_native_music_queue_result ssx3_native_music_stream_queue_owned(struct ssx3_native_music_stream *s,const char *path,int32_t offset,int32_t prebuffer_ms)
{
 if(s&&(s->reset_stage||s->chunks.reset_active))return (struct ssx3_native_music_queue_result){.game_result=-1,.native_error=EBUSY};return queue_source(s,path,offset,NULL,0,prebuffer_ms);}
struct ssx3_native_music_queue_result ssx3_native_music_stream_queue_memory(struct ssx3_native_music_stream *s,struct ssx3_scene_backing *backing,size_t offset,int32_t prebuffer_ms)
{
 if(s&&(s->reset_stage||s->chunks.reset_active))return (struct ssx3_native_music_queue_result){.game_result=-1,.native_error=EBUSY};return queue_source(s,NULL,0,backing,offset,prebuffer_ms);}
int ssx3_native_music_stream_queue_file(struct ssx3_native_music_stream *s,const char *path,int32_t offset,int32_t prebuffer_ms)
{
 if(s&&(s->reset_stage||s->chunks.reset_active))return EBUSY;struct ssx3_native_music_queue_result r=ssx3_native_music_stream_queue_owned(s,path,offset,prebuffer_ms);return r.native_error?r.native_error:(r.committed?0:ENOSPC);}
struct ssx3_native_music_queue_result ssx3_native_music_stream_queue_existing(
 struct ssx3_native_music_stream *s,struct ssx3_native_strm_file_entry *entry,int32_t prebuffer_ms)
{
 if(s&&(s->reset_stage||s->chunks.reset_active))return (struct ssx3_native_music_queue_result){.game_result=-1,.native_error=EBUSY};
 struct ssx3_native_music_queue_result out={.game_result=-1};
 if(!s||!s->external_strm||s->stopping||s->chunks_closed){out.native_error=EINVAL;return out;}
 if(!entry)return out;
 struct ssx3_native_music_track_node *node=s->track.free_first;
 if(!node){out.game_result=-13;return out;}
 /*190F60/18FC60 flag2 admits the actual existing request. Its outer owner
  * retains the request through audio retirement; no second file enqueue,
  * ring start or fabricated packet completion belongs here. */
 int error=pthread_mutex_lock(&s->strm->lock);if(error){out.native_error=error;return out;}
 struct ssx3_native_strm_file_entry *found=s->strm->first_file;
 while(found&&found!=entry)found=found->next;
 if(!found||!entry->external_refs||s->strm->stopping){out.native_error=EINVAL;goto done;}
 s->track.free_first=node->next;if(s->track.free_first)s->track.free_first->previous=NULL;else s->track.free_last=NULL;
 --s->track.free_count;node->next=NULL;node->previous=s->track.active_last;
 node->processed=node->total=node->remaining=node->encoded_bytes_per_second=0;
 node->sample_rate=0;node->data_started=false;node->packet_big_endian=false;node->prebuffer_ms=prebuffer_ms;
 s->track_serial+=0x100u;if(s->track_serial&0x80000000u)s->track_serial=0;
 node->handle=s->track_serial|s->table_index;
 if(node->previous)node->previous->next=node;else s->track.active_first=node;
 s->track.active_last=node;++s->track.active_count;
 out.handle=node->handle;memcpy(&out.game_result,&out.handle,sizeof out.game_result);out.committed=true;s->operation_error=0;
done:
 error=pthread_mutex_unlock(&s->strm->lock);if(error&&!out.native_error)out.native_error=error;
 return out;
}
int ssx3_native_music_stream_set_track_prebuffer(struct ssx3_native_music_stream *s,uint32_t handle,int16_t value)
{
 if(s&&(s->reset_stage||s->chunks.reset_active))return 0;
 if(!s)return 0;
 for(struct ssx3_native_music_track_node *node=s->track.active_first;node;node=node->next)
  if(node->handle==handle){node->prebuffer_ms=value;return 1;}
 return 0;
}
int ssx3_native_music_stream_track_status(struct ssx3_native_music_stream *s,uint32_t handle,struct ssx3_native_music_track_status *out)
{
 if(!s||!out||s->stopping)return EINVAL;
 *out=(struct ssx3_native_music_track_status){0};
 struct ssx3_native_music_track_node *node=s->track.active_first;
 while(node&&node->handle!=handle)node=node->next;
 if(!node){out->state=3;return 0;}
 if(!node->data_started)return 0;
 if(!node->sample_rate)return EINVAL;
 out->state=node==s->track.active_first?2:1;
 uint64_t elapsed=(uint64_t)node->processed*1000u;
 uint64_t remaining=(uint64_t)(uint32_t)(node->total-node->processed)*1000u;
 /* The original 193290 loop admits this ordinary 64/32 division when its
  * high word is below the divisor. Do not substitute host division for
  * an unqualified overflow path. */
 if((elapsed>>32)>=node->sample_rate||(remaining>>32)>=node->sample_rate)return ENOTSUP;
 out->elapsed_ms=(uint32_t)(elapsed/node->sample_rate);
 out->remaining_ms=(uint32_t)(remaining/node->sample_rate);
 out->extra_ms=(node->remaining*1000u)/node->sample_rate;
 return 0;
}
void ssx3_native_music_stream_set_index(struct ssx3_native_music_stream *s,uint8_t index)
{if(s)s->table_index=index;}
int ssx3_native_music_stream_status(struct ssx3_native_music_stream *s,struct ssx3_native_music_stream_status *out)
{
 if(!s||!out||s->stopping)return EINVAL;
 *out=(struct ssx3_native_music_stream_status){0};
 out->active_tracks=s->track.active_count;
 if(!out->active_tracks)return 0;
 struct ssx3_native_music_track_node *first=s->track.active_first;
 if(!first)return EINVAL;
 out->first_track_handle=first->handle;
 if(s->header_ready&&s->header.sample_rate){
  uint32_t samples=s->chunks.queued_samples+s->chunks.in_flight_samples;
  out->buffered_ms=(samples*1000u)/s->header.sample_rate;
  if(!out->buffered_ms&&first->encoded_bytes_per_second){
   int error=pthread_mutex_lock(&s->strm->lock);if(error)return error;
   uint32_t bytes=s->strm->produced;
   error=pthread_mutex_unlock(&s->strm->lock);if(error)return error;
   if(bytes>4000000u)bytes=4000000u;
   out->buffered_ms=(bytes*1000u)/first->encoded_bytes_per_second;
  }
 }
 return 0;
}
const struct ssx3_native_music_header *ssx3_native_music_stream_header(const struct ssx3_native_music_stream *s)
{return s&&!s->stopping&&s->header_ready?&s->header:NULL;}
int ssx3_native_music_stream_has_tracks(const struct ssx3_native_music_stream *s)
{return s&&s->track.active_count!=0;}
int ssx3_native_music_stream_playback_drained(const struct ssx3_native_music_stream *s)
{if(!s||s->stopping||s->chunks_closed)return EINVAL;return (s->chunks.queued_samples||s->chunks.in_flight_samples)?EAGAIN:0;}
bool ssx3_native_music_stream_has_next_header(const struct ssx3_native_music_stream *s)
{return s&&s->next_header_ready;}
int ssx3_native_music_stream_apply_next_header(struct ssx3_native_music_stream *s)
{
 if(s&&(s->reset_stage||s->chunks.reset_active))return EBUSY;
 if(!s||s->stopping||s->channels_bound||!s->next_header_ready)return EINVAL;
 s->header=s->next_header;s->header_ready=true;s->next_header_ready=false;s->continuation=false;return 0;
}
int ssx3_native_music_stream_stop_playback_continue(struct ssx3_native_music_stream *s,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!s||s->stopping||s->chunks_closed)return EINVAL;if(s->reset_stage||s->resetting)return EBUSY;
 int error=ssx3_native_music_chunks_reset_continue(&s->chunks,out);
 if(out->operation_error&&!s->operation_error)s->operation_error=out->operation_error;
 if(!out->completed)return error?error:EBUSY;
 memset(s->channel,0,sizeof s->channel);memset(s->speech,0,sizeof s->speech);memset(s->delivered,0,sizeof s->delivered);s->channels_bound=false;s->continuation=false;
 return out->cleanup_error;
}
int ssx3_native_music_stream_stop_playback(struct ssx3_native_music_stream *s)
{struct ssx3_native_strm_retirement out={0};int error=ssx3_native_music_stream_stop_playback_continue(s,&out);return out.completed&&out.operation_error?out.operation_error:error;}

int ssx3_native_music_stream_bind_channels(struct ssx3_native_music_stream *s,int reference)
{
 if(s&&(s->reset_stage||s->chunks.reset_active))return EBUSY;
 if(!s||s->stopping||s->chunks_closed||!s->header_ready||s->channels_bound)return EINVAL;
 int error=ssx3_native_music_chunks_configure(&s->chunks,s->header.channels,reference);
 if(!error)s->channels_bound=true;return error;
}

int ssx3_native_music_stream_pump(struct ssx3_native_music_stream *s)
{
 if(s&&(s->reset_stage||s->chunks.reset_active))return EBUSY;
 if(!s||s->stopping||s->chunks_closed)return EINVAL;
 if(s->pending_processed){bool stop=s->pending_stop;int error=return_pending(s);if(error)return error;
  s->pending_processed=false;s->pending_stop=false;if(stop)return 0;}
 /* 18FBA0 reads the current parsed track and real STRM buffered-byte count.
  * The queue argument remains pending until its source condition is met. */
 struct ssx3_native_music_track_node *current=s->track.last_created;
 if(current&&current->encoded_bytes_per_second&&current->prebuffer_ms){
  if(current->prebuffer_ms<0)return 0;
  int e=pthread_mutex_lock(&s->strm->lock);if(e)return e;
  uint32_t bytes=s->strm->produced,state=s->strm->state;
  e=pthread_mutex_unlock(&s->strm->lock);if(e)return e;
  if(bytes>4000000u)bytes=4000000u;
  uint32_t milliseconds=(bytes*1000u)/current->encoded_bytes_per_second;
  if(milliseconds<(uint32_t)current->prebuffer_ms&&state!=2&&
     (s->track.free_count>0||state!=0))return 0;
  current->prebuffer_ms=0;
 }
 if(s->next_header_ready)return 0;
 size_t limit=s->channels_bound?ssx3_native_music_chunks_available(&s->chunks):8;
 while(limit--){
  struct ssx3_native_strm_segment *segment=s->pending;
  if(!segment){int error=ssx3_native_strm_take(s->strm,s->audio_route,&segment);if(error)return error;if(!segment)return 0;s->pending=segment;}
  if(segment->tag==UINT32_C(0x6c484353)){
   struct ssx3_native_music_header header;
   enum ssx3_native_music_header_result decoded=ssx3_native_music_header_decode(&header,segment->bytes,segment->extent);
   if(decoded!=SSX3_MUSIC_HEADER_OK)return decoded==SSX3_MUSIC_HEADER_UNSUPPORTED?ENOTSUP:EINVAL;
    if((header.codec!=10&&header.codec!=4)||!header.channels||header.channels>6)return ENOTSUP;
   struct ssx3_native_music_track_node *node=s->track.last_created?s->track.last_created->next:s->track.active_first;
   if(!node)return EINVAL;
   if(s->channels_bound&&!same_header(&header,&s->header)){s->next_header=header;s->next_header_ready=true;}
   else {s->header=header;s->header_ready=true;s->continuation=false;}
   s->track.last_created=node;node->total=header.sample_count;node->sample_rate=header.sample_rate;
   node->packet_big_endian=header.packet_big_endian;
    /*18F7F0 uses distinct authored rate estimates for XA and MT. */
    node->encoded_bytes_per_second=((uint32_t)header.sample_rate*header.channels*(header.codec==4?51u:136u))>>8;
   s->pending_processed=true;s->pending_stop=true;
   int error=return_pending(s);if(error)return error;s->pending_processed=false;s->pending_stop=false;
   return 0;
  }
  if(segment->tag==UINT32_C(0x6c444353)){
   if(!s->channels_bound||!s->track.last_created)return EINVAL;
   struct ssx3_native_eaxa_packet packet;
   enum ssx3_native_eaxa_result decoded=ssx3_native_eaxa_packet_open_channels(&packet,segment->bytes,segment->extent,s->continuation,s->header.channels,s->track.last_created->packet_big_endian);
   if(decoded==SSX3_NATIVE_EAXA_EMPTY){s->pending_processed=true;int error=return_pending(s);if(error)return error;s->pending_processed=false;continue;}
   if(decoded!=SSX3_NATIVE_EAXA_OK)return EINVAL;
   int error=ssx3_native_music_chunks_put(&s->chunks,segment,packet.blocks,packet.sample_count,packet.continuation);
   if(error)return error;
   s->track.last_created->remaining+=packet.sample_count;s->track.last_created->data_started=true;s->continuation=true;s->pending=NULL;
  }else {s->pending_processed=true;int error=return_pending(s);if(error)return error;s->pending_processed=false;}
 }
 return 0;
}

int ssx3_native_music_stream_hardware_take(struct ssx3_native_music_stream *s,unsigned channel,struct ssx3_native_music_chunk_view *view,bool *available)
{
 if(s&&(s->reset_stage||s->chunks.reset_active))return EBUSY;
 if(!s||s->stopping||s->chunks_closed||!s->channels_bound)return EINVAL;
 return ssx3_native_music_chunks_get(&s->chunks,channel,view,available);
}
int ssx3_native_music_stream_hardware_can_progress(struct ssx3_native_music_stream *s,unsigned channel,uint32_t samples)
{
 if(!s||s->stopping||s->chunks_closed||!s->channels_bound||channel>=s->chunks.channels)return EINVAL;
 if((int)channel==s->chunks.reference_channel&&samples>s->chunks.in_flight_samples)return EAGAIN;
 return 0;
}
int ssx3_native_music_stream_hardware_progress(struct ssx3_native_music_stream *s,unsigned channel,uint32_t samples)
{
 if(s&&(s->reset_stage||s->chunks.reset_active))return EBUSY;
 if(!s||s->stopping||s->chunks_closed||!s->channels_bound)return EINVAL;
 return ssx3_native_music_chunks_consume(&s->chunks,channel,samples);
}
int ssx3_native_music_stream_pull(struct ssx3_native_music_stream *s,unsigned channel,float *out,size_t requested,size_t *actual)
{
 if(s&&(s->reset_stage||s->chunks.reset_active))return EBUSY;
 if(!s||s->stopping||s->chunks_closed||!s->channels_bound||channel>=s->header.channels||!actual||requested>INT32_MAX||(requested&&!out))return EINVAL;
 *actual=0;
 if(s->delivered[channel]){int error=ssx3_native_music_chunks_consume(&s->chunks,channel,s->delivered[channel]);if(error)return error;s->delivered[channel]=0;}
 size_t done=0;
 while(done<requested){
   size_t got=0;int decode_error=0;
   if(s->header.codec==4)decode_error=ssx3_native_microtalk_channel_pull(&s->speech[channel],out+done,requested-done,&got);
   else if(ssx3_native_eaxa_channel_pull(&s->channel[channel],out+done,requested-done,requested-done,&got)!=SSX3_NATIVE_EAXA_OK)decode_error=EIO;
   done+=got;s->delivered[channel]+=(uint32_t)got;
   if(decode_error){*actual=done;return decode_error;}
  if(done==requested)break;
  struct ssx3_native_music_chunk_view view;bool available=false;
  int error=ssx3_native_music_chunks_get(&s->chunks,channel,&view,&available);if(error){*actual=done;return error;}
  if(!available){if(done)memset(out+done,0,(requested-done)*sizeof(*out));break;}
   if(s->header.codec==4){
    /* 19DA28 refills one lookahead byte even after consuming the final
     * coded symbol. In interleaved SCDl that real byte can be the next
     * channel's first byte, within this same retained segment. The generic
     * chunk view stops at that channel boundary for EA-XA. MicroTalk uses
     * the original shared segment backing while each channel keeps its own
     * cursor and sample count. */
    size_t available_bytes=view.bytes_available;
    uintptr_t begin=(uintptr_t)view.bytes,base=(uintptr_t)view.segment->bytes;
    if(begin>=base&&begin-base<view.segment->extent)
     available_bytes=view.segment->extent-(begin-base);
    error=ssx3_native_microtalk_channel_open(&s->speech[channel],
     view.bytes,available_bytes,view.samples,view.continuation,s->header.mode);
   }
   else if(ssx3_native_eaxa_channel_open(&s->channel[channel],view.bytes,view.bytes_available,view.samples,
    s->header.mode<=2)!=SSX3_NATIVE_EAXA_OK)error=EIO;
   if(error){*actual=done;return error;}
 }
 *actual=done;return 0;
}
int ssx3_native_music_stream_close_continue(struct ssx3_native_music_stream **pointer,struct ssx3_native_file_result *result,struct ssx3_native_strm_retirement *out,bool join_io)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!pointer||!*pointer||!result)return EINVAL;struct ssx3_native_music_stream *s=*pointer;if(s->close_running||s->resetting)return EBUSY;s->close_running=1;s->stopping=true;
 if(!s->close_stage&&s->reset_error&&!s->close_error)s->close_error=s->reset_error;
 int error=0;
 if(!s->close_stage){struct ssx3_native_strm_retirement child={0};error=ssx3_native_music_chunks_reset_continue(&s->chunks,&child);
  if(child.operation_error&&!s->operation_error)s->operation_error=child.operation_error;
  if(child.cleanup_error&&!s->close_error)s->close_error=child.cleanup_error;
  if(!child.completed)goto pending;s->close_stage=1;
 }
 if(s->close_stage==1){if(s->pending){struct ssx3_native_strm_retirement child={0};error=return_pending_continue(s,&child);
   if(child.cleanup_error&&!s->close_error)s->close_error=child.cleanup_error;
   if(!child.completed)goto pending;if(error&&!s->close_error)s->close_error=error;
  }s->close_stage=2;
 }
 if(s->close_stage==2){if(!s->chunks_closed){error=ssx3_native_music_chunks_close(&s->chunks);if(error)goto pending;s->chunks_closed=true;}s->close_stage=3;}
 if(!s->external_strm){unsigned retry=0;
  for(;;){struct ssx3_native_strm_retirement child={0};error=ssx3_native_strm_close_continue(&s->strm,result,&child);
   if(child.operation_error&&!s->operation_error)s->operation_error=child.operation_error;
   if(child.cleanup_error&&!s->close_error)s->close_error=child.cleanup_error;
   out->pending_io=child.pending_io;
   if(child.completed)break;
   if(!join_io||!child.pending_io)goto pending;
   bool joined=false;error=ssx3_native_strm_join_cleanup(s->strm,&joined);if(error)goto pending;
   if(!joined){if(retry++){error=EAGAIN;goto pending;}}else retry=0;
  }
 }else *result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_OK};
 out->operation_error=s->operation_error;out->cleanup_error=s->close_error;out->completed=1;
 free(s->nodes);free(s);*pointer=NULL;return out->cleanup_error;
pending:s->close_running=0;out->operation_error=s->operation_error;out->cleanup_error=s->close_error;return error?error:EBUSY;
}
int ssx3_native_music_stream_close(struct ssx3_native_music_stream **pointer,struct ssx3_native_file_result *result)
{
 struct ssx3_native_strm_retirement out={0};int error=ssx3_native_music_stream_close_continue(pointer,result,&out,false);
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_native_music_stream_close_join_io(struct ssx3_native_music_stream **pointer,struct ssx3_native_file_result *result)
{
 struct ssx3_native_strm_retirement out={0};int error=ssx3_native_music_stream_close_continue(pointer,result,&out,true);
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_native_music_stream_reset_continue(struct ssx3_native_music_stream *s,struct ssx3_native_strm_retirement *out,bool join_io)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!s||s->stopping||s->chunks_closed)return EINVAL;if(s->resetting)return EBUSY;s->resetting=true;int error=0;
 if(!s->reset_stage){s->reset_error=0;s->reset_stage=1;}
 if(s->reset_stage==1){struct ssx3_native_strm_retirement child={0};error=ssx3_native_music_chunks_reset_continue(&s->chunks,&child);
  if(child.operation_error&&!s->operation_error)s->operation_error=child.operation_error;
  if(child.cleanup_error&&!s->reset_error)s->reset_error=child.cleanup_error;
  if(!child.completed)goto done;s->reset_stage=2;
 }
 if(s->reset_stage==2){if(s->pending){struct ssx3_native_strm_retirement child={0};error=return_pending_continue(s,&child);
   if(child.cleanup_error&&!s->reset_error)s->reset_error=child.cleanup_error;
   if(!child.completed)goto done;if(error&&!s->reset_error)s->reset_error=error;
  }s->reset_stage=3;
 }
 if(s->reset_stage==3&&!s->external_strm){struct ssx3_native_strm_retirement child={0};
  error=join_io?ssx3_native_strm_reset_join_io_continue(s->strm,&child):ssx3_native_strm_reset_continue(s->strm,&child);
  if(child.operation_error&&!s->operation_error)s->operation_error=child.operation_error;
  if(child.cleanup_error&&!s->reset_error)s->reset_error=child.cleanup_error;out->pending_io=child.pending_io;
  if(!child.completed)goto done;
 }
 while(s->track.active_first){struct ssx3_native_music_track_node *node=s->track.active_first;s->track.active_first=node->next;
  if(s->track.active_first)s->track.active_first->previous=NULL;else s->track.active_last=NULL;--s->track.active_count;
  node->previous=NULL;node->next=s->track.free_first;if(node->next)node->next->previous=node;else s->track.free_last=node;
  s->track.free_first=node;++s->track.free_count;
 }
 s->track.last_created=NULL;memset(s->channel,0,sizeof s->channel);memset(s->speech,0,sizeof s->speech);memset(&s->header,0,sizeof s->header);memset(s->delivered,0,sizeof s->delivered);
 s->header_ready=false;s->next_header_ready=false;s->channels_bound=false;s->continuation=false;s->pending_processed=false;s->pending_stop=false;s->events_drained=false;
 out->completed=1;s->reset_stage=0;error=s->reset_error;
done:s->resetting=false;out->operation_error=s->operation_error;out->cleanup_error=s->reset_error;
 if(out->completed)s->reset_error=0;return error?error:out->completed?0:EBUSY;
}
int ssx3_native_music_stream_reset_owned(struct ssx3_native_music_stream *s,bool *complete)
{
 if(!complete)return EINVAL;struct ssx3_native_strm_retirement out={0};int error=ssx3_native_music_stream_reset_continue(s,&out,false);*complete=out.completed;
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_native_music_stream_reset_join_io(struct ssx3_native_music_stream *s,bool *complete)
{
 if(!complete)return EINVAL;struct ssx3_native_strm_retirement out={0};int error=ssx3_native_music_stream_reset_continue(s,&out,true);*complete=out.completed;
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_native_music_stream_reset(struct ssx3_native_music_stream *s)
{bool complete=false;return ssx3_native_music_stream_reset_owned(s,&complete);}

int ssx3_native_music_stream_reset_handoff_error(struct ssx3_native_music_stream *s,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!s)return EINVAL;
 if(s->resetting||s->close_running||s->stopping)return EBUSY;
 int first=s->reset_error;struct ssx3_native_strm_retirement child={0};
 int error=ssx3_native_music_chunks_reset_handoff_error(&s->chunks,&child);
 if(!first)first=child.operation_error;out->operation_error=first;out->cleanup_error=child.cleanup_error;if(!child.completed)return error?error:EBUSY;
 if(first&&!s->operation_error)s->operation_error=first;
 if(!s->external_strm&&s->reset_stage){error=ssx3_native_strm_reset_handoff_error(s->strm,&child);
  if(!first)first=child.operation_error;out->operation_error=first;if(child.cleanup_error&&!out->cleanup_error)out->cleanup_error=child.cleanup_error;
  if(!child.completed)return error?error:EBUSY;}
 s->reset_error=0;if(first&&!s->operation_error)s->operation_error=first;out->completed=1;return out->cleanup_error;
}
