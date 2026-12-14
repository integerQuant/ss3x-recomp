#include "grid/avalanche/owner.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <xmmintrin.h>
#include "grid/objects/object.h"
static struct ssx3_avalanche_tuning process_tuning={.playback_enabled=1,.playback_step=0x1.26e978p-7f,.particle_color_scale=1.0f,.update_requested=1};
struct ssx3_avalanche_tuning *ssx3_avalanche_process_tuning(void){return &process_tuning;}
int ssx3_avalanche_construct_initial(struct ssx3_avalanche_owner *o)
{
 if(!o)return EINVAL;
 if(o->constructed)return EBUSY;
 /* This represents the real process initial state; it is not a reset after
  * gameplay and must not be used to erase an existing Avalanche owner. */
 memset(o,0,sizeof *o);
 for(size_t i=0;i<64;i++){
  int e=ssx3_game_derived_particle_open_static(&o->nodes[i].effect);
  if(e){while(i)ssx3_game_derived_particle_close(&o->nodes[--i].effect);return e;}
 }
 o->constructed=1;return 0;
}
int ssx3_avalanche_snapshot_transform(const struct ssx3_avalanche_owner *o,
 const struct ssx3_grid_object *object,float matrix[16])
{
 if(!o||!o->constructed||!object||!matrix)return EINVAL;
 for(size_t i=0;i<64;i++){
  const struct ssx3_avalanche_node *n=&o->nodes[i];
  if(!n->definition||n->definition->object!=object)continue;
  __m128 scale=_mm_set1_ps(n->scale);
  for(size_t row=0;row<4;row++)_mm_storeu_ps(matrix+row*4,_mm_mul_ps(_mm_loadu_ps(n->sound_matrix+row*4),scale));
  memcpy(matrix+12,n->sound_position,16);return 0;
 }
 return 0;
}
int ssx3_avalanche_close_empty(struct ssx3_avalanche_owner *o)
{
 if(!o||!o->constructed)return EINVAL;
 if(o->restore_active||o->clear_active||o->install||o->resource||o->definitions||o->file)return EBUSY;
 for(size_t i=0;i<16;i++)if(o->active_instances[i])return EBUSY;
 for(size_t i=0;i<64;i++)if(o->nodes[i].definition||o->nodes[i].reset_pending||o->nodes[i].retire_error)return EBUSY;
 for(size_t i=0;i<64;i++){int e=ssx3_game_derived_particle_close(&o->nodes[i].effect);if(e)return e;}
 while(o->retained_samples){
  struct ssx3_avalanche_node_definition *n=o->retained_samples;
  o->retained_samples=n->next;free((void *)n->samples);free(n);
 }
 memset(o,0,sizeof *o);return 0;
}

#include <math.h>
#include <stdlib.h>
static uint16_t read16(const unsigned char *p)
{return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int walk_resource(struct ssx3_avalanche_owner *o,int commit)
{
 size_t at=8;const unsigned char *data=o->resource;size_t size=o->resource_size;
 if(size<8)return EINVAL;
 for(struct ssx3_avalanche_definition_root *r=o->definitions;r;r=r->next){
  for(struct ssx3_avalanche_node_definition *n=r->nodes;n;n=n->next){
   if(!isfinite(n->duration)||n->duration<0||n->duration>214748352.0f)return ENOTSUP;
   size_t count=(size_t)(int32_t)n->duration;
   if(at>size||size-at<16||count>(size-at-16)/10)return EINVAL;
   if(commit){
    for(unsigned i=0;i<3;i++){uint32_t bits=read32(data+at+4+i*4);memcpy(&n->position[i],&bits,4);}
    n->position[3]=1.0f;
    if(n->samples_owned)free((void *)n->samples);
    n->samples=data+at+16;n->samples_owned=0;
   }
   at+=16+count*10;
  }
  if(at>size||size-at<4)return EINVAL;
  uint16_t count=read16(data+at),thresholds=read16(data+at+2);at+=4;
  if(count>r->event_capacity||thresholds>r->threshold_capacity||
     (count&&!r->events)||(thresholds&&!r->thresholds))return ENOTSUP;
  if((size_t)count>(size-at)/8)return EINVAL;
  if(commit){r->event_count=count;r->threshold_count=thresholds;}
  for(size_t i=0;i<count;i++,at+=8)if(commit){r->events[i].value=read32(data+at);r->events[i].binding=NULL;}
  if((size_t)thresholds>(size-at)/4)return EINVAL;
  for(size_t i=0;i<thresholds;i++,at+=4)if(commit){r->thresholds[i].high=read16(data+at);r->thresholds[i].low=read16(data+at+2);}
  /* Source clears +0C again after initializing that record's entries. */
  if(commit)r->event_count=0;
 }
 return 0;
}
int ssx3_avalanche_bind_resource(struct ssx3_avalanche_owner *o)
{
 if(!o||!o->constructed)return EINVAL;
 if(o->clear_active||(o->install&&!o->install_internal)||(o->restore_active&&!o->restore_internal))return EBUSY;
 if(!o->definitions||o->resource_bound)return 0;
 if(o->borrowed_retired)return ENOTSUP;
 if(!o->resource)return 0;
 int e=walk_resource(o,0);if(e)return e;
 e=walk_resource(o,1);if(!e)o->resource_bound=1;return e;
}

int ssx3_avalanche_clear_definitions_owned_continue(struct ssx3_avalanche_owner *o,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!retained)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!o||!o->constructed||!caller)return EINVAL;if(o->clear_active&&o->clear_owner!=caller)return EBUSY;if(o->clear_active){*retained=1;*out=o->clear_retirement;}
 if((o->install&&!o->install_internal)||(o->restore_active&&!o->restore_internal))return EBUSY;
 /* 138A60 retires every real instance before freeing definitions. */
 if(!o->clear_active){o->clear_active=1;o->clear_owner=caller;*retained=1;o->clear_cursor=0;o->clear_error=0;o->clear_retirement=(struct ssx3_sound_cancel_outcome){0};}
 while(o->clear_cursor<16){size_t i=o->clear_cursor;struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_avalanche_retire_instance_outcome(o,i,&child);
  if(child.operation_error&&!o->clear_retirement.operation_error)o->clear_retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!o->clear_retirement.cleanup_error)o->clear_retirement.cleanup_error=child.cleanup_error;
  if(o->active_instances[i]&&o->active_instances[i]->retire_error&&!o->clear_error)o->clear_error=o->active_instances[i]->retire_error;
  *out=o->clear_retirement;if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error&&!o->clear_error;return e?e:EBUSY;}
  if(e&&!o->clear_error)o->clear_error=e;if(e&&!child.operation_error&&!child.cleanup_error&&!o->clear_retirement.cleanup_error)o->clear_retirement.cleanup_error=e;++o->clear_cursor;
 }
 for(size_t i=0;i<64;i++)if(o->nodes[i].definition){*out=o->clear_retirement;return EBUSY;}
 /* Source loses separately allocated samples in the borrowed-wire case.
  * Keep that allocation alive until process retirement. */
 struct ssx3_avalanche_definition_root *r=o->definitions;
 while(r){
  struct ssx3_avalanche_definition_root *next=r->next;
  struct ssx3_avalanche_node_definition *n=r->nodes;
  while(n){struct ssx3_avalanche_node_definition *after=n->next;
   if(n->object_loan){ssx3_grid_object_query_release(n->object);n->object_loan=0;}
   if(!o->resource_owned&&n->samples_owned){
    n->next=o->retained_samples;o->retained_samples=n;
   }else{
    if(n->samples_owned)free((void *)n->samples);
    free(n);
   }
   n=after;
  }
  free(r->events);free(r->thresholds);free(r);r=next;
 }
 o->definitions=NULL;o->resource_bound=0;
 memset(o->definition_lookup,0,sizeof o->definition_lookup);o->definition_count=0;
 if(o->resource_owned){free((void *)o->resource);o->resource=NULL;o->resource_size=0;o->resource_owned=0;}
 o->loading=0;int error=o->clear_error;o->clear_error=0;o->clear_cursor=0;o->clear_active=0;o->clear_owner=NULL;*retained=0;*out=o->clear_retirement;if(error&&!out->operation_error&&!out->cleanup_error)out->cleanup_error=error;out->completed=1;o->clear_retirement=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;
}
int ssx3_avalanche_clear_definitions_join_owned_continue(struct ssx3_avalanche_owner *o,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!caller)return EINVAL;
 if(!o->clear_active||o->clear_owner!=caller){out->completed=1;return 0;}
 int retained=0;return ssx3_avalanche_clear_definitions_owned_continue(o,caller,&retained,out);
}
int ssx3_avalanche_clear_definitions_continue(struct ssx3_avalanche_owner *o,int *done)
{if(!done)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int retained=0;int e=ssx3_avalanche_clear_definitions_owned_continue(o,o,&retained,&out);*done=out.completed;return out.completed&&out.operation_error?out.operation_error:e;}
int ssx3_avalanche_clear_definitions(struct ssx3_avalanche_owner *o)
{int done=0;return ssx3_avalanche_clear_definitions_continue(o,&done);}

int ssx3_avalanche_install_borrowed_continue(struct ssx3_avalanche_install *op,
 struct ssx3_avalanche_owner *o,const void *bytes,size_t size,int *done)
{
 if(!done)return EINVAL;*done=0;
 if(!op||!o||!o->constructed||!bytes||size<4)return EINVAL;
 if(op->phase){if(op->owner!=o||op->bytes!=bytes||op->size!=size)return EBUSY;
  if(op->phase==4){*done=1;return op->error;}if(o->install!=op)return EINVAL;
 }else{
  if(o->restore_active||o->clear_active||o->install)return EBUSY;
  *op=(struct ssx3_avalanche_install){.owner=o,.bytes=bytes,.size=size,.phase=1};o->install=op;
 }
 if(op->cancelling)return EBUSY;
 if(op->error)return op->error;
 if(op->phase==1){int ready=0;o->install_internal=1;
  int error=ssx3_avalanche_clear_definitions_continue(o,&ready);o->install_internal=0;
  if(o->clear_error&&!op->error)op->error=o->clear_error;
  if(!ready)return error?error:EBUSY;op->phase=2;
  if(error&&!op->error)op->error=error;if(op->error)return op->error;
 }
 if(op->phase==2){
  o->resource=bytes;o->resource_size=size;o->resource_owned=0;o->borrowed_retired=0;op->phase=3;
  if(read32(bytes)!=UINT32_C(0x02beef00)){
   o->loading=1;o->resource=NULL;o->resource_size=0;
  }else{
   o->loading=0;o->install_internal=1;int error=ssx3_avalanche_bind_resource(o);o->install_internal=0;
   if(error){op->error=error;return error;}
  }
  o->install=NULL;op->phase=4;*done=1;return 0;
 }
 return EINVAL;
}
int ssx3_avalanche_install_borrowed_cancel(struct ssx3_avalanche_install *op,int *done)
{
 if(!done)return EINVAL;*done=0;
 if(!op||!op->phase||!op->owner)return EINVAL;
 struct ssx3_avalanche_owner *o=op->owner;
 if(op->phase==4){
  if(o->resource!=op->bytes){op->owner=NULL;op->bytes=NULL;op->size=0;op->phase=0;*done=1;return op->retire_error;}
  if(o->install||o->restore_active||o->clear_active)return EBUSY;o->install=op;op->phase=3;
 }
 if(o->install!=op)return EINVAL;
 if(!op->cancelling){op->cancelling=1;op->clear_error_inherited=op->phase==1&&o->clear_error!=0;}
 if(op->phase==1||op->phase==3){int ready=0;o->install_internal=1;
  int error=ssx3_avalanche_clear_definitions_continue(o,&ready);o->install_internal=0;
  if(!op->clear_error_inherited&&o->clear_error&&!op->retire_error)op->retire_error=o->clear_error;
  if(!ready)return error?error:EBUSY;
  if(!op->clear_error_inherited&&error&&!op->retire_error)op->retire_error=error;op->phase=2;
 }
 if(o->resource==op->bytes){o->resource=NULL;o->resource_size=0;o->resource_owned=0;o->borrowed_retired=1;}
 o->install=NULL;op->owner=NULL;op->bytes=NULL;op->size=0;op->phase=0;op->cancelling=0;op->clear_error_inherited=0;
 *done=1;return op->retire_error;
}

#include "services/io/file_channel.h"
struct avalanche_file_scope {struct ssx3_avalanche_owner *owner;const char *path;int error;};
static int file_request(struct ssx3_native_file_channel *c,struct ssx3_native_file_request *q)
{
 if(!ssx3_native_file_submit(c,q))return q->result.native_error?q->result.native_error:EIO;
 int error=0,waited=ssx3_native_file_wait(c,q,&error),retired=ssx3_native_file_retire(c,q);
 if(!waited||!retired)return error?error:EIO;
 return q->result.native_error?q->result.native_error:0;
}
static int clear_runtime_for_file(struct ssx3_avalanche_owner *o)
{
 for(size_t i=0;i<16;i++)if(o->active_instances[i])return EBUSY;
 for(size_t i=0;i<64;i++)if(o->nodes[i].definition)return EBUSY;
 if(o->resource_owned){
  for(struct ssx3_avalanche_definition_root *r=o->definitions;r;r=r->next)
   for(struct ssx3_avalanche_node_definition *n=r->nodes;n;n=n->next){
    if(n->samples_owned)free((void *)n->samples);n->samples=NULL;n->samples_owned=0;
   }
  free((void *)o->resource);o->resource=NULL;o->resource_size=0;o->resource_owned=0;
 }
 return 0;
}
static int load_file_scope(void *receiver,int priority)
{
 struct avalanche_file_scope *s=receiver;struct ssx3_avalanche_owner *o=s->owner;
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_OPEN,.priority=(unsigned char)priority,.input.open={s->path}};
 o->loading=1;o->resource_bound=0;
 s->error=file_request(o->file_channel,&q);o->file=q.result.file;
 if(s->error)return 0;
 if(q.result.status==SSX3_NATIVE_FILE_NOT_FOUND){s->error=ssx3_avalanche_bind_resource(o);return s->error==0;}
 if(q.result.status!=SSX3_NATIVE_FILE_OK||!o->file){s->error=EIO;return 0;}
 s->error=clear_runtime_for_file(o);if(s->error)return 0;
 unsigned char header[8];q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_READ,.priority=(unsigned char)priority,
  .input.read={o->file,0,header,8}};
 s->error=file_request(o->file_channel,&q);if(s->error)return 0;
 if(q.result.status!=SSX3_NATIVE_FILE_OK||q.result.transferred!=8){s->error=EIO;return 0;}
 if(read32(header)!=UINT32_C(0x02beef00)){
  /* Original 139C3F skips CLOSE on this branch; retain the real handle. */
  o->resource=NULL;o->resource_size=0;o->resource_owned=0;return 1;
 }
 uint32_t body=read32(header+4);
 if(body>INT32_MAX-8u){s->error=EOVERFLOW;return 0;}
 /* 139C62 requests an allocation of exactly header[1], then 139C6F
  * requests header[1]+8 bytes from offset zero into that allocation.
  * Retain the real partial allocation/file until the original allocator's
  * extent and overwriting effects are backed; do not widen it. */
 unsigned char *bytes=malloc(body?body:1u);if(!bytes){s->error=ENOMEM;return 0;}
 o->resource=bytes;o->resource_size=body;o->resource_owned=1;o->borrowed_retired=0;
 s->error=ENOTSUP;return 0;
}
int ssx3_avalanche_load_file(struct ssx3_avalanche_owner *o,struct ssx3_native_file_channel *files,const char *path)
{
 if(!o||!o->constructed||!files||!path)return EINVAL;
 if(o->restore_active||o->clear_active||o->install||o->file)return EBUSY;o->file_channel=files;
 struct avalanche_file_scope scope={.owner=o,.path=path};
 int ok=ssx3_native_file_priority_scope(files,100,load_file_scope,&scope);
 return ok?0:scope.error?scope.error:EIO;
}
