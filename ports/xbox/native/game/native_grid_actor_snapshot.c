#include "native_grid_actor_snapshot.h"
#include "native_grid_actor_process.h"
#include "native_grid_basic_replay.h"
#include "native_grid_basic_owner.h"
#include "native_grid_class4_owner.h"
#include "native_game_process_context.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_world.h"
#include "native_grid_class9_owner.h"
#include "native_grid_class0_owner.h"
#include "native_grid_disabled_actor.h"
#include "native_replay_frames.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include <errno.h>
#include <stdio.h>
#include "native_grid_class4_attachments.h"
#include "native_grid_class4_controller.h"
#include <limits.h>
#include <string.h>
static uint32_t read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void write32(unsigned char *p,uint32_t v)
{p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);}
static int record_size(const struct ssx3_grid_actor *a,size_t *size)
{
 if(a->source_class==1&&a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){*size=0;return 0;}
 if(a->source_class==4&&a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4){*size=0;return 0;}
 if(a->source_class==8&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*size=64;return 0;}
 if(a->source_class==9&&a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9){*size=52;return 0;}
 if(a->source_class==10&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*size=16;return 0;}
 if(a->source_class==11&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*size=28;return 0;}
 if(a->source_class==16&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*size=16;return 0;}
 if((a->source_class==0||a->source_class==13||a->source_class==17)&&a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0){*size=0;return 0;}
 return ENOTSUP;
}
int ssx3_grid_actor_snapshot_write(struct ssx3_grid_actor_process *p,unsigned bucket,struct ssx3_replay_frame *frame,uint32_t *written)
{
 if(!p||!p->changes||bucket>=9||!frame||!written)return EINVAL;
 *written=0;
 struct ssx3_grid_actor_bucket *b=&p->buckets[bucket];
 if(b->retiring||b->merge_active||b->merge_running)return EBUSY;
 uint32_t count=0;int first_unsupported=0;
 for(struct ssx3_grid_actor *a=b->active.first;a;a=a->next){
  if(a->process!=p||a->bucket!=bucket||a->pending||!a->bound)return EINVAL;
  size_t size;int e=record_size(a,&size);if(e&&!first_unsupported)first_unsupported=e;
  if(count==INT32_MAX)return EOVERFLOW;++count;
 }
 if(first_unsupported){uint32_t index=0;for(struct ssx3_grid_actor *a=b->active.first;a;a=a->next){size_t size;int e=record_size(a,&size);
  if(index<512)fprintf(stderr,"REPLAY_ACTOR_INVENTORY bucket=%u index=%u class=%u kind=%d id=%u error=%d\n",bucket,index,a->source_class,(int)a->kind,a->source_id,e);++index;}
  fprintf(stderr,"REPLAY_ACTOR_INVENTORY_END bucket=%u total=%u printed=%u error=%d\n",bucket,index,index<512?index:512,first_unsupported);return first_unsupported;}
 unsigned char header[8]={0};write32(header,count);
 int e=ssx3_replay_frame_write(frame,header,8);if(e)return e;
 for(struct ssx3_grid_actor *a=b->active.first;a;a=a->next){
  if(a->source_class==1){struct ssx3_grid_class4_actor *base=&a->basic->base;
   if(!base->process||!base->process->gameplay||!base->process->gameplay->world)return ENODATA;
   struct ssx3_grid_world *world=&base->process->gameplay->world->parent.grid.world;
   e=ssx3_grid_basic_replay_write(a->basic,world,frame);if(e){struct ssx3_grid_class4_attachments *v=base->attachments;struct ssx3_grid_class4_controller *c=v?v->controller:NULL;
    fprintf(stderr,"REPLAY_ACTOR_FAILURE phase=basic class=%u kind=%d id=%u error=%d bytes=%u object=%08x attachments=%d controller=%d clones=%zu path_valid=%u path=%08x uv=%d texture=%d impulse=%d particles=%d splines=%d\n",a->source_class,(int)a->kind,a->source_id,e,frame->bytes,base->object?base->object->draw.lighting_subject.handle:0,v!=NULL,c?(int)c->kind:-1,c?c->object_count:0,c?c->source_path_selector_valid:0,c?c->source_path_selector:0,v&&v->uv!=NULL,v&&v->texture!=NULL,v&&v->impulse!=NULL,v&&v->particles!=NULL,v&&v->splines!=NULL);return e;}++*written;continue;}
  if(a->source_class==4){struct ssx3_grid_class4_actor *base=a->class4;
   if(!base->process||!base->process->gameplay||!base->process->gameplay->world)return ENODATA;
   e=ssx3_grid_class4_replay_write(base,&base->process->gameplay->world->parent.grid.world,frame);if(e)return e;++*written;continue;}
  if(a->source_class==0||a->source_class==13||a->source_class==17){e=a->source_class==0?ssx3_grid_class0_replay_write(a->class0,frame):a->source_class==13?ssx3_grid_class13_replay_write(a->class0,frame):ssx3_grid_class17_replay_write(a->class0,frame);if(e){fprintf(stderr,"REPLAY_ACTOR_FAILURE phase=class0 class=%u kind=%d id=%u error=%d bytes=%u\n",a->source_class,(int)a->kind,a->source_id,e,frame->bytes);return e;}++*written;continue;}
  unsigned char record[64];size_t bytes=0;
  if(a->source_class==8)e=ssx3_grid_boost_write_stream(a->disabled,record,sizeof record,&bytes);
  else if(a->source_class==9)e=ssx3_grid_class9_write_stream(a->class9,record,sizeof record,&bytes);
  else if(a->source_class==10)e=ssx3_grid_surface_actor_write_stream(a->disabled,record,sizeof record,&bytes);
  else if(a->source_class==11)e=ssx3_grid_debris_actor_write_stream(a->disabled,record,sizeof record,&bytes);
  else e=ssx3_grid_class16_write_stream(a->disabled,record,sizeof record,&bytes);
  if(e){fprintf(stderr,"REPLAY_ACTOR_FAILURE phase=write class=%u kind=%d id=%u error=%d bytes=%u\n",a->source_class,(int)a->kind,a->source_id,e,frame->bytes);return e;}e=ssx3_replay_frame_write(frame,record,(uint32_t)bytes);if(e)return e;++*written;
 }
 return 0;
}
int ssx3_grid_actor_snapshot_bucket8_write(struct ssx3_grid_actor_process *p,struct ssx3_replay_frame *frame,uint32_t *written)
{
 if(!p||!p->changes||!frame||!written)return EINVAL;*written=0;
 struct ssx3_grid_actor_bucket *b=&p->buckets[8];if(b->retiring||b->merge_active||b->merge_running)return EBUSY;
 uint32_t count=0;for(struct ssx3_grid_actor *a=b->active.first;a;a=a->next){
  if(a->process!=p||a->bucket!=8||a->pending||!a->bound||!a->object)return EINVAL;
  if(a->source_class!=6||a->kind!=SSX3_GRID_ACTOR_DISABLED){fprintf(stderr,"REPLAY_ACTOR_FAILURE phase=bucket8 class=%u kind=%d id=%u object=%08x error=%d\n",a->source_class,(int)a->kind,a->source_id,a->object->draw.lighting_subject.handle,ENOTSUP);return ENOTSUP;}
  if(count==INT32_MAX)return EOVERFLOW;++count;
 }
 unsigned char header[8]={0};write32(header,count);int e=ssx3_replay_frame_write(frame,header,8);if(e)return e;
 for(struct ssx3_grid_actor *a=b->active.first;a;a=a->next){unsigned char value[4];write32(value,a->object->draw.lighting_subject.handle);
  e=ssx3_replay_frame_write(frame,value,4);if(e)return e;++*written;}
 return 0;
}
static int failed(struct ssx3_grid_actor_snapshot_restore *o,int error)
{if(!o->error)o->error=error?error:EIO;return o->error;}
int ssx3_grid_actor_snapshot_restore(struct ssx3_grid_actor_snapshot_restore *o,const struct ssx3_grid_script_actor_services *s,
 unsigned bucket,struct ssx3_replay_frame *frame,int *completed)
{
 if(!o||!s||!s->actors||!s->actors->changes||!frame||!completed||bucket>=9)return EINVAL;
 *completed=0;
 if(o->stage&&(o->frame!=frame||o->services.actors!=s->actors||o->services.world!=s->world||o->bucket!=bucket))return EBUSY;
 if(o->error)return o->error;
 if(!o->stage){o->services=*s;o->frame=frame;o->bucket=bucket;o->stage=1;}
 if(o->stage==1){
  unsigned char header[8];int e=ssx3_replay_frame_read(frame,header,8);if(e)return failed(o,e);
  uint32_t bits=read32(header);memcpy(&o->count,&bits,4);o->stage=2;
 }
 while(o->restored<o->count){
  if(!frame->payload||!frame->read_cursor)return failed(o,EINVAL);
  size_t offset=(size_t)(frame->read_cursor-frame->payload);
  if(offset>frame->bytes||frame->bytes-offset<2)return failed(o,ENODATA);
  unsigned cls=(unsigned)frame->read_cursor[0]|(unsigned)frame->read_cursor[1]<<8;
  if(cls==1){int e=ssx3_grid_basic_replay_restore(&o->partial_basic,&o->services,bucket,frame);if(e)return failed(o,e);
   o->partial_basic=NULL;++o->restored;continue;}
  if(cls==4){int e=ssx3_grid_class4_replay_restore(&o->partial_class4,&o->services,bucket,frame);if(e)return failed(o,e);o->partial_class4=NULL;++o->restored;continue;}
  if(cls==0||cls==13||cls==17){int e=cls==0?ssx3_grid_class0_replay_restore(&o->partial_class17,&o->services,bucket,frame):cls==13?ssx3_grid_class13_replay_restore(&o->partial_class17,&o->services,bucket,frame):ssx3_grid_class17_replay_restore(&o->partial_class17,&o->services,bucket,frame);if(e)return failed(o,e);o->partial_class17=NULL;++o->restored;continue;}
  size_t size=cls==8?64:cls==9?52:cls==10?16:cls==11?28:cls==16?16:0;
  if(!size)return failed(o,ENOTSUP);
  unsigned char record[64];int e=ssx3_replay_frame_read(frame,record,(uint32_t)size);if(e)return failed(o,e);
  size_t consumed=0;
  if(cls==8)e=ssx3_grid_boost_restore_stream(&o->partial_class8,&o->services,bucket,record,size,&consumed);
  else if(cls==9)e=ssx3_grid_class9_restore_stream(&o->partial_class9,o->services.world,o->services.actors,
   bucket,o->services.render,o->services.script,record,size,&consumed);
  else if(cls==10)e=ssx3_grid_surface_actor_restore_stream(&o->partial_class10,&o->services,bucket,record,size,&consumed);
  else if(cls==11)e=ssx3_grid_debris_actor_restore_stream(&o->partial_class11,&o->services,bucket,record,size,&consumed);
  else e=ssx3_grid_class16_restore_stream(&o->partial_class16,&o->services,bucket,record,size,&consumed);
  if(e)return failed(o,e);if(consumed!=size)return failed(o,EIO);
  o->partial_class8=NULL;o->partial_class9=NULL;o->partial_class10=NULL;o->partial_class11=NULL;o->partial_class16=NULL;++o->restored;
 }
 o->stage=3;
 int e=ssx3_grid_actor_process_flush(o->services.actors,bucket);if(e)return failed(o,e);
 memset(o,0,sizeof *o);*completed=1;return 0;
}
int ssx3_grid_actor_snapshot_bucket8_restore(struct ssx3_grid_actor_snapshot_restore *o,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_replay_frame *frame,int *completed)
{
 if(!o||!s||!s->world||!s->actors||!frame||!completed)return EINVAL;*completed=0;
 if(o->stage&&(o->frame!=frame||o->services.actors!=s->actors||o->services.world!=s->world||o->bucket!=8))return EBUSY;
 if(o->error)return o->error;
 if(!o->stage){o->services=*s;o->frame=frame;o->bucket=8;o->stage=1;}
 if(o->stage==1){unsigned char header[8];int e=ssx3_replay_frame_read(frame,header,8);if(e)return failed(o,e);
  uint32_t bits=read32(header);memcpy(&o->count,&bits,4);o->stage=2;}
 while(o->restored<o->count){unsigned char value[4];int e=ssx3_replay_frame_read(frame,value,4);if(e)return failed(o,e);
  uint32_t id=read32(value);unsigned category=(unsigned char)id;size_t index=id>>8;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:category<s->world->category_count?s->world->categories[category]:NULL;
  struct ssx3_grid_object *object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
  if(!object)return failed(o,ENODATA);
  e=ssx3_grid_disabled_actor_open(&o->partial_class11,s->actors,object,6);if(e)return failed(o,e);
  o->partial_class11=NULL;++o->restored;
 }
 memset(o,0,sizeof *o);*completed=1;return 0;
}
int ssx3_grid_actor_snapshot_abort(struct ssx3_grid_actor_snapshot_restore *o)
{
 if(!o||!o->stage)return EINVAL;
 int first=o->error;
 if(o->partial_class4){int e=ssx3_grid_class4_close(&o->partial_class4);if(o->partial_class4)return e?e:EBUSY;if(!first)first=e;}
 if(o->partial_class8){int e=ssx3_grid_disabled_actor_close(&o->partial_class8);if(o->partial_class8)return e?e:EBUSY;if(!first)first=e;}
 if(o->partial_basic){struct ssx3_grid_class4_actor *base=&o->partial_basic->base;int e=ssx3_grid_class4_close(&base);if(base)return e?e:EBUSY;o->partial_basic=NULL;if(!first)first=e;}
 if(o->partial_class9){int e=ssx3_grid_class9_close(&o->partial_class9);if(o->partial_class9)return e?e:EBUSY;if(!first)first=e;}
 if(o->partial_class10){int e=ssx3_grid_disabled_actor_close(&o->partial_class10);if(o->partial_class10)return e?e:EBUSY;if(!first)first=e;}
 if(o->partial_class11){int e=ssx3_grid_disabled_actor_close(&o->partial_class11);if(o->partial_class11)return e?e:EBUSY;if(!first)first=e;}
 if(o->partial_class16){int e=ssx3_grid_disabled_actor_close(&o->partial_class16);if(o->partial_class16)return e?e:EBUSY;if(!first)first=e;}
 if(o->partial_class17){int e=ssx3_grid_class0_close(&o->partial_class17);if(o->partial_class17)return e?e:EBUSY;if(!first)first=e;}
 memset(o,0,sizeof *o);return first;
}
