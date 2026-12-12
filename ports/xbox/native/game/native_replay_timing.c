#include "native_replay_timing.h"
#include "native_replay_file.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_STEPS=SSX3_REPLAY_MAX_BYTES/sizeof(struct ssx3_replay_timing_step),
 HEADER=24,NEW_EPOCH=1u<<18,PAUSE=1u<<19 };
static unsigned mask(uint32_t roster)
{
 unsigned seen=0,slots=0;
 while(roster){
  unsigned id=roster&7u;
  if(!id||id>6||(seen&(1u<<id)))return 0;
  seen|=1u<<id;slots=2*slots+1;roster>>=3;
 }
 return slots;
}
int ssx3_replay_timing_cutoff(const struct ssx3_replay_timing_step *r,uint64_t *out)
{
 if(!r||!out||!r->step)return EINVAL;
 __uint128_t ns=((__uint128_t)r->step*1000000000+89)/90+r->paused_ns;
 if(ns>UINT64_MAX)return EOVERFLOW;
 *out=(uint64_t)ns;return 0;
}
static int follows(const struct ssx3_replay_timing_step *a,const struct ssx3_replay_timing_step *b)
{
 uint64_t cutoff;
 if(!b->epoch||!b->world_step||!mask(b->roster)||ssx3_replay_timing_cutoff(b,&cutoff))return EILSEQ;
 if(!a)return 0;
 if(b->epoch!=a->epoch)return b->epoch>a->epoch&&b->step==1?0:EILSEQ;
 if(b->step!=a->step+1||b->world_step!=a->world_step+1||b->paused_ns<a->paused_ns||
    (uint32_t)(b->legacy_tick-a->legacy_tick)>INT32_MAX)return EILSEQ;
 return 0;
}
static int valid(const struct ssx3_replay_timing_stream *s)
{return s&&s->cursor<=s->count&&s->count<=s->capacity&&s->capacity<=MAX_STEPS&&!!s->steps==!!s->capacity;}
int ssx3_replay_timing_begin(struct ssx3_replay_timing_stream *s,const struct ssx3_replay_timing_step *row)
{
 if(!valid(s)||!row)return EINVAL;
 if(s->pending_active||s->read_mask||s->cursor)return EBUSY;
 struct ssx3_replay_timing_step next=*row;
 int e=follows(s->count?s->steps+s->count-1:NULL,&next);if(e)return e;
 if(s->count==s->capacity){
  if(s->count==MAX_STEPS)return ENOSPC;
  size_t n=s->capacity?2*s->capacity:128;if(n>MAX_STEPS)n=MAX_STEPS;
  void *a=realloc(s->steps,n*sizeof *s->steps);if(!a)return ENOMEM;
  s->steps=a;s->capacity=n;
 }
 s->pending=next;memset(s->pending.input,0,sizeof s->pending.input);
 s->pending_active=1;s->written=0;return 0;
}
int ssx3_replay_timing_record_input(struct ssx3_replay_timing_stream *s,unsigned slot,const struct ssx3_replay_input_record *input)
{
 if(!valid(s)||!input||slot>=6)return EINVAL;
 if(!s->pending_active)return ENODATA;
 if(!(mask(s->pending.roster)&(1u<<slot)))return ERANGE;
 if(s->written&(1u<<slot))return EALREADY;
 if(s->written!=(1u<<slot)-1u)return EPROTO;
 s->pending.input[slot]=*input;s->written|=1u<<slot;return 0;
}
void ssx3_replay_timing_cancel(struct ssx3_replay_timing_stream *s)
{
 if(!s)return;
 s->pending=(struct ssx3_replay_timing_step){0};s->pending_active=s->written=0;
}
int ssx3_replay_timing_commit(struct ssx3_replay_timing_stream *s)
{
 if(!valid(s)||!s->pending_active||s->count>=s->capacity)return EINVAL;
 if(s->written!=mask(s->pending.roster))return ENODATA;
 int e=follows(s->count?s->steps+s->count-1:NULL,&s->pending);if(e)return e;
 s->steps[s->count++]=s->pending;ssx3_replay_timing_cancel(s);return 0;
}
static int locate(const struct ssx3_replay_timing_stream *s,uint64_t epoch,uint64_t step,size_t *index)
{
 if(!valid(s)||!epoch||!step)return EINVAL;
 if(s->pending_active||s->read_mask)return EBUSY;
 size_t lo=0,hi=s->count;
 while(lo<hi){
  size_t mid=lo+(hi-lo)/2;const struct ssx3_replay_timing_step *r=&s->steps[mid];
  if(r->epoch<epoch||(r->epoch==epoch&&r->step<step))lo=mid+1;
  else hi=mid;
 }
 if(lo==s->count||s->steps[lo].epoch!=epoch||s->steps[lo].step!=step)return ENOENT;
 *index=lo;return 0;
}
int ssx3_replay_timing_seek(struct ssx3_replay_timing_stream *s,uint64_t epoch,uint64_t step)
{
 size_t index;int e=locate(s,epoch,step,&index);if(e)return e;
 s->cursor=index;return 0;
}
int ssx3_replay_timing_read_input(struct ssx3_replay_timing_stream *s,unsigned slot,unsigned selection,struct ssx3_replay_input_record *out)
{
 if(!valid(s)||!out||slot>=6||selection>=6)return EINVAL;
 if(s->pending_active)return EBUSY;
 if(s->cursor>=s->count)return ENODATA;
 const struct ssx3_replay_timing_step *r=&s->steps[s->cursor];
 if(((r->roster>>(3*slot))&7u)!=selection+1)return ESTALE;
 if(s->read_mask&(1u<<slot))return EALREADY;
 if(s->read_mask!=(1u<<slot)-1u)return EPROTO;
 *out=r->input[slot];s->read_mask|=1u<<slot;return 0;
}
void ssx3_replay_timing_rollback(struct ssx3_replay_timing_stream *s)
{if(s)s->read_mask=0;}
int ssx3_replay_timing_advance(struct ssx3_replay_timing_stream *s)
{
 if(!valid(s))return EINVAL;
 if(s->pending_active)return EBUSY;
 if(s->cursor==s->count||s->read_mask!=mask(s->steps[s->cursor].roster))return ENODATA;
 ++s->cursor;s->read_mask=0;return 0;
}
int ssx3_replay_timing_truncate(struct ssx3_replay_timing_stream *s,uint64_t epoch,uint64_t step)
{
 size_t index;int e=locate(s,epoch,step,&index);if(e)return e;
 s->count=index+1;s->cursor=0;return 0;
}
int ssx3_replay_timing_trim(struct ssx3_replay_timing_stream *s,uint64_t epoch,uint64_t step)
{
 size_t index;int e=locate(s,epoch,step,&index);if(e)return e;
 if(s->cursor&&s->cursor<index)return EBUSY;
 s->count-=index;memmove(s->steps,s->steps+index,s->count*sizeof *s->steps);
 if(s->cursor)s->cursor-=index;
 return 0;
}
void ssx3_replay_timing_close(struct ssx3_replay_timing_stream *s)
{if(s){free(s->steps);*s=(struct ssx3_replay_timing_stream){0};}}

static void put32(unsigned char *p,uint32_t v)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));}
static uint32_t get32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put64(unsigned char *p,uint64_t v)
{put32(p,(uint32_t)v);put32(p+4,(uint32_t)(v>>32));}
static uint64_t get64(const unsigned char *p)
{return get32(p)|((uint64_t)get32(p+4)<<32);}
static uint32_t digest(const unsigned char *p,size_t n)
{
 uint32_t hash=2166136261u;
 for(size_t i=0;i<n;i++)hash=(hash^p[i])*16777619u;
 return hash;
}
static uint32_t flags(const struct ssx3_replay_timing_step *prev,const struct ssx3_replay_timing_step *r)
{
 if(!prev||prev->epoch!=r->epoch)return NEW_EPOCH;
 return prev->paused_ns==r->paused_ns?0:PAUSE;
}
static size_t row_size(uint32_t tag)
{
 unsigned slots=mask(tag&(NEW_EPOCH-1));
 if(!slots||tag>=(NEW_EPOCH|PAUSE))return 0;
 size_t size=8+(tag&NEW_EPOCH?32:tag&PAUSE?8:0);
 for(;slots;slots>>=1)size+=8;
 return size;
}
int ssx3_replay_timing_encode(const struct ssx3_replay_timing_stream *s,void **out,size_t *length)
{
 if(!out||*out||!length||!valid(s))return EINVAL;
 if(s->pending_active||s->read_mask)return EBUSY;
 if(!s->count)return ENODATA;
 size_t bytes=HEADER;
 for(size_t i=0;i<s->count;i++){
  const struct ssx3_replay_timing_step *r=s->steps+i,*prev=i?r-1:NULL;
  int e=follows(prev,r);if(e)return e;
  size_t n=row_size(r->roster|flags(prev,r));
  if(n>SSX3_REPLAY_MAX_BYTES-bytes)return ENOSPC;
  bytes+=n;
 }
 unsigned char *p=malloc(bytes);if(!p)return ENOMEM;
 memcpy(p,"SSX3PT01",8);put32(p+8,90);put32(p+12,(uint32_t)s->count);put32(p+16,(uint32_t)bytes);
 size_t at=HEADER;
 for(size_t i=0;i<s->count;i++){
  const struct ssx3_replay_timing_step *r=s->steps+i;
  uint32_t tag=r->roster|flags(i?r-1:NULL,r);
  put32(p+at,tag);put32(p+at+4,r->legacy_tick);at+=8;
  if(tag&NEW_EPOCH){
   put64(p+at,r->epoch);put64(p+at+8,r->step);put64(p+at+16,r->world_step);at+=24;
  }
  if(tag&(NEW_EPOCH|PAUSE)){put64(p+at,r->paused_ns);at+=8;}
  for(unsigned j=0;j<6&&(r->roster>>(3*j));j++){
   put32(p+at,r->input[j].first);put32(p+at+4,r->input[j].second);at+=8;
  }
 }
 put32(p+20,digest(p+HEADER,bytes-HEADER));*out=p;*length=bytes;return 0;
}
int ssx3_replay_timing_decode(const void *data,size_t bytes,struct ssx3_replay_timing_stream *out)
{
 if(!data||!valid(out)||out->capacity||out->pending_active||out->read_mask)return EINVAL;
 const unsigned char *p=data;
 if(bytes<HEADER||bytes>SSX3_REPLAY_MAX_BYTES||memcmp(p,"SSX3PT01",8)||get32(p+8)!=90||get32(p+16)!=bytes)return EILSEQ;
 size_t count=get32(p+12);
 if(!count||count>MAX_STEPS||count>(bytes-HEADER)/16)return EILSEQ;
 if(get32(p+20)!=digest(p+HEADER,bytes-HEADER))return EBADMSG;
 struct ssx3_replay_timing_step *rows=calloc(count,sizeof *rows);if(!rows)return ENOMEM;
 size_t at=HEADER;
 for(size_t i=0;i<count;i++){
  if(bytes-at<8)goto bad;
  uint32_t tag=get32(p+at);size_t n=row_size(tag);
  if(!n||n>bytes-at||(!i&&!(tag&NEW_EPOCH)))goto bad;
  struct ssx3_replay_timing_step *r=rows+i,*prev=i?r-1:NULL;
  r->roster=tag&(NEW_EPOCH-1);r->legacy_tick=get32(p+at+4);at+=8;
  if(tag&NEW_EPOCH){
   r->epoch=get64(p+at);r->step=get64(p+at+8);r->world_step=get64(p+at+16);at+=24;
  }else{
   r->epoch=prev->epoch;r->step=prev->step+1;r->world_step=prev->world_step+1;r->paused_ns=prev->paused_ns;
  }
  if(tag&(NEW_EPOCH|PAUSE)){r->paused_ns=get64(p+at);at+=8;}
  if(follows(prev,r)||tag!=(r->roster|flags(prev,r)))goto bad;
  for(unsigned j=0;j<6&&(r->roster>>(3*j));j++){
   r->input[j].first=get32(p+at);r->input[j].second=get32(p+at+4);at+=8;
  }
 }
 if(at!=bytes)goto bad;
 *out=(struct ssx3_replay_timing_stream){.steps=rows,.count=count,.capacity=count};return 0;
bad:
 free(rows);return EILSEQ;
}
