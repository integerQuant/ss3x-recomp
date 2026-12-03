#include "native_replay_input_history.h"
#include "native_replay_owner.h"
#include <errno.h>
#include <stdlib.h>
void ssx3_replay_input_history_construct(struct ssx3_replay_input_history *h)
{h->channels[0]=h->channels[1]=NULL;}
void ssx3_replay_input_channel_reset(struct ssx3_replay_input_channel *c)
{c->count=c->cursor=c->remaining=0;}
int ssx3_replay_input_history_acquire(struct ssx3_replay_input_history *h,
 struct ssx3_replay_input_channel **out)
{
 if(!h||!out||*out)return EINVAL;
 unsigned i=0;while(i<2&&h->channels[i])++i;
 if(i==2)return 0;
 struct ssx3_replay_input_channel *c=malloc(sizeof *c);if(!c)return ENOMEM;
 c->records=malloc(4096*sizeof *c->records);
 if(!c->records){free(c);return ENOMEM;}
 ssx3_replay_input_channel_reset(c);h->channels[i]=c;*out=c;return 0;
}
void ssx3_replay_input_history_release(struct ssx3_replay_input_history *h,
 struct ssx3_replay_input_channel **slot)
{
 if(!h||!slot||!*slot)return;
 for(unsigned i=0;i<2;i++)if(h->channels[i]==*slot){
  struct ssx3_replay_input_channel *c=*slot;
  free(c->records);free(c);h->channels[i]=NULL;*slot=NULL;return;
 }
}
int ssx3_replay_input_history_close(struct ssx3_replay_input_history *h)
{if(!h)return EINVAL;return h->channels[0]||h->channels[1]?EBUSY:0;}

static int admit(const struct ssx3_replay_input_channel *c)
{return !c||!c->records||c->count<0||c->count>4096||c->cursor<0?EINVAL:0;}
static void append(struct ssx3_replay_input_channel *c,struct ssx3_native_replay *replay,
 const struct ssx3_replay_input_record *packet)
{
 if(c->count>=4096){replay->input_capacity_stop=1;replay->input_stop_delay=180;return;}
 c->records[c->count]=*packet;
 c->records[c->count].first=(packet->first&0xfffff001u)|1u;
 ++c->count;
}
int ssx3_replay_input_record(struct ssx3_replay_input_channel *c,struct ssx3_native_replay *replay,
 const struct ssx3_replay_input_record *packet)
{
 int e=admit(c);if(e)return e;if(!replay||!replay->constructed||!packet)return EINVAL;
 if(c->count>0){
  struct ssx3_replay_input_record *last=&c->records[c->count-1];
  if((last->first&0xfffff000u)==packet->first&&last->second==packet->second){
   unsigned repeats=last->first&0xfffu;
   if(repeats<0xfffu){last->first=(last->first&0xfffff000u)|(repeats+1);return 0;}
  }
 }
 append(c,replay,packet);return 0;
}
int ssx3_replay_input_read(struct ssx3_replay_input_channel *c,struct ssx3_replay_input_record *packet,int *read)
{
 int e=admit(c);if(e)return e;if(!packet||!read)return EINVAL;
 *packet=(struct ssx3_replay_input_record){0};*read=0;
 if(c->cursor>=c->count)return 0;
 if(c->remaining<=0)c->remaining=(int32_t)(c->records[c->cursor].first&0xfffu);
 *packet=c->records[c->cursor];
 if(--c->remaining<=0)++c->cursor;
 *read=1;return 0;
}
int ssx3_replay_input_seek(struct ssx3_replay_input_channel *c,uint32_t frame,int *found)
{
 int e=admit(c);if(e)return e;if(!found)return EINVAL;*found=0;
 uint32_t cumulative=0;
 for(int32_t i=0;i<c->count;i++){
  cumulative+=c->records[i].first&0xfffu;
  if(frame<cumulative){c->cursor=i;c->remaining=(int32_t)(cumulative-frame);*found=1;return 0;}
 }
 return 0;
}
int ssx3_replay_input_truncate(struct ssx3_replay_input_channel *c,uint32_t frame)
{
 int e=admit(c);if(e)return e;
 uint32_t cumulative=0;
 for(int32_t i=0;i<c->count;i++){
  cumulative+=c->records[i].first&0xfffu;
  if(frame<cumulative){
   struct ssx3_replay_input_record *r=&c->records[i];
   r->first=(r->first&0xfffff000u)|((cumulative-frame+1)&0xfffu);c->count=i+1;return 0;
  }
 }
 /* Source would access a record beyond its recorded prefix. Refuse the
  * missing input rather than invent uninitialized data or a replacement run. */
 return ERANGE;
}
