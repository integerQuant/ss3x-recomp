#include "replay/replay_frames.h"
#include "scripts/world/program.h"
#include "grid/resources/record12.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
static int references_valid(const struct ssx3_replay_frame *f)
{
 return f->program_count>f->program_capacity||(f->program_capacity&&!f->program_refs)||
  f->program_capacity>SIZE_MAX/sizeof *f->program_refs||f->collision_count>f->collision_capacity||(f->collision_capacity&&!f->collision_refs)||f->collision_capacity>SIZE_MAX/sizeof *f->collision_refs?EBADMSG:0;
}
static int backing_valid(const struct ssx3_replay_frame *f)
{
 if(!f||!f->payload)return EINVAL;
 if(f->capacity>UINTPTR_MAX-(uintptr_t)f->payload)return EOVERFLOW;
 return f->bytes>f->capacity?EBADMSG:0;
}
static void release_references(struct ssx3_replay_frame *f)
{
 for(size_t i=0;i<f->program_count;i++)ssx3_wscript_program_release(f->program_refs[i]);free(f->program_refs);f->program_refs=NULL;f->program_count=f->program_capacity=0;
 for(size_t i=0;i<f->collision_count;i++)ssx3_grid_record12_read_release(f->collision_refs[i]);free(f->collision_refs);f->collision_refs=NULL;f->collision_count=f->collision_capacity=0;
}
int ssx3_replay_frame_reset_metadata(struct ssx3_replay_frame *f)
{
 if(!f)return EINVAL;if(f->reference_borrowers||f->reference_owner)return EBUSY;int e=references_valid(f);if(e)return e;release_references(f);
 f->timed_source=NULL;f->timing=SSX3_FRAME_STANDARD;f->xbox_fade_records=0;f->flags=0;f->tick=0;f->sequence=-1;for(unsigned i=0;i<4;i++)f->offsets[i]=-1;
 f->write_cursor=f->read_cursor=NULL;f->bytes=0;return 0;
}
void ssx3_replay_frame_initialize(struct ssx3_replay_frame *f)
{
 f->next=f->previous=NULL;f->payload=NULL;f->capacity=0;f->encoding=SSX3_REPLAY_FRAME_UNSET;f->program_refs=NULL;f->program_count=f->program_capacity=0;f->collision_refs=NULL;f->collision_count=f->collision_capacity=0;f->reference_owner=NULL;f->reference_borrowers=f->borrowed_bytes=0;f->timed_source=NULL;f->timing=SSX3_FRAME_STANDARD;f->xbox_fade_records=0;f->flags=0;f->tick=0;f->sequence=-1;for(unsigned i=0;i<4;i++)f->offsets[i]=-1;f->write_cursor=f->read_cursor=NULL;f->bytes=0;
}
int ssx3_replay_frame_allocate(struct ssx3_replay_frame *f,uint32_t capacity)
{
 if(!f||!capacity)return EINVAL;if(f->payload||f->program_refs||f->collision_refs||f->reference_owner||f->reference_borrowers)return EBUSY;
 unsigned char *bytes=malloc(capacity);if(!bytes)return ENOMEM;
 f->payload=f->write_cursor=f->read_cursor=bytes;f->capacity=capacity;f->bytes=0;f->borrowed_bytes=0;f->xbox_fade_records=0;f->encoding=SSX3_REPLAY_FRAME_NATIVE_V1;return 0;
}
int ssx3_replay_frame_bind(struct ssx3_replay_frame *f,unsigned char *bytes,uint32_t count)
{
 if(!f||!bytes)return EINVAL;if(f->payload||f->program_refs||f->collision_refs||f->reference_owner||f->reference_borrowers)return EBUSY;
 f->payload=f->read_cursor=bytes;f->write_cursor=bytes+count;f->capacity=count;f->bytes=count;f->borrowed_bytes=1;f->encoding=SSX3_REPLAY_FRAME_ORIGINAL;return 0;
}
int ssx3_replay_frame_bind_native(struct ssx3_replay_frame *f,struct ssx3_replay_frame *owner,unsigned char *bytes,uint32_t count)
{
 if(!f||!owner||f==owner||!bytes||!owner->payload||owner->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||owner->reference_owner)return EINVAL;
 int e=backing_valid(owner);if(e)return e;e=references_valid(owner);if(e)return e;
 if(f->payload||f->program_refs||f->collision_refs||f->reference_owner||f->reference_borrowers)return EBUSY;
 uintptr_t base=(uintptr_t)owner->payload,ptr=(uintptr_t)bytes;if(ptr<base||ptr-base>owner->bytes||count>owner->bytes-(ptr-base))return ERANGE;
 if(owner->reference_borrowers==UINT_MAX)return EOVERFLOW;++owner->reference_borrowers;
 f->payload=f->read_cursor=bytes;f->write_cursor=NULL;f->capacity=f->bytes=count;f->borrowed_bytes=1;f->reference_owner=owner;f->xbox_fade_records=owner->xbox_fade_records;f->encoding=SSX3_REPLAY_FRAME_NATIVE_V1;return 0;
}
int ssx3_replay_frame_close(struct ssx3_replay_frame *f)
{
 if(!f)return EINVAL;if(f->reference_borrowers)return EBUSY;int e=references_valid(f);if(e)return e;
 if(f->reference_owner){if(!f->reference_owner->reference_borrowers)return EINVAL;--f->reference_owner->reference_borrowers;f->reference_owner=NULL;}
 release_references(f);if(!f->borrowed_bytes)free(f->payload);f->payload=f->write_cursor=f->read_cursor=NULL;
 f->capacity=0;f->bytes=0;f->borrowed_bytes=0;f->timed_source=NULL;f->timing=SSX3_FRAME_STANDARD;f->xbox_fade_records=0;f->encoding=SSX3_REPLAY_FRAME_UNSET;return 0;
}
void ssx3_replay_frame_rewind_read(struct ssx3_replay_frame *f){f->read_cursor=f->payload;}
int ssx3_replay_frame_rewind_write(struct ssx3_replay_frame *f)
{if(!f||!f->payload)return EINVAL;if(f->reference_borrowers||f->reference_owner)return EBUSY;int e=references_valid(f);if(e)return e;if(f->capacity>UINTPTR_MAX-(uintptr_t)f->payload)return EOVERFLOW;release_references(f);f->xbox_fade_records=0;f->write_cursor=f->payload;f->bytes=0;return 0;}
int ssx3_replay_frame_program_id(struct ssx3_replay_frame *f,const struct ssx3_wscript_program *program,uint32_t *id)
{
 if(!f||!f->payload||!program||!program->catalog_owner||!id||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;if(f->reference_owner||f->reference_borrowers)return EBUSY;
 int e=references_valid(f);if(e)return e;
 for(size_t i=0;i<f->program_count;i++)if(f->program_refs[i]==program){*id=(uint32_t)i+1;return 0;}
 if(f->program_count>=UINT32_MAX)return EOVERFLOW;
 if(f->program_count==f->program_capacity){size_t n=f->program_capacity?f->program_capacity*2:8;if(n<f->program_capacity||n>SIZE_MAX/sizeof *f->program_refs)return EOVERFLOW;
  const struct ssx3_wscript_program **refs=realloc(f->program_refs,n*sizeof *refs);if(!refs)return ENOMEM;f->program_refs=refs;f->program_capacity=n;}
 if(!ssx3_wscript_program_retain(program))return EOVERFLOW;f->program_refs[f->program_count]=program;*id=(uint32_t)++f->program_count;return 0;
}
int ssx3_replay_frame_program_get(const struct ssx3_replay_frame *f,uint32_t id,const struct ssx3_wscript_program **out)
{
 if(!f||!out||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;*out=NULL;const struct ssx3_replay_frame *owner=f->reference_owner?f->reference_owner:f;
 int e=references_valid(owner);if(e)return e;if(owner->reference_owner||owner->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(!id||id>owner->program_count||!owner->program_refs[id-1])return ENODATA;*out=owner->program_refs[id-1];return 0;
}
int ssx3_replay_frame_collision_id(struct ssx3_replay_frame *f,struct ssx3_grid_record12 *definition,uint32_t *id)
{
 if(!f||!f->payload||!definition||!definition->ready||definition->subtype!=3||!definition->count||!id||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;if(f->reference_owner||f->reference_borrowers)return EBUSY;
 int e=references_valid(f);if(e)return e;for(size_t i=0;i<f->collision_count;i++)if(f->collision_refs[i]==definition){*id=(uint32_t)i+1;return 0;}
 if(f->collision_count>=UINT32_MAX)return EOVERFLOW;
 if(f->collision_count==f->collision_capacity){size_t n=f->collision_capacity?f->collision_capacity*2:8;if(n<f->collision_capacity||n>SIZE_MAX/sizeof *f->collision_refs)return EOVERFLOW;
  struct ssx3_grid_record12 **refs=realloc(f->collision_refs,n*sizeof *refs);if(!refs)return ENOMEM;f->collision_refs=refs;f->collision_capacity=n;}
 e=ssx3_grid_record12_read_retain(definition);if(e)return e;f->collision_refs[f->collision_count]=definition;*id=(uint32_t)++f->collision_count;return 0;
}
int ssx3_replay_frame_collision_get(const struct ssx3_replay_frame *f,uint32_t id,struct ssx3_grid_record12 **out)
{
 if(!f||!out||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;*out=NULL;const struct ssx3_replay_frame *owner=f->reference_owner?f->reference_owner:f;
 int e=references_valid(owner);if(e)return e;if(owner->reference_owner||owner->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(!id||id>owner->collision_count||!owner->collision_refs[id-1])return ENODATA;*out=owner->collision_refs[id-1];return 0;
}
int ssx3_replay_frame_write(struct ssx3_replay_frame *f,const void *source,uint32_t count)
{
 if(!f||!f->payload||!f->write_cursor||(!source&&count))return EINVAL;if(f->reference_owner||f->reference_borrowers)return EBUSY;
 int e=backing_valid(f);if(e)return e;
 uintptr_t base=(uintptr_t)f->payload,cursor=(uintptr_t)f->write_cursor;if(cursor<base)return ENOSPC;size_t offset=(size_t)(cursor-base);
 if(offset!=f->bytes||offset>f->capacity||count>f->capacity-offset||count>UINT32_MAX-f->bytes)return ENOSPC;
 if(count)memcpy(f->write_cursor,source,count);
 f->write_cursor+=count;f->bytes+=count;return 0;
}
int ssx3_replay_frame_remaining(const struct ssx3_replay_frame *f,uint32_t *remaining)
{
 if(!remaining)return EINVAL;*remaining=0;
 int e=backing_valid(f);if(e)return e;if(!f->read_cursor)return EINVAL;
 uintptr_t base=(uintptr_t)f->payload,cursor=(uintptr_t)f->read_cursor;
 if(cursor<base||cursor-base>f->bytes)return ENODATA;
 *remaining=f->bytes-(uint32_t)(cursor-base);return 0;
}
int ssx3_replay_frame_read(struct ssx3_replay_frame *f,void *destination,uint32_t count)
{
 if(!f||!f->payload||!f->read_cursor||(!destination&&count))return EINVAL;
 int e=backing_valid(f);if(e)return e;
 uintptr_t base=(uintptr_t)f->payload,cursor=(uintptr_t)f->read_cursor;if(cursor<base)return ENODATA;size_t offset=(size_t)(cursor-base);
 if(offset>f->bytes||count>f->bytes-offset)return ENODATA;
 if(count)memcpy(destination,f->read_cursor,count);
 f->read_cursor+=count;return 0;
}
void ssx3_replay_frame_list_reset(struct ssx3_replay_frame_list *list)
{list->last=list->first=NULL;list->count=0;}
void ssx3_replay_frame_list_append(struct ssx3_replay_frame_list *list,struct ssx3_replay_frame *frame)
{
 frame->previous=list->last;frame->next=NULL;
 if(list->last)list->last->next=frame;
 list->last=frame;if(!list->first)list->first=frame;++list->count;
}
void ssx3_replay_frame_list_remove(struct ssx3_replay_frame_list *list,struct ssx3_replay_frame *frame)
{
 if(frame==list->first)list->first=frame->next;
 if(frame==list->last)list->last=frame->previous;
 if(frame->next)frame->next->previous=frame->previous;
 if(frame->previous)frame->previous->next=frame->next;
 frame->next=frame->previous=NULL;--list->count;
}
struct ssx3_replay_frame *ssx3_replay_frame_list_pop(struct ssx3_replay_frame_list *list)
{if(!list||!list->first)return NULL;struct ssx3_replay_frame *frame=list->first;ssx3_replay_frame_list_remove(list,frame);return frame;}
struct ssx3_replay_frame *ssx3_replay_frame_list_find(const struct ssx3_replay_frame_list *list,int32_t tick)
{
 if(!list||!list->first)return NULL;struct ssx3_replay_frame *frame=list->first,*next=frame->next;
 while(next){if(frame->tick==tick||(frame->tick<tick&&next->tick>tick))break;frame=next;next=frame->next;}
 return frame;
}
void ssx3_replay_frames_construct(struct ssx3_replay_frames *frames)
{
 for(unsigned i=0;i<16;i++)ssx3_replay_frame_initialize(&frames->frame[i]);
 ssx3_replay_frame_list_reset(&frames->recorded);ssx3_replay_frame_list_reset(&frames->available);
 frames->frame_count=0;frames->frame_capacity=frames->next_index=0;
}
int ssx3_replay_frames_allocate(struct ssx3_replay_frames *frames)
{
 if(!frames)return EINVAL;
 for(unsigned i=0;i<16;i++)if(frames->frame[i].payload||frames->frame[i].program_refs||frames->frame[i].collision_refs||frames->frame[i].reference_owner||frames->frame[i].reference_borrowers)return EBUSY;
 frames->frame_capacity=0x14000u;frames->frame_count=10;frames->next_index=0;
 for(int32_t i=0;i<frames->frame_count;i++){
  int error=ssx3_replay_frame_allocate(&frames->frame[i],frames->frame_capacity);if(error)return error;
 }
 return 0;
}
int ssx3_replay_frames_rebuild_available(struct ssx3_replay_frames *frames)
{
 int e=ssx3_replay_frames_can_close(frames);if(e)return e;
 for(int32_t i=0;i<frames->frame_count;i++){e=ssx3_replay_frame_reset_metadata(&frames->frame[i]);if(e)return e;}
 ssx3_replay_frame_list_reset(&frames->recorded);ssx3_replay_frame_list_reset(&frames->available);
 for(int32_t i=0;i<frames->frame_count;i++)ssx3_replay_frame_list_append(&frames->available,&frames->frame[i]);return 0;
}
int ssx3_replay_frames_can_close(const struct ssx3_replay_frames *frames)
{return ssx3_replay_frames_can_close_after_loan(frames,NULL);}
int ssx3_replay_frames_can_close_after_loan(const struct ssx3_replay_frames *frames,const struct ssx3_replay_frame *loan)
{
 if(!frames)return EINVAL;
 if(frames->frame_count<0||frames->frame_count>16)return ERANGE;
 for(unsigned i=0;i<16;i++){
  const struct ssx3_replay_frame *f=&frames->frame[i];
  unsigned owned=loan&&loan->reference_owner==f;
  if(f->reference_borrowers!=owned||f->reference_owner)return EBUSY;
  int e=references_valid(f);if(e)return e;
 }
 return 0;
}
int ssx3_replay_frames_close(struct ssx3_replay_frames *frames)
{
 int e=ssx3_replay_frames_can_close(frames);if(e)return e;
 for(unsigned i=0;i<16;i++){e=ssx3_replay_frame_close(&frames->frame[i]);if(e)return e;}
 ssx3_replay_frame_list_reset(&frames->recorded);ssx3_replay_frame_list_reset(&frames->available);frames->frame_count=0;frames->frame_capacity=frames->next_index=0;return 0;
}
