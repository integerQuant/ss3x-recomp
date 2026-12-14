#include "rendering/textures/map_textures.h"
#include "services/io/async_file_load.h"
#include "services/io/scene_sync_io.h"
#include "rendering/frames/source.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int file_error(const struct ssx3_native_file_result *r)
{
 if(r->native_error)return r->native_error;
 switch(r->status){
 case SSX3_NATIVE_FILE_NOT_FOUND:return ENOENT;
 case SSX3_NATIVE_FILE_RESOURCE:return ENOMEM;
 case SSX3_NATIVE_FILE_UNSUPPORTED:return ENOTSUP;
 case SSX3_NATIVE_FILE_PRIORITY:return EAGAIN;
 case SSX3_NATIVE_FILE_INVALID:return EINVAL;
 default:return EIO;
 }
}
static int source(struct ssx3_map_textures *o)
{
 if(!o||!o->initialized||!o->files||!o->renderer)return EINVAL;
 if(!ssx3_native_file_is_designated_actor(o->files)||!ssx3_renderer_is_source(o->renderer))return EPERM;
 return 0;
}
/* Both archive operations really submit, wait and retire. Preserve provider
 * publication/consumption even if a later native wait reports failure. */
static int archive_job(struct ssx3_map_textures *o,struct ssx3_native_file_request *q)
{
 if(!ssx3_native_file_submit(o->files,q)){o->file_result=q->result;return file_error(&q->result);}
 int error=0,waited=ssx3_native_file_wait(o->files,q,&error);
 int retired=ssx3_native_file_retire(o->files,q);o->file_result=q->result;
 if(q->job==SSX3_NATIVE_FILE_MOUNT_BIGF&&q->result.provider)o->archive=q->result.provider;
 if(q->job==SSX3_NATIVE_FILE_UNMOUNT&&!q->input.unmount.provider)o->archive=NULL;
 if(!waited||!retired)return error?error:EIO;
 if(q->result.status==SSX3_NATIVE_FILE_RESOURCE||q->result.status==SSX3_NATIVE_FILE_UNSUPPORTED)
  return file_error(&q->result);
 /* 71310/71340 ignore a completed 175670/1756D0 game result. */
 return 0;
}
int ssx3_map_textures_open(struct ssx3_map_textures **out,struct ssx3_native_file_channel *files,
 struct ssx3_renderer *renderer,const struct ssx3_map_texture_catalog *catalog,const int32_t *priority)
{
 if(!out||*out||!files||!renderer||!catalog||!priority)return EINVAL;
 if(!ssx3_native_file_is_designated_actor(files)||!ssx3_renderer_is_source(renderer))return EPERM;
 struct ssx3_map_textures *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 *out=o;o->files=files;o->renderer=renderer;o->catalog=catalog;o->live_priority=priority;
 o->executing=1;uint32_t size=0;
 int found=ssx3_native_file_path_info(files,NULL,"data/ui/mapgfx.big",&size,&o->file_result);
 int error=0;
 if(found){
  /* Actual 71530..715D0 paths begin with '|'. This provider owns their
   * empty archive prefix; filenames never become guest lookup addresses. */
  struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
   .input.mount={"data/ui/mapgfx.big",""}};
  error=archive_job(o,&q);
 }else if(o->file_result.status!=SSX3_NATIVE_FILE_NOT_FOUND)error=file_error(&o->file_result);
 o->executing=0;if(error)return error;
 /* 71370 initializes exactly the five real slots after construction. */
 for(unsigned i=0;i<5;i++){
  o->slots[i].texture=-1;o->slots[i].retire_after=-1;o->slots[i].asynchronous=1;
 }
 o->initialized=1;return 0;
}
int32_t ssx3_map_texture_state(const struct ssx3_map_textures *o,unsigned slot)
{return o&&o->initialized&&slot<5?o->slots[slot].state:-1;}
int ssx3_map_texture_set_state(struct ssx3_map_textures *o,unsigned slot,int32_t value)
{
 int error=source(o);if(error)return error;if(slot>=5)return EINVAL;if(o->executing||o->slots[slot].reservation)return EBUSY;
 o->slots[slot].state=value;return 0;
}
int32_t ssx3_map_texture_find_idle(const struct ssx3_map_textures *o)
{if(!o||!o->initialized)return -1;for(unsigned i=0;i<5;i++)if(!o->slots[i].state&&!o->slots[i].reservation)return (int32_t)i;return -1;}
int ssx3_map_texture_reserve(struct ssx3_map_textures *o,const void *owner,int32_t *slot)
{
 int error=source(o);if(error)return error;if(!owner||!slot)return EINVAL;if(o->executing)return EBUSY;
 int32_t i=ssx3_map_texture_find_idle(o);if(i<0)return EBUSY;o->slots[i].reservation=owner;*slot=i;return 0;
}
int ssx3_map_texture_unreserve(struct ssx3_map_textures *o,const void *owner,unsigned slot)
{
 int error=source(o);if(error)return error;if(!owner||slot>=5)return EINVAL;if(o->executing)return EBUSY;
 if(o->slots[slot].reservation!=owner)return EINVAL;
 if(o->slots[slot].state||o->slots[slot].load||o->slots[slot].failed_file||o->slots[slot].publish_pending)return EBUSY;
 o->slots[slot].reservation=NULL;return 0;
}
static int queue(struct ssx3_map_textures *o,const void *owner,unsigned slot,const char *first,const char *name,uint8_t asynchronous)
{
 int error=source(o);if(error)return error;
 if(slot>=5||!first||!name)return EINVAL;
 if(o->executing||(o->slots[slot].reservation&&o->slots[slot].reservation!=owner)||o->slots[slot].load||o->slots[slot].failed_file||o->slots[slot].publish_pending)return EBUSY;
 struct ssx3_map_texture_slot *s=&o->slots[slot];
 char path[sizeof s->path];int n=snprintf(path,sizeof path,"%s%s.xsh",first,name);
 if(n<0||(size_t)n>=sizeof path)return ENAMETOOLONG;
 memcpy(s->path,path,(size_t)n+1);s->asynchronous=asynchronous;s->state=1;return 0;
}
int ssx3_map_texture_queue_mountain(struct ssx3_map_textures *o,unsigned slot,uint8_t asynchronous)
{return queue(o,NULL,slot,o&&o->catalog?o->catalog->peak[3]:NULL,"",asynchronous);}
int ssx3_map_texture_queue_peak(struct ssx3_map_textures *o,unsigned peak,unsigned slot,uint8_t asynchronous)
{return peak<4?queue(o,NULL,slot,o&&o->catalog?o->catalog->peak[peak]:NULL,"",asynchronous):EINVAL;}
int ssx3_map_texture_queue_mountain_owned(struct ssx3_map_textures *o,const void *owner,unsigned slot,uint8_t asynchronous)
{if(!o||slot>=5||!owner||o->slots[slot].reservation!=owner)return EINVAL;return queue(o,owner,slot,o->catalog?o->catalog->peak[3]:NULL,"",asynchronous);}
int ssx3_map_texture_queue_peak_owned(struct ssx3_map_textures *o,const void *owner,unsigned peak,unsigned slot,uint8_t asynchronous)
{if(!o||slot>=5||peak>=4||!owner||o->slots[slot].reservation!=owner)return EINVAL;return queue(o,owner,slot,o->catalog?o->catalog->peak[peak]:NULL,"",asynchronous);}
int ssx3_map_texture_queue_map(struct ssx3_map_textures *o,int32_t key,unsigned slot,uint8_t asynchronous)
{
 if(key<0)return 0;int error=source(o);if(error)return error;
 for(unsigned i=0;i<22;i++)if(o->catalog->maps[i].key==key)
  return queue(o,NULL,slot,"|",o->catalog->maps[i].name,asynchronous);
 return EINVAL;
}
int ssx3_map_texture_queue_map_owned(struct ssx3_map_textures *o,const void *owner,int32_t key,unsigned slot,uint8_t asynchronous)
{
 if(!o||slot>=5||!owner||o->slots[slot].reservation!=owner)return EINVAL;if(key<0)return 0;
 int error=source(o);if(error)return error;
 for(unsigned i=0;i<22;i++)if(o->catalog->maps[i].key==key)return queue(o,owner,slot,"|",o->catalog->maps[i].name,asynchronous);
 return EINVAL;
}
static int retire_image(struct ssx3_map_textures *o,struct ssx3_map_texture_slot *s)
{
 if(s->load||s->failed_file)return EBUSY;
 if(!s->bytes)return 0;
 int error=0;
 if(s->texture>=0){
  if(!ssx3_renderer_texture_remove(o->renderer,(unsigned)s->texture))return EBUSY;
 }else if(!s->native_error){
  /* Source would pass an invalid selector to 1D2820. Report it explicitly;
   * releasing genuinely unreferenced native bytes is still real cleanup. */
  error=EINVAL;
 }
 free(s->bytes);s->bytes=NULL;s->capacity=s->received=0;
 s->texture=-1;s->retire_after=0;s->publish_pending=0;s->native_error=0;return error;
}
static int start_read(struct ssx3_map_textures *o,struct ssx3_map_texture_slot *s)
{
 /* 71470 is reached after retirement of the preceding buffer. */
 if(s->bytes||s->load||s->failed_file)return EBUSY;
 s->capacity=0x84d0;s->received=0;s->bytes=malloc(s->capacity);
 s->state=2;s->native_error=0;
 if(!s->bytes){s->native_error=ENOMEM;return ENOMEM;}
 if(s->asynchronous){
  if(!ssx3_native_async_file_start(&s->load,o->files,s->path,s->bytes,s->capacity,&s->file_result))
   {s->native_error=file_error(&s->file_result);return s->native_error;}
 }else{
  if(!ssx3_scene_sync_read_attempt(o->files,s->path,s->bytes,s->capacity,*o->live_priority,
       &s->failed_file,&s->file_result)){
   s->native_error=file_error(&s->file_result);return s->native_error;
  }
  s->received=s->file_result.transferred;s->state=3;
  /* Original synchronous branch stops here; it does not invent the
   * asynchronous branch's later image publication. */
 }
 return 0;
}
static int join_read(struct ssx3_map_texture_slot *s)
{
 if(!s->load)return 0;
 size_t bytes=0;struct ssx3_native_file_result joined={0},closed={0};
 int completed=ssx3_native_async_file_join_attempt(s->load,&bytes,&joined);
 s->received=bytes;s->file_result=joined;
 int error=completed?0:file_error(&joined);
 if(!completed&&!ssx3_native_async_file_is_done(s->load))return error;
 int ok=ssx3_native_async_file_close(&s->load,&closed);
 /* Ordinary completed READ/CLOSE errors were ignored by 175FF0's caller.
  * A retained real operation is never treated as consumed. */
 if(s->load)return error?error:ok?EBUSY:file_error(&closed);
 return error;
}
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int publish_image(struct ssx3_map_textures *o,struct ssx3_map_texture_slot *s)
{
 int error=join_read(s);if(error){if(!s->load)s->native_error=error;return error;}
 if(s->received<24||memcmp(s->bytes,"SHPX",4)){s->native_error=EINVAL;return EINVAL;}
 /* 71520/717C1 consume the first entry's relative image offset. Do not
  * reinterpret or traverse unrelated collection records at runtime. */
 size_t offset=u32(s->bytes+20);if(offset>s->received||s->received-offset<4){s->native_error=EINVAL;return EINVAL;}
 int32_t texture=-1;
 /* Map SHPX images are immutable until this slot replaces/releases them.
  * Materialize an owned native image at this load boundary: the upload copies
  * every decoded level, and the slot retains its real GPU selector through
  * retirement. The original raw-source borrowing is not a native movie owner. */
 int ok=ssx3_renderer_texture_load_packed(o->renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,
  s->bytes+offset,s->received-offset,&texture,&s->texture_result);
 s->texture=texture;
 if(!ok){
  s->native_error=s->texture_result.service.native_error?s->texture_result.service.native_error:EIO;
  return s->native_error;
 }
 s->publish_pending=0;return 0;
}
int ssx3_map_textures_update(struct ssx3_map_textures *o)
{
 int error=source(o);if(error)return error;if(o->executing)return EBUSY;o->executing=1;
 for(unsigned i=0;i<5;i++){
  struct ssx3_map_texture_slot *s=&o->slots[i];
  int retained_error=s->native_error;
  if((s->state==0||s->state==1)&&o->renderer->source_frame_number>s->retire_after&&s->bytes){
   error=retire_image(o,s);if(error)break;
  }
  /* A reported upload failure does not revoke its later real retirement.
   * Report the failure after cleanup, and never replay that producer. */
  if(retained_error){error=retained_error;break;}
  if(s->publish_pending){error=publish_image(o,s);if(error)break;continue;}
  if(s->state==1&&o->renderer->source_frame_number>s->retire_after){
   error=start_read(o,s);if(error)break;
  }
  if(s->state==2&&s->load){
   int ready=0;error=ssx3_native_async_file_poll(s->load,&ready,&s->file_result);if(error)break;
   if(ready){
    s->state=3;s->publish_pending=1;
    error=publish_image(o,s);if(error)break;
   }
  }
 }
 o->executing=0;return error;
}
static int release_slot(struct ssx3_map_textures *o,struct ssx3_map_texture_slot *s)
{
 if(s->failed_file){
  if(!ssx3_scene_sync_close(o->files,*o->live_priority,&s->failed_file,&s->file_result))
   return file_error(&s->file_result);
 }
 if(s->state==2||s->load){
  /* 71640 joins via175FF0. It does not request cancellation or fabricate
   * completion of the actual child. Retained native failures remain owned. */
  int error=join_read(s);if(error)return error;
  free(s->bytes);s->bytes=NULL;s->capacity=s->received=0;s->publish_pending=0;
  s->state=0;s->native_error=0;return 0;
 }
 if(s->state==1){s->state=0;return 0;}
 if(s->state==3){
  /* A failed native publication has no pending Source producer to replay.
   * Actual partial images remain owned for reset/retirement. */
  s->publish_pending=0;
  uint32_t bits=(uint32_t)o->renderer->source_frame_number+14u;
  memcpy(&s->retire_after,&bits,sizeof bits);s->state=0;
 }
 return 0;
}
static int release_owned(struct ssx3_map_textures *o,const void *owner,unsigned slot)
{
 int error=source(o);if(error)return error;if(slot>=5)return EINVAL;if(o->executing)return EBUSY;
 if(o->slots[slot].reservation&&o->slots[slot].reservation!=owner)return EBUSY;
 o->executing=1;error=release_slot(o,&o->slots[slot]);o->executing=0;return error;
}
int ssx3_map_texture_release(struct ssx3_map_textures *o,unsigned slot){return release_owned(o,NULL,slot);}
int ssx3_map_texture_release_owned(struct ssx3_map_textures *o,const void *owner,unsigned slot)
{if(!o||slot>=5||!owner||o->slots[slot].reservation!=owner)return EINVAL;return release_owned(o,owner,slot);}
int ssx3_map_textures_release_all(struct ssx3_map_textures *o)
{
 int error=source(o);if(error)return error;if(o->executing)return EBUSY;o->executing=1;
 for(unsigned i=0;i<5;i++)if(o->slots[i].reservation){o->executing=0;return EBUSY;}
 for(unsigned i=0;i<5;i++){error=release_slot(o,&o->slots[i]);if(error)break;}
 o->executing=0;return error;
}
int ssx3_map_textures_reset(struct ssx3_map_textures *o)
{
 int error=source(o);if(error)return error;if(o->executing)return EBUSY;o->executing=1;
 for(unsigned i=0;i<5;i++)if(o->slots[i].reservation){o->executing=0;return EBUSY;}
 for(unsigned i=0;i<5;i++){error=retire_image(o,&o->slots[i]);if(error)break;}
 o->executing=0;return error;
}
int ssx3_map_textures_close(struct ssx3_map_textures **owner)
{
 if(!owner||!*owner)return EINVAL;struct ssx3_map_textures *o=*owner;
 if(!ssx3_native_file_is_designated_actor(o->files))return EPERM;
 for(unsigned i=0;i<5;i++)if(o->slots[i].reservation)return EBUSY;
 if(o->executing)return EBUSY;
 for(unsigned i=0;i<5;i++)if(o->slots[i].bytes||o->slots[i].load||o->slots[i].failed_file)return EBUSY;
 o->executing=1;uint32_t size=0;struct ssx3_native_file_result exists={0};
 int found=ssx3_native_file_path_info(o->files,NULL,"data/ui/mapgfx.big",&size,&exists);
 int error=0;
 if(!found&&exists.status!=SSX3_NATIVE_FILE_NOT_FOUND)error=file_error(&exists);
 if(!error&&found&&o->archive){
  struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,
   .input.unmount={o->archive}};
  error=archive_job(o,&q);
 }
 o->executing=0;if(error)return error;
 if(o->archive)return EBUSY;
 free(o);*owner=NULL;return 0;
}
