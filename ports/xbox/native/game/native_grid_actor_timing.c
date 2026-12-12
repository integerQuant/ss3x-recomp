#include "native_grid_actor_timing.h"
#include "native_grid_actor_process.h"
#include "native_grid_actor_snapshot.h"
#include "native_grid_actor_counters.h"
#include "native_grid_basic_owner.h"
#include "native_grid_class14_owner.h"
#include "native_grid_class5_owner.h"
#include "native_grid_class4_controller.h"
#include "native_grid_roller_controller.h"
#include "native_grid_object.h"
#include "native_player_rail_owner.h"
#include "native_replay_timing.h"
#include "native_replay_file.h"
#include "native_actor.h"
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { HEADER=64,TRAILER=4,ROW=20,MAX_ACTORS=SSX3_REPLAY_MAX_BYTES/sizeof(struct ssx3_grid_actor_timing) };
static int basic_valid(const struct ssx3_grid_basic_timing *v)
{
 if(!v||v->segment_count>16||v->receipt_count>17||
    (v->script_due|v->crossing_due|v->started|v->endpoint_armed|v->step_seen|v->active)>1)return EILSEQ;
 if(!v->active&&(v->receipt_count||v->started))return EILSEQ;
 if(!v->started&&(v->segment_count||v->script_due||v->crossing_due||v->endpoint_armed||v->step_seen))return EILSEQ;
 if(v->crossing_due&&!v->script_due)return EILSEQ;
 for(unsigned i=0;i<v->segment_count;i++)if(!isfinite(v->segments[i][0])||!isfinite(v->segments[i][1]))return EILSEQ;
 for(unsigned i=0;i<v->receipt_count;i++)if(!isfinite(v->receipts[i][0])||!isfinite(v->receipts[i][1]))return EILSEQ;
 return 0;
}
int ssx3_grid_basic_timing_capture(const struct ssx3_grid_basic_actor *a,struct ssx3_grid_basic_timing *out)
{
 if(!a||!out)return EINVAL;
 if(a->physics_receipt_borrowed)return EBUSY;
 struct ssx3_grid_basic_timing v={.script_due=a->physics_script_due,.crossing_due=a->physics_crossing_due,
  .started=a->physics_started,.endpoint_armed=a->physics_endpoint_armed,.step_seen=a->physics_step_seen,
  .active=a->physics_segments_active,.segment_count=a->physics_segment_count,.receipt_count=a->physics_receipt_count};
 if(v.segment_count>16||v.receipt_count>17)return ERANGE;
 memcpy(v.segments,a->physics_segments,v.segment_count*sizeof v.segments[0]);
 memcpy(v.receipts,a->physics_receipt,v.receipt_count*sizeof v.receipts[0]);
 int e=basic_valid(&v);if(!e)*out=v;return e;
}
static void apply_basic(struct ssx3_grid_basic_actor *a,const struct ssx3_grid_basic_timing *v)
{
 a->physics_script_due=v->script_due;a->physics_crossing_due=v->crossing_due;
 a->physics_started=v->started;a->physics_endpoint_armed=v->endpoint_armed;
 a->physics_step_seen=v->step_seen;a->physics_segments_active=v->active;
 a->physics_segment_count=v->segment_count;a->physics_receipt_count=v->receipt_count;
 memcpy(a->physics_segments,v->segments,sizeof v->segments);
 memcpy(a->physics_receipt,v->receipts,sizeof v->receipts);
}
int ssx3_grid_basic_timing_restore(struct ssx3_grid_basic_actor *a,const struct ssx3_grid_basic_timing *v)
{
 if(!a||!v)return EINVAL;
 if(a->physics_receipt_borrowed||a->base.actor.process)return EBUSY;
 int e=basic_valid(v);if(!e)apply_basic(a,v);return e;
}
static int is_basic(unsigned cls){return cls>=1&&cls<=3;}
static size_t lanes(unsigned cls,uint32_t nodes)
{
 switch(cls){
 case 4:return 2;
 case 14:return 3;
 case 5:return 5*(size_t)nodes;
 case 20:case 21:return 4*(size_t)nodes;
 default:return 0;
 }
}
static int shape(const struct ssx3_grid_actor_timing *r)
{
 unsigned cls=r->source_class;
 if(cls>=23||cls==12||r->bucket!=(cls==6?8u:1u)||r->has_object>1||(!r->has_object&&r->object)||
    (cls==6&&!r->has_object)||r->pose_dirty>1||(!r->controller&&r->pose_dirty)||
    r->controller>SSX3_GRID_CLASS4_CONTROLLER_ROLLER+1u)return EILSEQ;
 if(r->controller&&cls>4&&cls!=13&&cls!=14&&cls!=17)return EILSEQ;
 if(r->contact_rate&&r->contact_rate!=90)return EILSEQ;
 if(r->motion_rate&&(cls!=4||r->motion_rate!=90))return EILSEQ;
 if((cls==5||cls==20||cls==21)!=!!r->nodes||r->nodes>SSX3_REPLAY_MAX_BYTES/16)return EILSEQ;
 if(cls==5&&ssx3_grid_deform_geometry_count((int32_t)r->nodes))return EILSEQ;
 if((cls==20||cls==21)&&r->nodes<3)return EILSEQ;
 if(!lanes(cls,r->nodes)&&r->contact_rate)return EILSEQ;
 return 0;
}
static int row_size(const struct ssx3_grid_actor_timing *r,size_t *out)
{
 int e=shape(r);if(e)return e;
 size_t n=lanes(r->source_class,r->nodes);
 if(!!r->values!=!!n||!!r->basic!=is_basic(r->source_class))return EILSEQ;
 if(r->basic){
  e=basic_valid(r->basic);if(e)return e;
  if(r->basic->crossing_due&&r->source_class!=3)return EILSEQ;
  *out=ROW+4+8*(r->basic->segment_count+r->basic->receipt_count);return 0;
 }
 int force=0;
 for(size_t i=0;i<n;i++){
  if(!isfinite(r->values[i]))return EILSEQ;
  if((r->source_class!=4||i==0)&&r->values[i]!=0.0f)force=1;
 }
 if(force&&!r->contact_rate)return EILSEQ;
 *out=ROW+n*4;return 0;
}
static int compare_key(const void *a,const void *b)
{
 uint64_t x=*(const uint64_t *)a,y=*(const uint64_t *)b;return (x>y)-(x<y);
}
static int image_size(const struct ssx3_grid_timing_image *v,const struct ssx3_replay_timing_step *step,size_t *out)
{
 if(!v||!step||!v->epoch||!v->step||!v->world_step||!v->roster||v->count>MAX_ACTORS||!!v->actors!=!!v->count)return EINVAL;
 if(v->epoch!=step->epoch||v->step!=step->step||v->world_step!=step->world_step||v->paused_ns!=step->paused_ns||
    v->legacy_tick!=step->legacy_tick||v->roster!=step->roster)return ESTALE;
 uint64_t *keys=v->count?malloc(v->count*sizeof *keys):NULL;
 if(v->count&&!keys)return ENOMEM;
 int e=0;size_t n=HEADER+TRAILER,budget=SSX3_REPLAY_MAX_BYTES;
 for(size_t i=0;i<v->count;i++){
  const struct ssx3_grid_actor_timing *r=v->actors+i;
  if(i&&v->actors[i-1].bucket>r->bucket){e=EILSEQ;break;}
  keys[i]=((uint64_t)r->bucket<<32)|r->source_id;
  size_t bytes;e=row_size(r,&bytes);if(e)break;
  size_t live=r->basic?sizeof *r->basic:lanes(r->source_class,r->nodes)*sizeof(float);
  if(live>budget){e=ENOSPC;break;}
  budget-=live;
  if(bytes>SSX3_REPLAY_MAX_BYTES-n){e=ENOSPC;break;}
  n+=bytes;
 }
 if(!e&&v->count){
  qsort(keys,v->count,sizeof *keys,compare_key);
  for(size_t i=1;i<v->count;i++)if(keys[i]==keys[i-1]){e=EEXIST;break;}
 }
 free(keys);if(!e)*out=n;return e;
}
void ssx3_grid_timing_close(struct ssx3_grid_timing_image *v)
{
 if(!v)return;
 for(size_t i=0;i<v->count;i++){free(v->actors[i].values);free(v->actors[i].basic);}
 free(v->actors);*v=(struct ssx3_grid_timing_image){0};
}
static void put(unsigned char *p,uint32_t n)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(n>>(8*i));}
static uint32_t get(const unsigned char *p)
{return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void put64(unsigned char *p,uint64_t n)
{put(p,(uint32_t)n);put(p+4,(uint32_t)(n>>32));}
static uint64_t get64(const unsigned char *p)
{return get(p)|((uint64_t)get(p+4)<<32);}
static void putf(unsigned char *p,float x)
{uint32_t n;memcpy(&n,&x,4);put(p,n);}
static float getf(const unsigned char *p)
{uint32_t n=get(p);float x;memcpy(&x,&n,4);return x;}
static uint32_t checksum(const unsigned char *p,size_t n)
{
 uint32_t h=2166136261u;
 for(size_t i=0;i<n;i++)h=(h^p[i])*16777619u;
 return h;
}
int ssx3_grid_timing_encode(const struct ssx3_grid_timing_image *v,const struct ssx3_replay_timing_step *step,
 void **out,size_t *length)
{
 if(!out||*out||!length)return EINVAL;
 size_t size;int e=image_size(v,step,&size);if(e)return e;
 unsigned char *p=malloc(size);if(!p)return ENOMEM;
 memcpy(p,"SSX3WT01",8);put(p+8,(uint32_t)size);put(p+12,(uint32_t)v->count);
 put64(p+16,v->epoch);put64(p+24,v->step);put64(p+32,v->world_step);put64(p+40,v->paused_ns);
 put(p+48,v->legacy_tick);put(p+52,v->roster);put(p+56,v->next_id);put(p+60,v->next_class6_id);
 size_t at=HEADER;
 for(size_t i=0;i<v->count;i++){
  const struct ssx3_grid_actor_timing *r=v->actors+i;
  put(p+at,r->bucket|(r->source_class<<8)|(r->controller<<16)|(r->pose_dirty<<24)|(r->has_object<<25));
  put(p+at+4,r->source_id);put(p+at+8,r->object);put(p+at+12,r->nodes);
  put(p+at+16,r->motion_rate|(r->contact_rate<<16));at+=ROW;
  if(r->basic){
   const struct ssx3_grid_basic_timing *b=r->basic;
   put(p+at,b->script_due|(b->crossing_due<<1)|(b->started<<2)|(b->endpoint_armed<<3)|(b->step_seen<<4)|
    (b->active<<5)|(b->segment_count<<8)|(b->receipt_count<<16));at+=4;
   for(unsigned j=0;j<b->segment_count;j++)for(unsigned k=0;k<2;k++,at+=4)putf(p+at,b->segments[j][k]);
   for(unsigned j=0;j<b->receipt_count;j++)for(unsigned k=0;k<2;k++,at+=4)putf(p+at,b->receipts[j][k]);
  }
  size_t n=lanes(r->source_class,r->nodes);
  for(size_t j=0;j<n;j++,at+=4)putf(p+at,r->values[j]);
 }
 put(p+at,checksum(p,at));*out=p;*length=size;return 0;
}
static int decode_row(const unsigned char *p,size_t end,size_t *pos,size_t *budget,struct ssx3_grid_actor_timing *r)
{
 size_t at=*pos;
 if(end-at<ROW)return EILSEQ;
 uint32_t tag=get(p+at),rates=get(p+at+16);
 if(tag>>26)return EILSEQ;
 r->bucket=tag&255;r->source_class=(tag>>8)&255;r->controller=(tag>>16)&255;
 r->pose_dirty=(tag>>24)&1;r->has_object=tag>>25;
 r->source_id=get(p+at+4);r->object=get(p+at+8);r->nodes=get(p+at+12);
 r->motion_rate=rates&65535;r->contact_rate=rates>>16;at+=ROW;
 int e=shape(r);if(e)return e;
 if(is_basic(r->source_class)){
  if(end-at<4)return EILSEQ;
  uint32_t flags=get(p+at);at+=4;
  unsigned segments=(flags>>8)&255,receipts=flags>>16;
  if((flags&192)||segments>16||receipts>17||segments+receipts>(end-at)/8)return EILSEQ;
  if(*budget<sizeof *r->basic)return ENOSPC;
  *budget-=sizeof *r->basic;
  struct ssx3_grid_basic_timing *b=calloc(1,sizeof *b);if(!b)return ENOMEM;
  r->basic=b;b->script_due=flags&1;b->crossing_due=(flags>>1)&1;b->started=(flags>>2)&1;
  b->endpoint_armed=(flags>>3)&1;b->step_seen=(flags>>4)&1;b->active=(flags>>5)&1;
  b->segment_count=segments;b->receipt_count=receipts;
  for(unsigned j=0;j<segments;j++)for(unsigned k=0;k<2;k++,at+=4)b->segments[j][k]=getf(p+at);
  for(unsigned j=0;j<receipts;j++)for(unsigned k=0;k<2;k++,at+=4)b->receipts[j][k]=getf(p+at);
 }
 size_t n=lanes(r->source_class,r->nodes);
 if(n>(end-at)/4)return EILSEQ;
 if(n){
  if(n>*budget/sizeof *r->values)return ENOSPC;
  *budget-=n*sizeof *r->values;
  r->values=malloc(n*sizeof *r->values);if(!r->values)return ENOMEM;
  for(size_t j=0;j<n;j++,at+=4)r->values[j]=getf(p+at);
 }
 *pos=at;return 0;
}
int ssx3_grid_timing_decode(const void *data,size_t size,const struct ssx3_replay_timing_step *step,
 struct ssx3_grid_timing_image *out)
{
 if(!data||!step||!out||out->actors||out->count||out->epoch)return EINVAL;
 const unsigned char *p=data;
 if(size<HEADER+TRAILER||size>SSX3_REPLAY_MAX_BYTES||memcmp(p,"SSX3WT01",8)||get(p+8)!=size)return EILSEQ;
 size_t end=size-TRAILER,count=get(p+12);
 if(count>MAX_ACTORS||count>(end-HEADER)/ROW)return EILSEQ;
 if(get(p+end)!=checksum(p,end))return EBADMSG;
 struct ssx3_grid_timing_image v={.epoch=get64(p+16),.step=get64(p+24),.world_step=get64(p+32),
  .paused_ns=get64(p+40),.legacy_tick=get(p+48),.roster=get(p+52),.next_id=get(p+56),.next_class6_id=get(p+60)};
 if(count){v.actors=calloc(count,sizeof *v.actors);if(!v.actors)return ENOMEM;}
 v.count=count;
 int e=0;size_t at=HEADER,length=0,budget=SSX3_REPLAY_MAX_BYTES;
 for(size_t i=0;i<count;i++){e=decode_row(p,end,&at,&budget,v.actors+i);if(e)break;}
 if(!e&&at!=end)e=EILSEQ;
 if(!e)e=image_size(&v,step,&length);
 if(!e&&size!=length)e=EILSEQ;
 if(e){ssx3_grid_timing_close(&v);return e;}
 *out=v;return 0;
}
static int inventory(struct ssx3_grid_actor_process *p,const void *owner,const struct ssx3_replay_timing_step *step,size_t *count)
{
 if(!p||!owner||!step||!p->source_actor||!p->changes)return EINVAL;
 if(!ssx3_native_actor_is_current(p->source_actor))return EPERM;
 if(p->physics_owner!=owner||p->physics_rate!=90||p->physics_completed!=step->world_step)return ESTALE;
 if(p->physics_error)return p->physics_error;
 int admission=ssx3_grid_actor_physics_world_admit(p);if(admission)return admission;
 if(p->physics_stage||p->physics_running||p->physics_aborting||p->danger_frame_borrowers||
    p->retirement_owned_active||(p->registry&&p->registry->traversals))return EBUSY;
 uint32_t counts[23]={0};size_t n=0;
 for(unsigned i=0;i<9;i++){
  struct ssx3_grid_actor_bucket *b=p->buckets+i;
  if(b->pending.first||b->pending.last||b->retiring||b->merge_active||b->merge_running||
     b->retirement_kind||b->retirement_running||b->cursors)return EBUSY;
  struct ssx3_grid_actor *prev=NULL;
  for(struct ssx3_grid_actor *a=b->active.first;a;a=a->next){
   if(a->process!=p||a->bucket!=i||a->previous!=prev||a->source_class>=23||!a->bound||a->pending||a->retire_pending)return ESTALE;
   int e=ssx3_grid_actor_snapshot_supported(a);if(e)return e;
   if(++n>MAX_ACTORS)return ENOSPC;
   ++counts[a->source_class];prev=a;
  }
  if(prev!=b->active.last)return ESTALE;
 }
 for(unsigned i=0;i<23;i++)if(counts[i]!=p->class_count[i])return ESTALE;
 *count=n;return 0;
}
static int describe(struct ssx3_grid_actor *a,struct ssx3_grid_actor_timing *r)
{
 *r=(struct ssx3_grid_actor_timing){.source_class=a->source_class,.bucket=a->bucket,.source_id=a->source_id,
  .has_object=a->object!=NULL,.object=a->object?a->object->draw.lighting_subject.handle:0,.contact_rate=a->contact_rate};
 struct ssx3_grid_class4_controller *c=ssx3_grid_actor_physics_controller(a);
 if(c){
  if((unsigned)c->kind>SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ENOTSUP;
  if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER&&
     (!c->roller||c->roller->physics_pending||c->roller->physics_prepared))return EBUSY;
  r->controller=(unsigned)c->kind+1;r->pose_dirty=c->pose_dirty;
 }
 switch(a->kind){
 case SSX3_GRID_ACTOR_BASIC:
  if(&a->basic->base.actor!=a||a->basic->physics_receipt_borrowed||a->basic->base.pending_controller||
     a->basic->base.controller_error||a->basic->base.update_failure)return EBUSY;
  break;
 case SSX3_GRID_ACTOR_CLASS4:
  if(&a->class4->actor!=a||a->class4->pending_controller||a->class4->controller_error||a->class4->update_failure)return EBUSY;
  r->motion_rate=a->class4->motion_rate;break;
 case SSX3_GRID_ACTOR_CLASS14:
  if(&a->class14->actor!=a||a->class14->pending_controller||a->class14->controller_error||a->class14->update_failure||
     a->class14->detached||a->class14->retiring)return EBUSY;
  break;
 case SSX3_GRID_ACTOR_CLASS5:
  if(&a->class5->actor!=a||!a->class5->segments.nodes||a->class5->segments.count<=0||
     a->class5->detached||a->class5->retiring||a->class5->failure)return ESTALE;
  r->nodes=(uint32_t)a->class5->segments.count;break;
 case SSX3_GRID_ACTOR_FLOAT_RAIL:case SSX3_GRID_ACTOR_SPRING_RAIL:
  if(&a->rail->actor!=a||!a->rail->nodes||!a->rail->count||a->rail->count>UINT32_MAX||
     a->rail->source_class!=(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL?SSX3_PLAYER_FLOAT_RAIL:SSX3_PLAYER_SPRING_RAIL))return ESTALE;
  r->nodes=(uint32_t)a->rail->count;break;
 default:break;
 }
 return shape(r);
}
static void transfer(float *live,float *saved,size_t n,int restore)
{
 if(restore)memcpy(live,saved,n*sizeof *live);
 else memcpy(saved,live,n*sizeof *saved);
}
static void reactions(struct ssx3_grid_actor *a,float *values,int restore)
{
 switch(a->kind){
 case SSX3_GRID_ACTOR_CLASS4:
  transfer(&a->class4->force_4c,values,1,restore);
  transfer(&a->class4->velocity_50,values+1,1,restore);break;
 case SSX3_GRID_ACTOR_CLASS14:
  transfer(&a->class14->motion.force_40,values,1,restore);
  transfer(&a->class14->motion.torque_5c,values+1,1,restore);
  transfer(&a->class14->motion.torque_6c,values+2,1,restore);break;
 case SSX3_GRID_ACTOR_CLASS5:
  for(int32_t i=0;i<a->class5->segments.count;i++,values+=5){
   struct ssx3_grid_deform_segment *s=a->class5->segments.nodes+i;
   transfer(s->force,values,4,restore);transfer(&s->value_40,values+4,1,restore);
  }
  break;
 case SSX3_GRID_ACTOR_FLOAT_RAIL:case SSX3_GRID_ACTOR_SPRING_RAIL:
  for(size_t i=0;i<a->rail->count;i++,values+=4)
   transfer(a->rail->nodes[i].other_vectors[a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL?0:3],values,4,restore);
  break;
 default:break;
 }
}
int ssx3_grid_timing_capture(struct ssx3_grid_actor_process *p,const void *owner,
 const struct ssx3_replay_timing_step *step,struct ssx3_grid_timing_image *out)
{
 if(!out||out->epoch||out->actors||out->count)return EINVAL;
 size_t count;int e=inventory(p,owner,step,&count);if(e)return e;
 struct ssx3_grid_timing_image v={.epoch=step->epoch,.step=step->step,.world_step=step->world_step,
  .paused_ns=step->paused_ns,.legacy_tick=step->legacy_tick,.roster=step->roster,
  .next_id=p->source_counters?p->source_counters->next_id:p->next_id,
  .next_class6_id=p->source_counters?p->source_counters->next_class6_id:p->next_class6_id};
 if(count){v.actors=calloc(count,sizeof *v.actors);if(!v.actors)return ENOMEM;}
 size_t budget=SSX3_REPLAY_MAX_BYTES;
 for(unsigned i=0;i<9;i++)for(struct ssx3_grid_actor *a=p->buckets[i].active.first;a;a=a->next){
  struct ssx3_grid_actor_timing *r=v.actors+v.count++;
  e=describe(a,r);if(e)goto fail;
  size_t bytes=lanes(r->source_class,r->nodes)*sizeof(float);
  if(is_basic(r->source_class))bytes=sizeof *r->basic;
  if(bytes>budget){e=ENOSPC;goto fail;}budget-=bytes;
  if(is_basic(r->source_class)){
   r->basic=malloc(bytes);if(!r->basic){e=ENOMEM;goto fail;}
   e=ssx3_grid_basic_timing_capture(a->basic,r->basic);if(e)goto fail;
  }else if(bytes){
   r->values=malloc(bytes);if(!r->values){e=ENOMEM;goto fail;}
   reactions(a,r->values,0);
  }
 }
 size_t length;e=image_size(&v,step,&length);if(e)goto fail;
 *out=v;return 0;
fail:ssx3_grid_timing_close(&v);return e;
}
int ssx3_grid_timing_restore(struct ssx3_grid_actor_process *p,const void *owner,
 const struct ssx3_replay_timing_step *step,const struct ssx3_grid_timing_image *v,int commit)
{
 if(commit!=0&&commit!=1)return EINVAL;
 size_t count,length;int e=inventory(p,owner,step,&count);if(e)return e;
 e=image_size(v,step,&length);if(e)return e;
 if(count!=v->count)return ESTALE;
 size_t at=0;
 for(unsigned i=0;i<9;i++)for(struct ssx3_grid_actor *a=p->buckets[i].active.first;a;a=a->next){
  struct ssx3_grid_actor_timing live;e=describe(a,&live);if(e)return e;
  const struct ssx3_grid_actor_timing *r=v->actors+at++;
  if(live.bucket!=r->bucket||live.source_class!=r->source_class||(i!=8&&live.source_id!=r->source_id)||
     live.has_object!=r->has_object||live.object!=r->object||live.nodes!=r->nodes||live.controller!=r->controller)return ESTALE;
 }
 if(!commit)return 0;
 at=0;
 for(unsigned i=0;i<9;i++)for(struct ssx3_grid_actor *a=p->buckets[i].active.first;a;a=a->next){
  const struct ssx3_grid_actor_timing *r=v->actors+at++;
  if(i==8)a->source_id=r->source_id;
  if(r->basic)apply_basic(a->basic,r->basic);
  if(r->controller)ssx3_grid_actor_physics_controller(a)->pose_dirty=r->pose_dirty;
  if(r->values)reactions(a,r->values,1);
  if(a->kind==SSX3_GRID_ACTOR_CLASS4)a->class4->motion_rate=r->motion_rate;
  a->contact_rate=r->contact_rate;
 }
 if(p->source_counters){p->source_counters->next_id=v->next_id;p->source_counters->next_class6_id=v->next_class6_id;}
 else {p->next_id=v->next_id;p->next_class6_id=v->next_class6_id;}
 return 0;
}
