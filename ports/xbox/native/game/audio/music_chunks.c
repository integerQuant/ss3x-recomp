#include "audio/music_chunks.h"
#include "services/strm_owner.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int move_track_node(struct ssx3_native_music_track_node *node)
{
 if(!node||!node->owner)return EINVAL;struct ssx3_native_music_track *track=node->owner;
 if(!track->active_count)return EINVAL;
 if(track->active_first==node)track->active_first=node->next;
 if(track->active_last==node)track->active_last=node->previous;
 if(node->previous)node->previous->next=node->next;
 if(node->next)node->next->previous=node->previous;
 track->active_count--;
 node->next=track->free_first;node->previous=NULL;
 if(track->free_first)track->free_first->previous=node;else track->free_last=node;
 track->free_first=node;track->free_count++;
 if(track->last_created==node)track->last_created=NULL;
 return 0;
}
/* 18F930 moves actual playback nodes from the active list to the owner's
 * free list. Preserve the remaining amount if a native admission fails. */
static int progress(struct ssx3_native_music_track *context,uint32_t *amount)
{
 if(!context||!amount)return EINVAL;uint32_t remaining=*amount;unsigned iteration=1;
 for(;;){
  struct ssx3_native_music_track_node *node=context->active_first;
  if(!node){*amount=remaining;return EINVAL;}
  uint32_t consumed=remaining>node->remaining?node->remaining:remaining;
  uint32_t excess=remaining-consumed;
  node->processed+=consumed;node->remaining-=consumed;remaining=excess;
  if(node->processed>=node->total){int error=move_track_node(node);if(error){*amount=remaining;return error;}}
  if(!remaining){*amount=0;return 0;}
  if(++iteration>200){node=context->active_first;if(!node){*amount=remaining;return EINVAL;}
   int error=move_track_node(node);if(error){*amount=remaining;return error;}*amount=0;return 0;}
 }
}

int ssx3_native_music_chunk_events_open(struct ssx3_native_music_chunk_events *events,size_t capacity)
{
 if(!events||!capacity||capacity>SIZE_MAX/sizeof(*events->items))return EINVAL;
 struct ssx3_native_music_chunk_event *items=calloc(capacity,sizeof(*items));
 if(!items)return ENOMEM;
 struct ssx3_native_music_callback_loan *loans=calloc(capacity,sizeof(*loans));
 if(!loans){free(items);return ENOMEM;}
 *events=(struct ssx3_native_music_chunk_events){.items=items,.loans=loans,.capacity=capacity,.next_token=1};return 0;
}
static struct ssx3_native_music_chunk_event *find_event(struct ssx3_native_music_chunk_events *events,uint64_t token)
{for(size_t i=0;i<events->count;i++)if(events->items[i].token==token)return &events->items[i];return NULL;}
/* The original only clears its vector after a successful dispatch. Native
 * callback failure is additional: remove only events whose actual effects
 * already completed, retaining all other events in source order. */
static int compact_completed(struct ssx3_native_music_chunk_events *events)
{
 size_t out=0;
 for(size_t i=0;i<events->count;i++){
  struct ssx3_native_music_chunk_event event=events->items[i];
  if(event.completed){
   bool committed=false;int error=event.kind==SSX3_NATIVE_MUSIC_SEGMENT_RETURN?ssx3_native_strm_segment_unpin_attempt(event.segment,&committed):0;
   if(error){if(committed&&!events->cleanup_error)events->cleanup_error=error;size_t next=i+(committed?1u:0u);memmove(events->items+out,events->items+next,(events->count-next)*sizeof(*events->items));events->count=out+(events->count-next);return error;}
  }else events->items[out++]=event;
 }
 events->count=out;return 0;
}
static int dispatch_events(struct ssx3_native_music_chunk_events *events)
{
 if(!events||!events->items)return EINVAL;
 if(events->dispatch_depth==UINT_MAX)return EOVERFLOW;
 events->dispatch_depth++;
 for(size_t j=0;j<events->capacity;j++)if(events->loans[j].segment&&!events->loans[j].active){
  bool committed=false;int error=ssx3_native_strm_segment_unpin_attempt(events->loans[j].segment,&committed);
  if(committed){events->loans[j].segment=NULL;if(error&&!events->cleanup_error)events->cleanup_error=error;}
  if(error){compact_completed(events);events->dispatch_depth--;return error;}
 }
 size_t i=0;
 while(i<events->count){
  struct ssx3_native_music_chunk_event event=events->items[i];
  if(event.completed){++i;continue;}
  if(!event.owner||event.owner->callback_depth==UINT_MAX){int error=event.owner?EOVERFLOW:EINVAL;compact_completed(events);events->dispatch_depth--;return error;}
  event.owner->callback_depth++;
  int error=0;bool completed=false;
  if(event.kind==SSX3_NATIVE_MUSIC_SEGMENT_RETURN){
   size_t loan=0;while(loan<events->capacity&&events->loans[loan].segment)loan++;
   if(loan==events->capacity)error=EOVERFLOW;
   else {bool committed=false;error=ssx3_native_strm_segment_pin_attempt(event.segment,&committed);
    if(committed)events->loans[loan]=(struct ssx3_native_music_callback_loan){event.segment,false};
    if(error&&!events->cleanup_error)events->cleanup_error=error;}
   if(!error){events->loans[loan].active=true;
    struct ssx3_native_strm_retirement returned={0};error=ssx3_native_strm_segment_return_continue(event.segment,&returned);
    completed=returned.completed;
    if(returned.operation_error&&!events->operation_error)events->operation_error=returned.operation_error;
    if(returned.cleanup_error&&!events->cleanup_error)events->cleanup_error=returned.cleanup_error;
    bool unpinned=false;int unpin_error=ssx3_native_strm_segment_unpin_attempt(event.segment,&unpinned);
    if(unpinned){events->loans[loan].segment=NULL;if(unpin_error&&!events->cleanup_error)events->cleanup_error=unpin_error;}
    events->loans[loan].active=false;if(!error)error=unpin_error;}
  }else if(event.kind==SSX3_NATIVE_MUSIC_PROGRESS){
   error=progress(event.owner->track,&event.samples);
   if(error&&!events->cleanup_error)events->cleanup_error=error;completed=!error;
  }else error=EINVAL;
  struct ssx3_native_music_chunk_event *live=find_event(events,event.token);
  if(live){if(error&&event.kind==SSX3_NATIVE_MUSIC_PROGRESS)live->samples=event.samples;
   if(completed)live->completed=true;}
  event.owner->callback_depth--;
  if(error){int compact_error=compact_completed(events);events->dispatch_depth--;return error?error:compact_error;}
  ++i;
 }
 while(events->count){size_t j=events->count-1;
  bool committed=false;int error=events->items[j].kind==SSX3_NATIVE_MUSIC_SEGMENT_RETURN?ssx3_native_strm_segment_unpin_attempt(events->items[j].segment,&committed):0;
  if(!error||committed)events->count=j;
  if(error&&committed&&!events->cleanup_error)events->cleanup_error=error;
  if(error){compact_completed(events);events->dispatch_depth--;return error;}}
 events->dispatch_depth--;return 0;
}
static int events_dispatch_continue(struct ssx3_native_music_chunk_events *events,struct ssx3_native_strm_retirement *out,int cleanup)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};
 if(!events||!events->items)return EINVAL;if(events->dispatch_depth)return EBUSY;
 if(events->dispatch_active&&events->cleanup_dispatch&&!cleanup)return EBUSY;
 if(!events->dispatch_active){events->dispatch_active=1;events->cleanup_dispatch=cleanup;}
 else if(cleanup&&!events->cleanup_dispatch){
  if(events->cleanup_error&&!events->operation_error)events->operation_error=events->cleanup_error;
  events->cleanup_error=0;events->cleanup_dispatch=1;
 }
 int error=dispatch_events(events);
 if(!cleanup){if(events->cleanup_error&&!events->operation_error)events->operation_error=events->cleanup_error;events->cleanup_error=0;}
 out->operation_error=events->operation_error;out->cleanup_error=events->cleanup_error;
 int busy=events->count||events->dispatch_depth;
 for(size_t i=0;i<events->capacity;i++)if(events->loans[i].segment&&!events->loans[i].active)busy=1;
 if(!busy){out->completed=1;events->dispatch_active=events->cleanup_dispatch=0;events->operation_error=events->cleanup_error=0;return out->cleanup_error;}
 return error?error:EBUSY;
}
int ssx3_native_music_chunk_events_dispatch_continue(struct ssx3_native_music_chunk_events *events,struct ssx3_native_strm_retirement *out)
{return events_dispatch_continue(events,out,1);}
int ssx3_native_music_chunk_events_dispatch(struct ssx3_native_music_chunk_events *events)
{
 struct ssx3_native_strm_retirement out={0};int error=events_dispatch_continue(events,&out,0);
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_native_music_chunk_events_close(struct ssx3_native_music_chunk_events *events)
{
 if(!events||!events->items)return EINVAL;
 if(events->dispatch_depth||events->count||events->owners)return EBUSY;
 for(size_t i=0;i<events->capacity;i++)if(events->loans[i].segment)return EBUSY;
 free(events->loans);free(events->items);memset(events,0,sizeof(*events));return 0;
}
int ssx3_native_music_chunks_open(struct ssx3_native_music_chunks *q,struct ssx3_native_music_chunk_events *events,size_t capacity,unsigned channels,int reference,struct ssx3_native_music_track *track)
{
 if(!q||q->slots||!events||!events->items||capacity<2||capacity>INT16_MAX||channels>6||reference< -1||(channels?reference>=(int)channels:reference!=-1)||!track||capacity>SIZE_MAX/sizeof(*q->slots))return EINVAL;
 if(events->owners==SIZE_MAX)return EOVERFLOW;
 struct ssx3_native_music_chunk *slots=calloc(capacity,sizeof(*slots));if(!slots)return ENOMEM;
 events->owners++;
 *q=(struct ssx3_native_music_chunks){.events=events,.slots=slots,.capacity=capacity,.channels=channels,.reference_channel=reference,.track=track};return 0;
}
int ssx3_native_music_chunks_configure(struct ssx3_native_music_chunks *q,unsigned channels,int reference)
{
 if(q&&q->reset_active)return EBUSY;
 if(!q||!q->slots||!channels||channels>6||reference< -1||reference>=(int)channels)return EINVAL;
 for(unsigned i=0;i<q->channels;i++)if(q->queued[i])return EBUSY;
 if(q->retired!=q->written||q->callback_depth||q->reset_segment)return EBUSY;
 for(size_t i=0;i<q->events->count;i++)if(q->events->items[i].owner==q)return EBUSY;
 q->channels=channels;q->reference_channel=reference;
 q->write_slot=q->retire_slot=0;q->written=q->retired=q->released=q->queued_samples=q->in_flight_samples=0;
 memset(q->read_slot,0,sizeof q->read_slot);memset(q->queued,0,sizeof q->queued);memset(q->consumed,0,sizeof q->consumed);return 0;
}
int ssx3_native_music_chunks_put(struct ssx3_native_music_chunks *q,struct ssx3_native_strm_segment *segment,const uint8_t *const *channels,uint32_t samples,bool continuation)
{
 if(q&&q->reset_active)return EBUSY;
 if(!q||!q->slots||!q->channels||!segment||!channels||!samples||samples>INT32_MAX)return EINVAL;
 uintptr_t base=(uintptr_t)segment->bytes;
 if(!segment->bytes||segment->extent>UINTPTR_MAX-base)return EINVAL;
 uintptr_t end=base+segment->extent;
 for(unsigned i=0;i<q->channels;i++){
  uintptr_t address=(uintptr_t)channels[i];
  if(address<base||address>=end)return EINVAL;
 }
 for(unsigned i=0;i<q->channels;i++)if(q->queued[i]>=q->capacity-1)return EAGAIN;
 struct ssx3_native_music_chunk *slot=&q->slots[q->write_slot];
 *slot=(struct ssx3_native_music_chunk){.segment=segment,.sequence=q->written,.samples=samples,.continuation=continuation};
 for(unsigned i=0;i<q->channels;i++){slot->channel[i]=channels[i];q->queued[i]++;}
 q->queued_samples+=samples;q->written++;q->write_slot=(q->write_slot+1)%q->capacity;return 0;
}
int ssx3_native_music_chunks_get(struct ssx3_native_music_chunks *q,unsigned channel,struct ssx3_native_music_chunk_view *out,bool *available)
{
 if(q&&q->reset_active)return EBUSY;
 if(!q||!q->slots||channel>=q->channels||!out||!available)return EINVAL;
 bool retire=true;
 for(unsigned i=0;i<q->channels;i++)if(q->consumed[i]<=q->retired){retire=false;break;}
 if(retire){
  if(q->events->count==q->events->capacity)return ENOSPC;
  if(q->events->next_token==UINT64_MAX)return EOVERFLOW;
  size_t loan=0;while(loan<q->events->capacity&&q->events->loans[loan].segment)loan++;
  if(loan==q->events->capacity)return EOVERFLOW;
  struct ssx3_native_strm_segment *segment=q->slots[q->retire_slot].segment;
  bool committed=false;int error=ssx3_native_strm_segment_pin_attempt(segment,&committed);
  if(error){if(committed)q->events->loans[loan]=(struct ssx3_native_music_callback_loan){segment,false};if(!q->events->operation_error)q->events->operation_error=error;return error;}
  q->events->items[q->events->count++]=(struct ssx3_native_music_chunk_event){.owner=q,.kind=SSX3_NATIVE_MUSIC_SEGMENT_RETURN,.segment=q->slots[q->retire_slot].segment,.token=q->events->next_token++};
  q->retire_slot=(q->retire_slot+1)%q->capacity;q->retired++;
 }
 if(!q->queued[channel]){*available=false;return 0;}
 struct ssx3_native_music_chunk *slot=&q->slots[q->read_slot[channel]];
 uintptr_t begin=(uintptr_t)slot->channel[channel];
 uintptr_t end=(uintptr_t)slot->segment->bytes+slot->segment->extent;
 for(unsigned i=0;i<q->channels;i++){
  uintptr_t next=(uintptr_t)slot->channel[i];if(next>begin&&next<end)end=next;
 }
 *out=(struct ssx3_native_music_chunk_view){.bytes=slot->channel[channel],
  .bytes_available=end-begin,
  .segment=slot->segment,.samples=slot->samples,.continuation=slot->continuation};
 q->read_slot[channel]=(q->read_slot[channel]+1)%q->capacity;q->queued[channel]--;q->consumed[channel]++;
 bool all=true;for(unsigned i=0;i<q->channels;i++)if(q->consumed[i]<=q->released){all=false;break;}
 if(all){q->released++;q->queued_samples-=slot->samples;q->in_flight_samples+=slot->samples;}
 *available=true;return 0;
}
int ssx3_native_music_chunks_consume(struct ssx3_native_music_chunks *q,unsigned channel,uint32_t samples)
{
 if(q&&q->reset_active)return EBUSY;
 if(!q||!q->slots||channel>=q->channels)return EINVAL;
 if((int)channel!=q->reference_channel)return 0;
 if(q->events->count==q->events->capacity)return ENOSPC;
 if(q->events->next_token==UINT64_MAX)return EOVERFLOW;
 q->in_flight_samples-=samples;
 q->events->items[q->events->count++]=(struct ssx3_native_music_chunk_event){.owner=q,.kind=SSX3_NATIVE_MUSIC_PROGRESS,.samples=samples,.token=q->events->next_token++};
 return 0;
}
size_t ssx3_native_music_chunks_available(const struct ssx3_native_music_chunks *q)
{
 if(!q||!q->slots||!q->channels)return 0;size_t maximum=0;
 for(unsigned i=0;i<q->channels;i++)if(q->queued[i]>maximum)maximum=q->queued[i];
 return q->capacity-maximum-1;
}
int ssx3_native_music_chunks_close(struct ssx3_native_music_chunks *q)
{
 if(!q||!q->slots)return EINVAL;
 if(q->reset_active)return EBUSY;
 for(unsigned i=0;i<q->channels;i++)if(q->queued[i])return EBUSY;
 if(q->retired!=q->written||q->callback_depth||q->reset_segment)return EBUSY;
 for(size_t i=0;i<q->events->count;i++)if(q->events->items[i].owner==q)return EBUSY;
 q->events->owners--;free(q->slots);memset(q,0,sizeof(*q));return 0;
}
int ssx3_native_music_chunks_discard_stopped(struct ssx3_native_music_chunks *q)
{
 if(!q||!q->slots)return EINVAL;
 if(q->reset_active||q->callback_depth||q->events->dispatch_depth||q->reset_segment)return EBUSY;
 for(size_t i=0;i<q->events->count;i++)if(q->events->items[i].owner==q)return EBUSY;
 q->events->owners--;free(q->slots);memset(q,0,sizeof(*q));return 0;
}

static int reset_chunks(struct ssx3_native_music_chunks *q)
{
 if(!q||!q->slots||!q->events)return EINVAL;
 if(q->callback_depth||q->events->dispatch_depth)return EBUSY;
 if(q->reset_segment){
  struct ssx3_native_strm_segment *segment=q->reset_segment;
  int error=pthread_mutex_lock(&segment->owner->lock);if(error)return error;
  bool returned=segment->returned;error=pthread_mutex_unlock(&segment->owner->lock);if(error)return error;
  if(returned&&!q->reset_advanced){q->slots[q->retire_slot].segment=NULL;q->retire_slot=(q->retire_slot+1)%q->capacity;q->retired++;q->reset_advanced=true;}
  bool unpinned=false;error=ssx3_native_strm_segment_unpin_attempt(segment,&unpinned);
  if(unpinned){q->events->loans[q->reset_loan].segment=NULL;q->events->loans[q->reset_loan].active=false;q->reset_segment=NULL;q->reset_advanced=false;}
  if(error){if(unpinned&&!q->reset_cleanup_error)q->reset_cleanup_error=error;return error;}
 }
 struct ssx3_native_strm_retirement dispatched={0};int error=ssx3_native_music_chunk_events_dispatch_continue(q->events,&dispatched);
 if(dispatched.operation_error&&!q->reset_operation_error)q->reset_operation_error=dispatched.operation_error;
 if(dispatched.cleanup_error&&!q->reset_cleanup_error)q->reset_cleanup_error=dispatched.cleanup_error;
 if(!dispatched.completed)return error?error:EBUSY;
 while(q->retired!=q->written){
  struct ssx3_native_music_chunk *slot=&q->slots[q->retire_slot];
  struct ssx3_native_strm_segment *segment=slot->segment;
  if(!segment)return EINVAL;
  size_t loan=0;while(loan<q->events->capacity&&q->events->loans[loan].segment)loan++;
  if(loan==q->events->capacity)return EOVERFLOW;
  bool pinned=false;error=ssx3_native_strm_segment_pin_attempt(segment,&pinned);
  if(pinned)q->events->loans[loan]=(struct ssx3_native_music_callback_loan){segment,false};
  if(error){if(!q->reset_cleanup_error)q->reset_cleanup_error=error;return error;}
  q->events->loans[loan].active=true;
  struct ssx3_native_strm_retirement returned={0};error=ssx3_native_strm_segment_return_continue(segment,&returned);
  if(returned.operation_error&&!q->reset_operation_error)q->reset_operation_error=returned.operation_error;
  if(returned.cleanup_error&&!q->reset_cleanup_error)q->reset_cleanup_error=returned.cleanup_error;
  if(returned.completed){slot->segment=NULL;q->retire_slot=(q->retire_slot+1)%q->capacity;q->retired++;}
  bool unpinned=false;int unpin_error=ssx3_native_strm_segment_unpin_attempt(segment,&unpinned);
  if(unpinned){q->events->loans[loan].segment=NULL;q->events->loans[loan].active=false;
   if(unpin_error&&!q->reset_cleanup_error)q->reset_cleanup_error=unpin_error;}
  else {q->reset_segment=segment;q->reset_loan=loan;q->reset_advanced=returned.completed;}
  if(error)return error;if(unpin_error)return unpin_error;

 }
 struct ssx3_native_music_chunk_events *events=q->events;
 struct ssx3_native_music_track *track=q->track;
 struct ssx3_native_music_chunk *slots=q->slots;size_t capacity=q->capacity;
 memset(slots,0,capacity*sizeof(*slots));
 int operation=q->reset_operation_error,cleanup=q->reset_cleanup_error;
 *q=(struct ssx3_native_music_chunks){.events=events,.slots=slots,.capacity=capacity,.reference_channel=-1,.track=track,.reset_active=2,.reset_operation_error=operation,.reset_cleanup_error=cleanup};
 return 0;
}

int ssx3_native_music_chunks_reset_continue(struct ssx3_native_music_chunks *q,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!q||!q->slots)return EINVAL;
 if(!q->reset_active){q->reset_active=1;q->reset_operation_error=q->reset_cleanup_error=0;}
 int error=reset_chunks(q);out->operation_error=q->reset_operation_error;out->cleanup_error=q->reset_cleanup_error;
 if(q->reset_active==2){out->completed=1;q->reset_active=0;q->reset_operation_error=q->reset_cleanup_error=0;return out->cleanup_error;}
 return error?error:EBUSY;
}
int ssx3_native_music_chunks_reset(struct ssx3_native_music_chunks *q)
{
 struct ssx3_native_strm_retirement out={0};int error=ssx3_native_music_chunks_reset_continue(q,&out);
 return out.completed&&out.operation_error?out.operation_error:error;
}

int ssx3_native_music_chunks_reset_handoff_error(struct ssx3_native_music_chunks *q,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!q||!q->slots)return EINVAL;
 if(q->callback_depth||q->events->dispatch_depth)return EBUSY;
 int first=q->reset_cleanup_error;q->reset_cleanup_error=0;
 if(first&&!q->reset_operation_error)q->reset_operation_error=first;
 if(q->reset_active&&q->events->dispatch_active&&q->events->cleanup_dispatch){int shared=q->events->cleanup_error;
  q->events->cleanup_error=0;if(shared&&!q->events->operation_error)q->events->operation_error=shared;if(!first)first=shared;}
 out->operation_error=first;out->completed=1;return 0;
}
