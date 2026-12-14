#include "grid/actors/actor_timing.h"
#include "grid/actors/actor_snapshot.h"
#include "grid/actors/actor_restore_plan.h"
#include "replay/grid_replay_object.h"
#include "grid/motion/path.h"
#include "grid/objects/class5_owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class15_owner.h"
#include "physics/rails/owner.h"
#include "services/process/game_process_context.h"
#include "grid/actors/actor_process.h"
#include "replay/grid_basic_replay.h"
#include "grid/objects/basic_owner.h"
#include "grid/class4/owner.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "grid/objects/class9_owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/actors/disabled_actor.h"
#include "replay/replay_frames.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include <errno.h>
#include <stdio.h>
#include "grid/class4/attachments.h"
#include "grid/class4/controller.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_grid_actor_snapshot_producer {
 struct ssx3_grid_actor_restore_record record;
 struct ssx3_replay_frame view;
 struct ssx3_grid_replay_actor_stage stage;
 struct ssx3_grid_basic_actor *basic;
 struct ssx3_grid_class4_actor *class4;
 struct ssx3_grid_class14_actor *class14;
 struct ssx3_grid_class0_actor *class0;
 struct ssx3_grid_actor *actor;
 struct ssx3_scene_spatial_lifetime *lifetime;
 unsigned active;
};
static uint32_t read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void write32(unsigned char *p,uint32_t v)
{p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);}
static int record_size(const struct ssx3_grid_actor *a,size_t *size)
{
 if(a->source_class>=1&&a->source_class<=3&&a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){*size=0;return 0;}
 if(a->source_class==14&&a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){*size=0;return 0;}
 if(a->source_class==15&&a->kind==SSX3_GRID_ACTOR_CLASS15&&a->class15){*size=0;return 0;}
 if(a->source_class==5&&a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5){*size=0;return 0;}
 if(a->source_class==4&&a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4){*size=0;return 0;}
 if((a->source_class==20||a->source_class==21)&&a->rail&&
    ((a->source_class==20&&a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL)||(a->source_class==21&&a->kind==SSX3_GRID_ACTOR_SPRING_RAIL))){*size=0;return 0;}
 if(a->source_class==18&&a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&a->hidden_paths){*size=520;return 0;}
 if(a->source_class==7&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*size=24;return 0;}
 if(a->source_class==22&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*size=0;return 0;}
 if(a->source_class==19&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*size=16;return 0;}
 if(a->source_class==8&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*size=64;return 0;}
 if(a->source_class==9&&a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9){*size=52;return 0;}
 if(a->source_class==10&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*size=16;return 0;}
 if(a->source_class==11&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*size=28;return 0;}
 if(a->source_class==16&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*size=16;return 0;}
 if((a->source_class==0||a->source_class==13||a->source_class==17)&&a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0){*size=0;return 0;}
 return ENOTSUP;
}
int ssx3_grid_actor_snapshot_supported(const struct ssx3_grid_actor *a)
{
 if(!a)return EINVAL;
 if(a->bucket==8)return a->source_class==6&&a->kind==SSX3_GRID_ACTOR_DISABLED&&a->object?0:ENOTSUP;
 if(a->bucket!=1)return ENOTSUP;
 size_t bytes;return record_size(a,&bytes);
}
int ssx3_grid_actor_snapshot_write(struct ssx3_grid_actor_process *p,unsigned bucket,struct ssx3_replay_frame *frame,uint32_t *written)
{
 if(!p||!p->changes||bucket>=9||!frame||!written)return EINVAL;
 *written=0;if(p->physics_rate&&!ssx3_grid_timing_writing(p,frame))return EBUSY;
 struct ssx3_grid_actor_bucket *b=&p->buckets[bucket];
 if(b->retiring||b->merge_active||b->merge_running||b->retirement_kind||p->retirement_owned_active)return EBUSY;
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
  if(a->source_class>=1&&a->source_class<=3){struct ssx3_grid_class4_actor *base=&a->basic->base;
   if(!base->process||!base->process->gameplay||!base->process->gameplay->world)return ENODATA;
   struct ssx3_grid_world *world=&base->process->gameplay->world->parent.grid.world;
   e=ssx3_grid_basic_replay_write(a->basic,world,frame);if(e){struct ssx3_grid_class4_attachments *v=base->attachments;struct ssx3_grid_class4_controller *c=v?v->controller:NULL;
    fprintf(stderr,"REPLAY_ACTOR_FAILURE phase=basic class=%u kind=%d id=%u error=%d bytes=%u object=%08x attachments=%d controller=%d clones=%zu path_valid=%u path=%08x uv=%d texture=%d impulse=%d particles=%d splines=%d\n",a->source_class,(int)a->kind,a->source_id,e,frame->bytes,base->object?base->object->draw.lighting_subject.handle:0,v!=NULL,c?(int)c->kind:-1,c?c->object_count:0,c?c->source_path_selector_valid:0,c?c->source_path_selector:0,v&&v->uv!=NULL,v&&v->texture!=NULL,v&&v->impulse!=NULL,v&&v->particles!=NULL,v&&v->splines!=NULL);return e;}++*written;continue;}
  if(a->source_class==4){struct ssx3_grid_class4_actor *base=a->class4;
   if(!base->process||!base->process->gameplay||!base->process->gameplay->world)return ENODATA;
   e=ssx3_grid_class4_replay_write(base,&base->process->gameplay->world->parent.grid.world,frame);if(e)return e;++*written;continue;}
  if(a->source_class==0||a->source_class==13||a->source_class==17){e=a->source_class==0?ssx3_grid_class0_replay_write(a->class0,frame):a->source_class==13?ssx3_grid_class13_replay_write(a->class0,frame):ssx3_grid_class17_replay_write(a->class0,frame);if(e){fprintf(stderr,"REPLAY_ACTOR_FAILURE phase=class0 class=%u kind=%d id=%u error=%d bytes=%u\n",a->source_class,(int)a->kind,a->source_id,e,frame->bytes);return e;}++*written;continue;}
  if(a->source_class==20||a->source_class==21){e=ssx3_player_rail_replay_write(a->rail,frame);if(e)return e;++*written;continue;}
  if(a->source_class==14){struct ssx3_grid_class14_actor *base=a->class14;
   if(!base->process||!base->process->gameplay||!base->process->gameplay->world)return ENODATA;
   e=ssx3_grid_class14_replay_write(base,&base->process->gameplay->world->parent.grid.world,frame);if(e)return e;++*written;continue;}
  if(a->source_class==15){e=ssx3_grid_class15_replay_write(a->class15,frame);if(e)return e;++*written;continue;}
  if(a->source_class==22){e=ssx3_grid_fade_replay_write(a->disabled,frame);if(e)return e;++*written;continue;}
  if(a->source_class==5){e=ssx3_grid_class5_replay_write(a->class5,frame);if(e)return e;++*written;continue;}
  unsigned char record[520];size_t bytes=0;
  if(a->source_class==18)e=ssx3_grid_hidden_paths_write_stream(a->hidden_paths,record,sizeof record,&bytes);
  else if(a->source_class==7)e=ssx3_grid_counter_write_stream(a->disabled,record,sizeof record,&bytes);
  else if(a->source_class==19)e=ssx3_grid_class19_write_stream(a->disabled,record,sizeof record,&bytes);
  else if(a->source_class==8)e=ssx3_grid_boost_write_stream(a->disabled,record,sizeof record,&bytes);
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
 if(!p||!p->changes||!frame||!written)return EINVAL;*written=0;if(p->physics_rate&&!ssx3_grid_timing_writing(p,frame))return EBUSY;
 struct ssx3_grid_actor_bucket *b=&p->buckets[8];if(b->retiring||b->merge_active||b->merge_running||b->retirement_kind||p->retirement_owned_active)return EBUSY;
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
static int restore_record(struct ssx3_grid_actor_snapshot_restore *o,struct ssx3_replay_frame *frame)
{
 unsigned bucket=o->bucket;
  if(!frame->payload||!frame->read_cursor)return failed(o,EINVAL);
  size_t offset=(size_t)(frame->read_cursor-frame->payload);
  if(offset>frame->bytes||frame->bytes-offset<2)return failed(o,ENODATA);
  unsigned cls=(unsigned)frame->read_cursor[0]|(unsigned)frame->read_cursor[1]<<8;
  if(cls>=1&&cls<=3){int e=ssx3_grid_basic_replay_restore(&o->partial_basic,&o->services,bucket,frame);if(e)return failed(o,e);
   o->partial_basic=NULL;return 0;}
  if(cls==14){int e=ssx3_grid_class14_replay_restore(&o->partial_class14,&o->services,bucket,frame);if(e)return failed(o,e);o->partial_class14=NULL;return 0;}
  if(cls==15){int e=ssx3_grid_class15_replay_restore(&o->partial_class15,&o->services,bucket,frame);if(e)return failed(o,e);o->partial_class15=NULL;return 0;}
  if(cls==22){int e=ssx3_grid_fade_replay_restore(&o->partial_class22,&o->services,bucket,frame);if(e)return failed(o,e);o->partial_class22=NULL;return 0;}
  if(cls==5){int e=ssx3_grid_class5_replay_restore(&o->partial_class5,&o->services,bucket,frame);if(e)return failed(o,e);o->partial_class5=NULL;return 0;}
  if(cls==4){int e=ssx3_grid_class4_replay_restore(&o->partial_class4,&o->services,bucket,frame);if(e)return failed(o,e);o->partial_class4=NULL;return 0;}
  if(cls==0||cls==13||cls==17){int e=cls==0?ssx3_grid_class0_replay_restore(&o->partial_class17,&o->services,bucket,frame):cls==13?ssx3_grid_class13_replay_restore(&o->partial_class17,&o->services,bucket,frame):ssx3_grid_class17_replay_restore(&o->partial_class17,&o->services,bucket,frame);if(e)return failed(o,e);o->partial_class17=NULL;return 0;}
  if(cls==20||cls==21){
   if(!o->services.process||!o->services.scene)return failed(o,ENODATA);
   int e=ssx3_player_rail_replay_restore(&o->partial_rail,o->services.scene,o->services.world,o->services.object_pool,o->services.actors,bucket,&o->services.process->rail,frame);
   if(e)return failed(o,e);o->partial_rail=NULL;return 0;
  }
  size_t size=cls==7?24:cls==8?64:cls==9?52:cls==10?16:cls==11?28:cls==18?520:(cls==16||cls==19)?16:0;
  if(!size)return failed(o,ENOTSUP);
  unsigned char record[520];int e=ssx3_replay_frame_read(frame,record,(uint32_t)size);if(e)return failed(o,e);
  size_t consumed=0;
  if(cls==18){
   if(!o->services.process)return failed(o,ENODATA);
   if(o->services.process->hidden_paths)return failed(o,EBUSY);
   e=ssx3_grid_hidden_paths_restore_stream(&o->services.process->hidden_paths,o->services.actors,o->services.world,bucket,record,size,&consumed);
   o->partial_hidden_paths=o->services.process->hidden_paths;
  }
  else if(cls==7)e=ssx3_grid_counter_restore_stream(&o->partial_class7,&o->services,bucket,record,size,&consumed);
  else if(cls==19)e=ssx3_grid_class19_restore_stream(&o->partial_class19,&o->services,bucket,record,size,&consumed);
  else if(cls==8)e=ssx3_grid_boost_restore_stream(&o->partial_class8,&o->services,bucket,record,size,&consumed);
  else if(cls==9)e=ssx3_grid_class9_restore_stream(&o->partial_class9,o->services.world,o->services.actors,o->services.object_pool,
   bucket,o->services.render,o->services.script,record,size,&consumed);
  else if(cls==10)e=ssx3_grid_surface_actor_restore_stream(&o->partial_class10,&o->services,bucket,record,size,&consumed);
  else if(cls==11)e=ssx3_grid_debris_actor_restore_stream(&o->partial_class11,&o->services,bucket,record,size,&consumed);
  else e=ssx3_grid_class16_restore_stream(&o->partial_class16,&o->services,bucket,record,size,&consumed);
  if(e)return failed(o,e);if(consumed!=size)return failed(o,EIO);
  o->partial_hidden_paths=NULL;o->partial_class7=NULL;o->partial_class19=NULL;o->partial_class8=NULL;o->partial_class9=NULL;o->partial_class10=NULL;o->partial_class11=NULL;o->partial_class16=NULL;return 0;
}
static int restore_prepare(struct ssx3_grid_actor_snapshot_restore *o,const struct ssx3_grid_script_actor_services *s,
 unsigned bucket,struct ssx3_replay_frame *frame)
{
 if(!o||!s||!s->actors||!s->actors->changes||!frame||bucket!=1)return EINVAL;
 if(o->stage&&(o->frame!=frame||o->services.actors!=s->actors||o->services.world!=s->world||o->bucket!=bucket))return EBUSY;
 if(o->aborting)return EBUSY;if(o->error)return o->error;
 if(!o->stage){if(!ssx3_grid_actor_process_owned_retired(s->actors))return EBUSY;struct ssx3_grid_actor_bucket *b=&s->actors->buckets[bucket];
  if(b->retiring||b->merge_active||b->merge_running||b->retirement_kind||s->actors->retirement_owned_active||s->actors->danger_frame_borrowers)return EBUSY;
  o->services=*s;o->frame=frame;o->bucket=bucket;o->stage=1;}
 if(o->stage==1){int e=ssx3_grid_actor_restore_plan_open(frame,bucket,&o->plan);if(e)return failed(o,e);
  size_t count=ssx3_grid_actor_restore_plan_count(o->plan);if(count>INT32_MAX)return failed(o,EOVERFLOW);
  o->count=(int32_t)count;o->plan_end=ssx3_grid_actor_restore_plan_end(o->plan);
  o->producer_count=ssx3_grid_actor_restore_plan_producer_count(o->plan);
  if(o->producer_count>count||o->producer_count>SIZE_MAX/sizeof *o->producers){o->producer_count=0;return failed(o,EOVERFLOW);}
  if(o->producer_count){o->producers=calloc(o->producer_count,sizeof *o->producers);if(!o->producers){o->producer_count=0;return failed(o,ENOMEM);}}
  o->stage=2;
 }
 return 0;
}
static int producer_begin(struct ssx3_grid_actor_snapshot_restore *o,struct ssx3_grid_actor_snapshot_producer *p)
{
 const struct ssx3_grid_script_actor_services *s=&o->services;unsigned cls=p->record.source_class;int e;
 if(cls>=1&&cls<=3){e=ssx3_grid_basic_replay_restore_begin(&p->basic,s,o->bucket,&p->view,&p->stage);if(p->basic)p->actor=&p->basic->base.actor;}
 else if(cls==4){e=ssx3_grid_class4_replay_restore_begin(&p->class4,s,o->bucket,&p->view,&p->stage);if(p->class4)p->actor=&p->class4->actor;}
 else if(cls==14){e=ssx3_grid_class14_replay_restore_begin(&p->class14,s,o->bucket,&p->view,&p->stage);if(p->class14)p->actor=&p->class14->actor;}
 else if(cls==0||cls==13||cls==17){
  e=cls==0?ssx3_grid_class0_replay_restore_begin(&p->class0,s,o->bucket,&p->view,&p->stage):cls==13?ssx3_grid_class13_replay_restore_begin(&p->class0,s,o->bucket,&p->view,&p->stage):ssx3_grid_class17_replay_restore_begin(&p->class0,s,o->bucket,&p->view,&p->stage);
  if(p->class0)p->actor=&p->class0->actor;
 }else return ENOTSUP;
 if(p->actor){
  if(p->actor->process!=s->actors||!p->actor->lifetime)return e?e:EILSEQ;
  if(!ssx3_scene_spatial_lifetime_retain(p->actor->lifetime)){p->actor=NULL;return e?e:EOVERFLOW;}
  p->lifetime=p->actor->lifetime;
 }
 return e;
}
static int producer_finish(struct ssx3_grid_actor_snapshot_restore *o,struct ssx3_grid_actor_snapshot_producer *p)
{
 if(p->basic)return ssx3_grid_basic_replay_restore_finish(p->basic,&o->services,&p->view,&p->stage);
 if(p->class4)return ssx3_grid_class4_replay_restore_finish(p->class4,&o->services,&p->view,&p->stage);
 if(p->class14)return ssx3_grid_class14_replay_restore_finish(p->class14,&o->services,&p->view,&p->stage);
 if(p->class0)return ssx3_grid_class0_replay_restore_finish(p->class0,&o->services,&p->view,&p->stage);
 return ENODATA;
}
static int restore_producers(struct ssx3_grid_actor_snapshot_restore *o)
{
 while(o->produced<o->producer_count){struct ssx3_grid_actor_snapshot_producer *p=&o->producers[o->produced];
  int e=ssx3_grid_actor_restore_plan_record(o->plan,o->produced,&p->record);if(e)return failed(o,e);
  if(!p->record.produces_clones)return failed(o,EILSEQ);
  e=ssx3_grid_actor_restore_plan_bind_record(o->plan,o->produced,&p->view);if(e)return failed(o,e);p->active=1;
  e=producer_begin(o,p);if(e)return failed(o,e);++o->produced;
 }
 return 0;
}
static int restore_saved(struct ssx3_grid_actor_snapshot_restore *o)
{
 while(o->restored<o->count){struct ssx3_grid_actor_restore_record record;
  int e=ssx3_grid_actor_restore_plan_saved_record(o->plan,(size_t)o->restored,&record);if(e)return failed(o,e);
  struct ssx3_grid_actor_snapshot_producer *p=NULL;
  for(size_t i=0;i<o->producer_count;i++)if(o->producers[i].record.source_ordinal==(size_t)o->restored){p=&o->producers[i];break;}
  if(p){
   if(!p->active)return failed(o,EILSEQ);
   e=producer_finish(o,p);if(e)return failed(o,e);
   if(p->view.read_cursor!=p->view.payload+p->view.bytes)return failed(o,EIO);
   e=ssx3_replay_frame_close(&p->view);if(e)return failed(o,e);p->active=0;
   p->basic=NULL;p->class4=NULL;p->class14=NULL;p->class0=NULL;p->actor=NULL;
   if(p->lifetime){ssx3_scene_spatial_lifetime_release(p->lifetime);p->lifetime=NULL;}
  }else{
   if(!o->record_active){e=ssx3_grid_actor_restore_plan_bind_saved_record(o->plan,(size_t)o->restored,&o->record_view);if(e)return failed(o,e);o->record_active=1;}
   e=restore_record(o,&o->record_view);if(e)return failed(o,e);
   if(o->record_view.read_cursor!=o->record_view.payload+o->record_view.bytes)return failed(o,EIO);
   e=ssx3_replay_frame_close(&o->record_view);if(e)return failed(o,e);o->record_active=0;
  }
  ++o->restored;
 }
 return 0;
}
int ssx3_grid_actor_snapshot_restore_producers(struct ssx3_grid_actor_snapshot_restore *o,const struct ssx3_grid_script_actor_services *s,
 unsigned bucket,struct ssx3_replay_frame *frame,int *completed)
{
 if(!completed)return EINVAL;*completed=0;if(s&&s->actors&&s->actors->physics_rate)return EBUSY;int e=restore_prepare(o,s,bucket,frame);if(e)return e;
 e=restore_producers(o);if(e)return e;*completed=1;return 0;
}
int ssx3_grid_actor_snapshot_restore(struct ssx3_grid_actor_snapshot_restore *o,const struct ssx3_grid_script_actor_services *s,
 unsigned bucket,struct ssx3_replay_frame *frame,int *completed)
{
 if(!completed)return EINVAL;*completed=0;if(s&&s->actors&&s->actors->physics_rate)return EBUSY;if(o&&s&&(!o->stage||(o->frame==frame&&o->services.actors==s->actors&&o->services.world==s->world&&o->bucket==bucket))&&!o->aborting&&!o->error)o->flush_pending=0;int e=restore_prepare(o,s,bucket,frame);if(e)return e;
 e=restore_producers(o);if(e)return e;e=restore_saved(o);if(e)return e;
 o->stage=3;
 struct ssx3_sound_cancel_outcome child={0};e=ssx3_grid_actor_process_flush_outcome(o->services.actors,bucket,o,&child);o->flush_pending=child.pending;
 if(child.operation_error&&!o->cancel.operation_error)o->cancel.operation_error=child.operation_error;
 if(child.cleanup_error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=child.cleanup_error;
 if(!child.completed){if(child.pending)return e?e:EBUSY;return failed(o,child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e?e:EIO);}
 if(e||child.operation_error||child.cleanup_error)return failed(o,child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e);
 if(o->plan_end>frame->bytes)return failed(o,ERANGE);
 e=ssx3_grid_actor_restore_plan_close(&o->plan);if(e)return failed(o,e);
 free(o->producers);frame->read_cursor=frame->payload+o->plan_end;memset(o,0,sizeof *o);*completed=1;return 0;
}
int ssx3_grid_actor_snapshot_bucket8_restore(struct ssx3_grid_actor_snapshot_restore *o,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_replay_frame *frame,int *completed)
{
 if(!o||!s||!s->world||!s->actors||!frame||!completed)return EINVAL;*completed=0;if(s->actors->physics_rate)return EBUSY;
 if(o->stage&&(o->frame!=frame||o->services.actors!=s->actors||o->services.world!=s->world||o->bucket!=8))return EBUSY;
 if(o->aborting)return EBUSY;if(o->error)return o->error;
 if(!o->stage){o->services=*s;o->frame=frame;o->bucket=8;o->stage=1;}
 if(o->stage==1){uint32_t remaining=0;int e=ssx3_replay_frame_remaining(frame,&remaining);if(e)return failed(o,e);
  struct ssx3_replay_frame *root=frame->reference_owner?frame->reference_owner:frame;
  e=ssx3_replay_frame_bind_native(&o->record_view,root,frame->read_cursor,remaining);if(e)return failed(o,e);o->record_active=1;
  unsigned char header[8];e=ssx3_replay_frame_read(&o->record_view,header,8);if(e)return failed(o,e);
  uint32_t bits=read32(header);memcpy(&o->count,&bits,4);if(o->count<0)return failed(o,EILSEQ);o->stage=2;}
 struct ssx3_replay_frame *record=&o->record_view;
 uint32_t remaining=0;int available=ssx3_replay_frame_remaining(record,&remaining);
 if(available)return failed(o,available);
 if(o->restored>o->count||(uint32_t)(o->count-o->restored)>remaining/4)return failed(o,EILSEQ);
 int reverse=frame->timing==SSX3_FRAME_ASSEMBLED||frame->timing==SSX3_FRAME_RECOVERY;
 while(o->restored<o->count){
  uint32_t index=reverse?(uint32_t)(o->count-1-o->restored):(uint32_t)o->restored;
  uint32_t id=read32(record->payload+8+4u*index);
  record->read_cursor+=4;
  int e;struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,id);
  if(!object)return failed(o,ENODATA);
  e=ssx3_grid_disabled_actor_replay_open(&o->partial_class11,s->actors,object);if(e)return failed(o,e);
  o->partial_class11=NULL;++o->restored;
 }
 unsigned char *cursor=record->read_cursor;int e=ssx3_replay_frame_close(record);if(e)return failed(o,e);o->record_active=0;frame->read_cursor=cursor;memset(o,0,sizeof *o);*completed=1;return 0;
}
static int snapshot_abort_step(struct ssx3_grid_actor_snapshot_restore *o)
{
 if(!o||!o->stage)return EINVAL;
 int first=o->cancel.cleanup_error;
 if(o->bucket==1){
  if(!o->flush_handed_off){int handoff=ssx3_grid_actor_process_flush_handoff(o->services.actors,o->bucket,o);if(handoff)return handoff;o->flush_pending=0;o->flush_handed_off=1;}
  for(;;){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_grid_actor_process_retire_owned_continue(o->services.actors,&child),released=0;
   if(child.cleanup_error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=child.cleanup_error;first=o->cancel.cleanup_error;
   for(size_t i=0;i<o->producer_count;i++){struct ssx3_grid_actor_snapshot_producer *p=&o->producers[i];
    if(p->lifetime&&p->actor&&!p->actor->process){p->actor=NULL;p->basic=NULL;p->class4=NULL;p->class14=NULL;p->class0=NULL;
     struct ssx3_scene_spatial_lifetime *life=p->lifetime;p->lifetime=NULL;ssx3_scene_spatial_lifetime_release(life);released=1;}
   }
   if(child.completed)break;
   if(released)continue;return e?e:EBUSY;
  }
  if(o->record_active){int e=ssx3_replay_frame_close(&o->record_view);if(e)return e;o->record_active=0;}
  for(size_t i=0;i<o->producer_count;i++)if(o->producers[i].active){int e=ssx3_replay_frame_close(&o->producers[i].view);if(e)return e;o->producers[i].active=0;}
  if(o->plan){int e=ssx3_grid_actor_restore_plan_close(&o->plan);if(e)return e;}
  free(o->producers);o->producers=NULL;o->cancel.completed=1;return first;
 }
 if(o->partial_class14){int e=ssx3_grid_class14_close(&o->partial_class14);if(o->partial_class14)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_class15){int e=ssx3_grid_class15_close(&o->partial_class15);if(o->partial_class15)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_class22){int e=ssx3_grid_disabled_actor_close(&o->partial_class22);if(o->partial_class22)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_class5){int e=ssx3_grid_class5_close(&o->partial_class5);if(o->partial_class5)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_rail){int e=ssx3_player_rail_close(&o->partial_rail,o->services.scene);if(o->partial_rail)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_hidden_paths){
  struct ssx3_grid_hidden_paths **owner=o->partial_hidden_paths->owner;
  int e=ssx3_grid_hidden_paths_close(o->partial_hidden_paths);if(*owner)return e?e:EBUSY;o->partial_hidden_paths=NULL;if(e&&!first)first=o->cancel.cleanup_error=e;
 }
 if(o->partial_class7){int e=ssx3_grid_disabled_actor_close(&o->partial_class7);if(o->partial_class7)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_class19){int e=ssx3_grid_disabled_actor_close(&o->partial_class19);if(o->partial_class19)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_class4){int e=ssx3_grid_class4_close(&o->partial_class4);if(o->partial_class4)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_class8){int e=ssx3_grid_disabled_actor_close(&o->partial_class8);if(o->partial_class8)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_basic){struct ssx3_grid_class4_actor *base=&o->partial_basic->base;int e=ssx3_grid_class4_close(&base);if(base)return e?e:EBUSY;o->partial_basic=NULL;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_class9){int e=ssx3_grid_class9_close(&o->partial_class9);if(o->partial_class9)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_class10){int e=ssx3_grid_disabled_actor_close(&o->partial_class10);if(o->partial_class10)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_class11){int e=ssx3_grid_disabled_actor_close(&o->partial_class11);if(o->partial_class11)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_class16){int e=ssx3_grid_disabled_actor_close(&o->partial_class16);if(o->partial_class16)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->partial_class17){int e=ssx3_grid_class0_close(&o->partial_class17);if(o->partial_class17)return e?e:EBUSY;if(e&&!first)first=o->cancel.cleanup_error=e;}
 if(o->record_active){int e=ssx3_replay_frame_close(&o->record_view);if(e)return e;o->record_active=0;}
 if(o->plan){int e=ssx3_grid_actor_restore_plan_close(&o->plan);if(e)return e;}
 o->cancel.completed=1;return first;
}

int ssx3_grid_actor_snapshot_abort_continue(struct ssx3_grid_actor_snapshot_restore *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!o->stage)return EINVAL;
 if(o->cancel_running)return EBUSY;
 if(!o->aborting){o->aborting=1;if(!o->cancel.operation_error)o->cancel.operation_error=o->error;}
 o->cancel_running=1;int error=snapshot_abort_step(o);o->cancel_running=0;*out=o->cancel;
 if(out->completed){memset(o,0,sizeof *o);return out->cleanup_error;}
 return error?error:EBUSY;
}
int ssx3_grid_actor_snapshot_abort(struct ssx3_grid_actor_snapshot_restore *o)
{
 struct ssx3_sound_cancel_outcome out={0};int error=ssx3_grid_actor_snapshot_abort_continue(o,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;
}
