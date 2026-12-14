#include "grid/actors/actor_restore_plan.h"
#include "replay/replay_frames.h"
#include "grid/motion/deform_geometry.h"
#include "grid/resources/record12.h"
#include "replay/grid_basic_replay_prefix.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
struct planned_actor {
 struct ssx3_grid_actor_restore_record record;
 uint64_t early_references,late_references,produced,dependencies;
 unsigned ordered;
};
struct ssx3_grid_actor_restore_plan {
 struct ssx3_replay_frame backing;
 struct planned_actor *actors;
 size_t *order;
 size_t count,producer_count;
 uint32_t start,end;
 int error;unsigned ready;
};
struct scan {
 struct ssx3_grid_actor_restore_plan *plan;
 const unsigned char *payload;
 uint32_t at,end;
 size_t actor;
 const uint32_t *collision_counts;
 size_t collision_count;
 unsigned inspecting;
};
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int take(struct scan *s,uint64_t count,const unsigned char **out)
{
 if(count>s->end-s->at)return ENODATA;if(out)*out=s->payload+s->at;s->at+=(uint32_t)count;return 0;
}
static int reference(struct scan *s,uint32_t object,int early)
{
 if((uint8_t)object!=0x80u)return 0;uint32_t index=object>>8;if(index>=64)return ERANGE;
 uint64_t bit=UINT64_C(1)<<index;
 if(early)s->plan->actors[s->actor].early_references|=bit;else s->plan->actors[s->actor].late_references|=bit;return 0;
}
static int parent_reference(struct scan *s,uint32_t object,uint32_t parent)
{if(object!=parent)return EILSEQ;return reference(s,object,0);}
static int controller(struct scan *s,uint32_t kind,uint32_t parent)
{
 uint32_t size;switch(kind){case 1:size=88;break;case 2:size=64;break;case 3:size=64;break;case 4:size=72;break;case 5:size=128;break;case 6:size=148;break;case 7:size=52;break;default:return ENOTSUP;}
 const unsigned char *p;int e=take(s,size,&p);if(e)return e;
 if(kind==2){uint32_t count=word(p);if(!count||count>64)return ERANGE;if(word(p+60)!=parent)return EILSEQ;
  const unsigned char *objects;e=take(s,(uint64_t)count*4,&objects);if(e)return e;
  struct planned_actor *a=&s->plan->actors[s->actor];a->record.produces_clones=1;
  for(uint32_t i=0;i<count;i++){uint32_t key=word(objects+4*i);if((uint8_t)key!=0x80u||key>>8>=64)return ERANGE;
   uint64_t bit=UINT64_C(1)<<(key>>8);if(a->produced&bit)return EILSEQ;a->produced|=bit;}
 }
 if(kind==4)return reference(s,word(p+68),1);
 if(kind==5){uint32_t id=word(p+68);
  if(s->inspecting){
   if(!id||id>s->collision_count||word(p+124)>=s->collision_counts[id-1])return EILSEQ;
  }else if(id){struct ssx3_grid_record12 *definition=NULL;e=ssx3_replay_frame_collision_get(&s->plan->backing,id,&definition);if(e)return e;
   const struct ssx3_grid_record12_output *body=ssx3_grid_record12_output(definition);
   if(!body||body->subtype!=3||!body->value.actors)return EILSEQ;if(word(p+124)>=body->count)return ERANGE;}
  return reference(s,word(p+120),1);
 }
 if(kind==6||kind==7)return parent_reference(s,word(p),parent);
 return 0;
}
static int attachments(struct scan *s,uint32_t parent)
{
 const unsigned char *header;int e=take(s,52,&header);if(e)return e;
 uint32_t flags=word(header),kind=word(header+4),impulse=word(header+8),particles=word(header+12),splines=word(header+16);
 if(flags&~63u||particles>32||splines>INT32_MAX||!!(flags&16u)!=!!particles||!!(flags&32u)!=!!splines)return EILSEQ;
 if((flags&8u)&&impulse!=1)return ENOTSUP;
 for(uint32_t i=0;i<particles;i++)if(header[20+i]<1||header[20+i]>3)return ENOTSUP;
 if(flags&1u){e=controller(s,kind,parent);if(e)return e;s->plan->actors[s->actor].record.controller_type=kind;}
 if(flags&2u){e=take(s,80,NULL);if(e)return e;}
 if(flags&4u){const unsigned char *p;e=take(s,28,&p);if(e)return e;e=reference(s,word(p+24),0);if(e)return e;}
 if(flags&8u){const unsigned char *p;e=take(s,53,&p);if(e)return e;e=reference(s,word(p+49),0);if(e)return e;}
 for(uint32_t i=0;i<particles;i++){
  const unsigned char *p;
  if(header[20+i]==1){e=take(s,5,&p);if(e)return e;e=parent_reference(s,word(p),parent);if(e)return e;if(!p[4]){e=take(s,292,NULL);if(e)return e;}}
  else if(header[20+i]==2){e=take(s,84,&p);if(e)return e;e=parent_reference(s,word(p),parent);if(e)return e;if(!word(p+12)){e=take(s,232,NULL);if(e)return e;}}
  else{e=take(s,52,&p);if(e)return e;e=parent_reference(s,word(p),parent);if(e)return e;}
 }
 if(splines>(s->end-s->at)/52u)return ENODATA;
 for(uint32_t i=0;i<splines;i++){const unsigned char *p;e=take(s,52,&p);if(e)return e;e=parent_reference(s,word(p+48),parent);if(e)return e;}
 return 0;
}
static int actor(struct scan *s)
{
 struct planned_actor *a=&s->plan->actors[s->actor];const unsigned char *prefix;
 a->record.offset=s->at;a->record.source_ordinal=s->actor;int e=take(s,8,&prefix);if(e)return e;
 unsigned kind=word(prefix)&65535u;a->record.source_class=kind;a->record.source_id=word(prefix+4);
 if(kind==18){e=take(s,512,NULL);if(e)return e;a->record.bytes=s->at-a->record.offset;return 0;}
 if(kind==6||kind==12||kind>22)return ENOTSUP;
 const unsigned char *object;e=take(s,8,&object);if(e)return e;uint32_t parent=word(object);
 a->record.object=parent;a->record.has_object=1;e=reference(s,parent,1);if(e)return e;
 if(kind==0||(kind>=1&&kind<=4)||kind==13||kind==14||kind==17){
  const unsigned char *common;e=take(s,10,&common);if(e)return e;if(common[9]){e=attachments(s,parent);if(e)return e;}
  if(kind==0)e=take(s,8,NULL);
  else if(kind==14)e=take(s,73,NULL);
  else if(kind==4)e=take(s,69,NULL);
  else if(kind>=1&&kind<=3){
   if(!s->inspecting&&s->plan->backing.reference_owner->timing==SSX3_FRAME_RECOVERY){
    struct ssx3_replay_frame view=s->plan->backing;view.read_cursor=view.payload+s->at;
    struct ssx3_grid_basic_replay_suffix suffix;
    e=ssx3_grid_basic_replay_read_suffix(&suffix,&view);if(e)return e;
    s->at=(uint32_t)(view.read_cursor-view.payload);
   }else {e=take(s,41,NULL);if(e)return e;}
   e=take(s,kind==2?4:kind==3?24:0,NULL);
  }
 }else if(kind==5){const unsigned char *header;e=take(s,36,&header);if(e)return e;uint32_t count=word(header);
  if(count>INT32_MAX)return ERANGE;e=ssx3_grid_deform_geometry_count((int32_t)count);if(e)return e;e=take(s,(uint64_t)count*80u+48u,NULL);
 }else if(kind==7)e=take(s,8,NULL);
 else if(kind==8)e=take(s,48,NULL);
 else if(kind==9)e=take(s,36,NULL);
 else if(kind==10||kind==16||kind==19)e=0;
 else if(kind==11)e=take(s,12,NULL);
 else if(kind==15)e=take(s,44,NULL);
 else if(kind==20||kind==21){const unsigned char *header;e=take(s,60,&header);if(e)return e;uint32_t count=word(header);
  if(count<3||count>INT32_MAX)return ERANGE;const unsigned char *nodes;
  e=take(s,(uint64_t)count*(kind==20?80u:96u),&nodes);if(e)return e;
  if(kind==20)for(uint32_t i=0;i<count;i++){e=reference(s,word(nodes+(size_t)i*80u+64u),0);if(e)return e;}
 }else if(kind==22&&s->plan->backing.xbox_fade_records)e=0;
 else if(kind==22){const unsigned char *header;e=take(s,28,&header);if(e)return e;e=take(s,(uint64_t)word(header+24)*64u,NULL);}
 else return ENOTSUP;
 if(e)return e;a->record.bytes=s->at-a->record.offset;return 0;
}
static int compare_word(const void *a,const void *b)
{uint32_t x=*(const uint32_t *)a,y=*(const uint32_t *)b;return x<y?-1:x>y;}
static int order(struct ssx3_grid_actor_restore_plan *plan)
{
 size_t producer[64],producer_number[64],producer_count=0;
 for(unsigned i=0;i<64;i++)producer[i]=SIZE_MAX;
 if(plan->count>SIZE_MAX/sizeof(uint32_t))return EOVERFLOW;
 uint32_t *identities=plan->count?malloc(plan->count*sizeof *identities):NULL;if(plan->count&&!identities)return ENOMEM;
 for(size_t i=0;i<plan->count;i++){
  identities[i]=plan->actors[i].record.source_id;
  if(plan->actors[i].produced){if(producer_count==64){free(identities);return EOVERFLOW;}
   producer_number[producer_count]=i;
   for(unsigned k=0;k<64;k++)if(plan->actors[i].produced&(UINT64_C(1)<<k)){
    if(producer[k]!=SIZE_MAX){free(identities);return EILSEQ;}producer[k]=producer_count;
   }
   ++producer_count;
  }
 }
 if(plan->count>1){qsort(identities,plan->count,sizeof *identities,compare_word);
  for(size_t i=1;i<plan->count;i++)if(identities[i]==identities[i-1]){free(identities);return EILSEQ;}}
 free(identities);
 for(size_t i=0;i<plan->count;i++){
  struct planned_actor *a=&plan->actors[i];if(a->early_references&a->produced)return EDEADLK;
  uint64_t refs=a->early_references|(a->late_references&~a->produced);
  for(unsigned k=0;k<64;k++)if(refs&(UINT64_C(1)<<k)){
   if(producer[k]==SIZE_MAX)return ENODATA;if(!a->produced||(a->early_references&(UINT64_C(1)<<k)))a->dependencies|=UINT64_C(1)<<producer[k];
  }
 }
 plan->producer_count=producer_count;
 uint64_t completed=0;size_t count=0;
 while(count<producer_count){size_t before=count;
  for(size_t i=0;i<plan->count;i++){struct planned_actor *a=&plan->actors[i];
   if(!a->produced||a->ordered||(a->dependencies&~completed))continue;
   plan->order[count++]=i;a->ordered=1;
   for(size_t k=0;k<producer_count;k++)if(producer_number[k]==i){completed|=UINT64_C(1)<<k;break;}
   break;
  }
  if(count==before)return EDEADLK;
 }
 for(size_t i=0;i<plan->count;i++){struct planned_actor *a=&plan->actors[i];if(a->ordered)continue;
  if(a->dependencies&~completed)return EDEADLK;plan->order[count++]=i;a->ordered=1;
 }
 if(count!=plan->count)return EIO;
 return 0;
}
static int scan_plan(struct scan s)
{
 struct ssx3_grid_actor_restore_plan *plan=s.plan;int e;
 const unsigned char *header;e=take(&s,8,&header);if(e)return e;
 uint32_t count=word(header);if(count>INT32_MAX||word(header+4)){e=EILSEQ;return e;}
 if(count>(s.end-s.at)/8u){e=ENODATA;return e;}
 if((size_t)count>SIZE_MAX/sizeof *plan->actors||(size_t)count>SIZE_MAX/sizeof *plan->order){e=EOVERFLOW;return e;}
 plan->count=count;plan->actors=count?calloc(count,sizeof *plan->actors):NULL;plan->order=count?calloc(count,sizeof *plan->order):NULL;
 if(count&&(!plan->actors||!plan->order)){e=ENOMEM;return e;}
 for(s.actor=0;s.actor<count;s.actor++){e=actor(&s);if(e)return e;}
 plan->end=s.at;e=order(plan);if(e)return e;plan->ready=1;return 0;
}
int ssx3_grid_actor_restore_plan_inspect(const unsigned char *bytes,uint32_t size,const uint32_t *collisions,
 size_t collision_count,struct ssx3_grid_actor_restore_record *records,size_t count,uint32_t *end)
{
 if(!bytes||!end||(!records&&count)||(!collisions&&collision_count))return EINVAL;
 if(size<8||word(bytes)!=count)return EILSEQ;
 struct ssx3_grid_actor_restore_plan plan={0};
 struct scan s={.plan=&plan,.payload=bytes,.end=size,.collision_counts=collisions,
  .collision_count=collision_count,.inspecting=1};
 int e=scan_plan(s);
 if(!e){
  for(size_t i=0;i<count;i++)records[i]=plan.actors[i].record;
  *end=plan.end;
 }
 free(plan.order);free(plan.actors);return e;
}
int ssx3_grid_actor_restore_plan_open(struct ssx3_replay_frame *frame,unsigned bucket,struct ssx3_grid_actor_restore_plan **out)
{
 if(!frame||!out||*out||frame->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;if(bucket!=1)return ENOTSUP;
 uint32_t remaining;int e=ssx3_replay_frame_remaining(frame,&remaining);if(e)return e;if(remaining<8)return ENODATA;
 struct ssx3_grid_actor_restore_plan *plan=calloc(1,sizeof *plan);if(!plan)return ENOMEM;
 struct ssx3_replay_frame *owner=frame->reference_owner?frame->reference_owner:frame;
 if(owner->xbox_fade_records&&owner->timing!=SSX3_FRAME_STANDARD){free(plan);return EILSEQ;}
 e=ssx3_replay_frame_bind_native(&plan->backing,owner,frame->payload,frame->bytes);if(e){free(plan);return e;}
 plan->start=frame->bytes-remaining;
 struct scan s={.plan=plan,.payload=plan->backing.payload,.at=plan->start,.end=plan->backing.bytes};
 e=scan_plan(s);if(e)goto fail;*out=plan;return 0;
 fail:plan->error=e;{int cleanup=ssx3_replay_frame_close(&plan->backing);if(cleanup){*out=plan;return e?e:cleanup;}}
 free(plan->order);free(plan->actors);free(plan);return e;
}
size_t ssx3_grid_actor_restore_plan_producer_count(const struct ssx3_grid_actor_restore_plan *plan)
{return plan&&plan->ready?plan->producer_count:0;}
size_t ssx3_grid_actor_restore_plan_count(const struct ssx3_grid_actor_restore_plan *plan)
{return plan&&plan->ready?plan->count:0;}
uint32_t ssx3_grid_actor_restore_plan_end(const struct ssx3_grid_actor_restore_plan *plan)
{return plan&&plan->ready?plan->end:0;}
int ssx3_grid_actor_restore_plan_record(const struct ssx3_grid_actor_restore_plan *plan,size_t ordinal,struct ssx3_grid_actor_restore_record *out)
{
 if(!plan||!out)return EINVAL;if(!plan->ready)return plan->error?plan->error:EINVAL;if(ordinal>=plan->count)return ERANGE;
 *out=plan->actors[plan->order[ordinal]].record;return 0;
}
int ssx3_grid_actor_restore_plan_saved_record(const struct ssx3_grid_actor_restore_plan *plan,size_t ordinal,struct ssx3_grid_actor_restore_record *out)
{
 if(!plan||!out)return EINVAL;if(!plan->ready)return plan->error?plan->error:EINVAL;if(ordinal>=plan->count)return ERANGE;
 *out=plan->actors[ordinal].record;return 0;
}
int ssx3_grid_actor_restore_plan_bind_saved_record(const struct ssx3_grid_actor_restore_plan *plan,size_t ordinal,struct ssx3_replay_frame *view)
{
 if(!plan||!view)return EINVAL;struct ssx3_grid_actor_restore_record record;int e=ssx3_grid_actor_restore_plan_saved_record(plan,ordinal,&record);if(e)return e;
 return ssx3_replay_frame_bind_native(view,plan->backing.reference_owner,plan->backing.payload+record.offset,record.bytes);
}
int ssx3_grid_actor_restore_plan_bind_record(const struct ssx3_grid_actor_restore_plan *plan,size_t ordinal,struct ssx3_replay_frame *view)
{
 if(!plan||!view)return EINVAL;struct ssx3_grid_actor_restore_record record;int e=ssx3_grid_actor_restore_plan_record(plan,ordinal,&record);if(e)return e;
 return ssx3_replay_frame_bind_native(view,plan->backing.reference_owner,plan->backing.payload+record.offset,record.bytes);
}
int ssx3_grid_actor_restore_plan_close(struct ssx3_grid_actor_restore_plan **slot)
{
 if(!slot)return EINVAL;if(!*slot)return 0;struct ssx3_grid_actor_restore_plan *plan=*slot;
 int e=ssx3_replay_frame_close(&plan->backing);if(e)return e;free(plan->order);free(plan->actors);free(plan);*slot=NULL;return 0;
}
