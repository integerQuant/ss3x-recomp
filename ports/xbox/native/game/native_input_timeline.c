#include "native_input_timeline.h"
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#define INPUT_CAPACITY SSX3_NATIVE_INPUT_TIMELINE_CAPACITY
#define INPUT_READERS 8u
struct cursor {uint64_t next,token;unsigned active,claimed;};
struct ssx3_native_input_timeline {
 pthread_mutex_t lock;uint64_t generation,base,next,token,last_end;struct cursor readers[INPUT_READERS];
 struct ssx3_native_input_observation records[INPUT_CAPACITY];
};
static atomic_uint_fast64_t next_generation=1;
static void reclaim(struct ssx3_native_input_timeline *t)
{
 uint64_t minimum=t->next;
 for(unsigned i=0;i<INPUT_READERS;i++)if(t->readers[i].active&&t->readers[i].next<minimum)minimum=t->readers[i].next;
 t->base=minimum;
}
static struct cursor *find(struct ssx3_native_input_timeline *t,struct ssx3_native_input_reader r)
{
 if(r.generation!=t->generation||!r.token||r.slot>=INPUT_READERS)return NULL;
 struct cursor *c=&t->readers[r.slot];return c->active&&c->token==r.token?c:NULL;
}
int ssx3_native_input_timeline_open(struct ssx3_native_input_timeline **out)
{
 if(!out||*out)return EINVAL;
 struct ssx3_native_input_timeline *t=calloc(1,sizeof *t);if(!t)return ENOMEM;
 int e=pthread_mutex_init(&t->lock,NULL);if(e){free(t);return e;}
 uint_fast64_t generation=atomic_load(&next_generation);
 for(;;){if(!generation||generation==UINT64_MAX){pthread_mutex_destroy(&t->lock);free(t);return EOVERFLOW;}
  if(atomic_compare_exchange_weak(&next_generation,&generation,generation+1))break;}
 t->generation=generation;*out=t;return 0;
}
int ssx3_native_input_timeline_publish(struct ssx3_native_input_timeline *t,const struct ssx3_native_input_observation *o)
{
 if(!t||!o||o->end_ns<o->begin_ns)return EINVAL;
 int e=pthread_mutex_lock(&t->lock);if(e)return e;reclaim(t);
 if(t->next&&o->end_ns<t->last_end)e=ERANGE;
 else if(t->next==UINT64_MAX)e=EOVERFLOW;
 else if(t->next-t->base>=INPUT_CAPACITY)e=ENOBUFS;
 else{struct ssx3_native_input_observation *p=&t->records[t->next%INPUT_CAPACITY];*p=*o;p->generation=t->generation;p->sequence=t->next++;t->last_end=o->end_ns;reclaim(t);}
 int u=pthread_mutex_unlock(&t->lock);return e?e:u;
}
static int register_reader(struct ssx3_native_input_timeline *t,uint64_t expected,int check,uint64_t begin,uint64_t end,struct ssx3_native_input_reader *r)
{
 if(!t||!r)return EINVAL;int e=pthread_mutex_lock(&t->lock);if(e)return e;
 unsigned i;for(i=0;i<INPUT_READERS&&t->readers[i].active;i++);
 uint64_t start=t->next;
 if(check==2){
  if(!expected||expected>t->next||t->next-expected>=INPUT_CAPACITY)e=ESTALE;
  else{
   const struct ssx3_native_input_observation *seed=&t->records[(expected-1)%INPUT_CAPACITY];
   if(seed->sequence!=expected-1||seed->generation!=t->generation||seed->begin_ns!=begin||seed->end_ns!=end)e=ESTALE;
   else start=expected;
  }
 }else if(check&&t->next!=expected)e=ESTALE;
 if(!e&&(i==INPUT_READERS||t->token==UINT64_MAX))e=i==INPUT_READERS?ENOSPC:EOVERFLOW;
 if(!e){uint64_t token=++t->token;t->readers[i]=(struct cursor){.next=start,.token=token,.active=1};*r=(struct ssx3_native_input_reader){t->generation,token,i};reclaim(t);}
 int u=pthread_mutex_unlock(&t->lock);return e?e:u;
}
int ssx3_native_input_timeline_register(struct ssx3_native_input_timeline *t,struct ssx3_native_input_reader *r)
{return register_reader(t,0,0,0,0,r);}
int ssx3_native_input_timeline_register_at(struct ssx3_native_input_timeline *t,uint64_t expected,struct ssx3_native_input_reader *r)
{return register_reader(t,expected,1,0,0,r);}
int ssx3_native_input_timeline_register_after(struct ssx3_native_input_timeline *t,uint64_t expected,uint64_t begin,uint64_t end,struct ssx3_native_input_reader *r)
{return register_reader(t,expected,2,begin,end,r);}
int ssx3_native_input_timeline_claim(struct ssx3_native_input_timeline *t,struct ssx3_native_input_reader r,uint64_t cutoff,struct ssx3_native_input_observation *out)
{
 if(!t||!out)return EINVAL;int e=pthread_mutex_lock(&t->lock);if(e)return e;
 struct cursor *c=find(t,r);if(!c)e=EINVAL;else if(c->claimed)e=EBUSY;else if(c->next==t->next)e=EAGAIN;
 else {struct ssx3_native_input_observation *p=&t->records[c->next%INPUT_CAPACITY];if(p->end_ns>cutoff)e=EAGAIN;else {*out=*p;c->claimed=1;}}
 int u=pthread_mutex_unlock(&t->lock);return e?e:u;
}
int ssx3_native_input_timeline_ack(struct ssx3_native_input_timeline *t,struct ssx3_native_input_reader r,uint64_t sequence)
{
 if(!t)return EINVAL;int e=pthread_mutex_lock(&t->lock);if(e)return e;
 struct cursor *c=find(t,r);if(!c)e=EINVAL;else if(!c->claimed||c->next!=sequence)e=EINVAL;else{c->claimed=0;++c->next;reclaim(t);}
 int u=pthread_mutex_unlock(&t->lock);return e?e:u;
}
int ssx3_native_input_timeline_rebase(struct ssx3_native_input_timeline *t,struct ssx3_native_input_reader r,uint64_t next,uint64_t begin,uint64_t end)
{
 if(!t||!next||end<begin)return EINVAL;int e=pthread_mutex_lock(&t->lock);if(e)return e;
 struct cursor *c=find(t,r);
 if(!c)e=EINVAL;else if(c->claimed)e=EBUSY;else if(next<c->next)e=EALREADY;else if(next>t->next)e=ERANGE;
 else {
  const struct ssx3_native_input_observation *o=&t->records[(next-1)%INPUT_CAPACITY];
  if((next>c->next&&next-1<t->base)||o->generation!=t->generation||o->sequence!=next-1||o->begin_ns!=begin||o->end_ns!=end)e=ESTALE;
  else {c->next=next;reclaim(t);}
 }
 int u=pthread_mutex_unlock(&t->lock);return e?e:u;
}
int ssx3_native_input_timeline_pending_before(struct ssx3_native_input_timeline *t,struct ssx3_native_input_reader r,uint64_t cutoff,int *pending)
{
 if(!t||!pending)return EINVAL;*pending=0;int e=pthread_mutex_lock(&t->lock);if(e)return e;
 struct cursor *c=find(t,r);if(!c)e=EINVAL;else if(c->claimed)e=EBUSY;
 else if(c->next<t->next)*pending=t->records[c->next%INPUT_CAPACITY].end_ns<=cutoff;
 int u=pthread_mutex_unlock(&t->lock);return e?e:u;
}
int ssx3_native_input_timeline_cancel(struct ssx3_native_input_timeline *t,struct ssx3_native_input_reader r)
{
 if(!t)return EINVAL;int e=pthread_mutex_lock(&t->lock);if(e)return e;
 struct cursor *c=find(t,r);if(!c)e=EINVAL;else{*c=(struct cursor){0};reclaim(t);}
 int u=pthread_mutex_unlock(&t->lock);return e?e:u;
}
int ssx3_native_input_timeline_close(struct ssx3_native_input_timeline **owner)
{
 if(!owner||!*owner)return EINVAL;struct ssx3_native_input_timeline *t=*owner;
 int e=pthread_mutex_lock(&t->lock);if(e)return e;
 for(unsigned i=0;i<INPUT_READERS;i++)if(t->readers[i].active){pthread_mutex_unlock(&t->lock);return EBUSY;}
 e=pthread_mutex_unlock(&t->lock);if(e)return e;e=pthread_mutex_destroy(&t->lock);if(e)return e;free(t);*owner=NULL;return 0;
}
int ssx3_native_input_timeline_snapshot(struct ssx3_native_input_timeline *t,struct ssx3_native_input_reader r,struct ssx3_native_input_timeline_image *out)
{
 if(!t||!out)return EINVAL;int e=pthread_mutex_lock(&t->lock);if(e)return e;
 struct cursor *c=find(t,r);
 if(!c)e=EINVAL;
 else if(c->next<t->base||c->next>t->next||t->next-c->next>INPUT_CAPACITY||(c->claimed&&c->next==t->next))e=EILSEQ;
 else {out->next_sequence=c->next;out->count=(uint32_t)(t->next-c->next);out->claimed=c->claimed;out->has_last_end=t->next!=0;out->last_end=out->has_last_end?t->last_end:0;
  for(uint32_t i=0;i<out->count;i++){out->records[i]=t->records[(c->next+i)%INPUT_CAPACITY];out->records[i].generation=0;}}
 int u=pthread_mutex_unlock(&t->lock);return e?e:u;
}
int ssx3_native_input_timeline_image_validate(const struct ssx3_native_input_timeline_image *image)
{
 if(!image)return EINVAL;
 if(image->count>INPUT_CAPACITY||image->claimed>1||image->has_last_end>1||(image->claimed&&!image->count)||image->count>UINT64_MAX-image->next_sequence)return EILSEQ;
 if(image->has_last_end!=(image->next_sequence+image->count!=0)||(!image->has_last_end&&image->last_end))return EILSEQ;
 for(uint32_t i=0;i<image->count;i++){
  const struct ssx3_native_input_observation *v=&image->records[i];
  if(v->generation||v->sequence!=image->next_sequence+i||v->begin_ns>v->end_ns||(i&&v->end_ns<image->records[i-1].end_ns))return EILSEQ;
  for(unsigned p=0;p<4;p++)if(v->result[p].sample_count!=0&&v->result[p].sample_count!=24)return EILSEQ;
 }
 if(image->count&&image->last_end!=image->records[image->count-1].end_ns)return EILSEQ;
 return 0;
}
int ssx3_native_input_timeline_restore(struct ssx3_native_input_timeline **out,struct ssx3_native_input_reader *reader,const struct ssx3_native_input_timeline_image *image)
{
 if(!out||*out||!reader||reader->token||reader->generation)return EINVAL;int e=ssx3_native_input_timeline_image_validate(image);if(e)return e;
 struct ssx3_native_input_timeline *t=NULL;e=ssx3_native_input_timeline_open(&t);if(e)return e;
 t->base=t->next=image->next_sequence;t->token=1;t->readers[0]=(struct cursor){.next=image->next_sequence,.token=1,.active=1,.claimed=image->claimed};
 for(uint32_t i=0;i<image->count;i++){struct ssx3_native_input_observation *v=&t->records[(image->next_sequence+i)%INPUT_CAPACITY];*v=image->records[i];v->generation=t->generation;}
 t->next+=image->count;if(image->has_last_end)t->last_end=image->last_end;
 *reader=(struct ssx3_native_input_reader){t->generation,1,0};*out=t;return 0;
}
