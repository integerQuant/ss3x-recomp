#include "replay/replay_timing.h"
#include "replay/replay_file.h"
#include "replay/player_causal_replay.h"
#include "services/process/fixed_clock.h"
#include "grid/actors/actor_timing.h"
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
{return s&&s->checkpoint_count<=SSX3_INPUT_CHECKPOINTS&&s->cursor<=s->count&&s->count<=s->capacity&&s->capacity<=MAX_STEPS&&!!s->steps==!!s->capacity;}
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
int ssx3_replay_timing_boundary(const struct ssx3_replay_timing_stream *s,uint32_t tick,enum ssx3_replay_boundary *out)
{
 if(!valid(s)||!out||!s->cursor)return EINVAL;
 if(s->pending_active||s->read_mask)return EBUSY;
 const struct ssx3_replay_timing_step *prior=s->steps+s->cursor-1;
 int e=follows(NULL,prior);if(e)return e;
 if(s->cursor==s->count){
  if(prior->legacy_tick!=tick)return ESTALE;
  *out=SSX3_REPLAY_END;return 0;
 }
 const struct ssx3_replay_timing_step *next=prior+1;
 e=follows(prior,next);if(e)return e;
 if(prior->epoch==next->epoch&&prior->roster==next->roster&&next->legacy_tick==tick){
  if(tick-prior->legacy_tick>1u)return ESTALE;
  *out=SSX3_REPLAY_MORE;return 0;
 }
 if(prior->legacy_tick!=tick)return ESTALE;
 if(next->epoch!=prior->epoch)*out=SSX3_REPLAY_EPOCH;
 else if(next->roster!=prior->roster){
  if(next->legacy_tick==tick)return EILSEQ;
  *out=SSX3_REPLAY_ROSTER;
 }else *out=next->legacy_tick==tick+1u?SSX3_REPLAY_ROW:SSX3_REPLAY_GAP;
 return 0;
}
int ssx3_replay_timing_group(const struct ssx3_replay_timing_stream *s,uint64_t epoch,uint32_t tick,
 uint64_t step,uint64_t world,uint64_t count)
{
 if(!valid(s)||!epoch)return EINVAL;
 if(s->pending_active||s->read_mask||s->cursor)return EBUSY;
 if(!count||count>s->count||count>step||count>world)return ESTALE;
 const struct ssx3_replay_timing_step *last=s->steps+s->count-1;
 if(last->epoch!=epoch||last->legacy_tick!=tick||last->step!=step||last->world_step!=world)return ESTALE;
 size_t start=s->count-(size_t)count;
 for(size_t i=start;i<s->count;i++){
  const struct ssx3_replay_timing_step *p=s->steps+i;
  if(p->epoch!=epoch||p->legacy_tick!=tick||p->roster!=last->roster||p->paused_ns!=last->paused_ns)return EILSEQ;
  int e=follows(i?p-1:NULL,p);if(e)return e;
 }
 if(start){
  const struct ssx3_replay_timing_step *prior=s->steps+start-1;
  if(prior->epoch==epoch&&prior->legacy_tick+1u!=tick)return EILSEQ;
 }
 if(s->checkpoint_count&&s->checkpoints[s->checkpoint_count-1].index>=start)return EILSEQ;
 return 0;
}
int ssx3_replay_timing_anchor(const struct ssx3_replay_timing_stream *s,size_t index,int *required)
{
 if(!valid(s)||!required||index>=s->count)return EINVAL;
 if(s->pending_active||s->read_mask)return EBUSY;
 const struct ssx3_replay_timing_step *last=s->steps+index;
 int e=follows(NULL,last);if(e)return e;
 if(index+1<s->count&&last[1].epoch==last->epoch&&last[1].legacy_tick==last->legacy_tick)return EILSEQ;
 while(index){
  const struct ssx3_replay_timing_step *prior=s->steps+index-1;
  e=follows(prior,prior+1);if(e)return e;
  if(prior->epoch!=last->epoch){*required=1;return 0;}
  if(prior->legacy_tick!=last->legacy_tick){
   if(prior->legacy_tick+1u!=last->legacy_tick)return ENOTSUP;
   *required=prior->roster!=last->roster;return 0;
  }
  if(prior->roster!=last->roster)return EILSEQ;
  --index;
 }
 *required=1;return 0;
}
int ssx3_replay_timing_transition(const struct ssx3_replay_timing_stream *s,uint32_t replay_tick,unsigned *index)
{
 if(!valid(s)||!s->cursor||!index)return EINVAL;
 enum ssx3_replay_boundary kind;
 const struct ssx3_replay_timing_step *prior=s->steps+s->cursor-1;
 int e=ssx3_replay_timing_boundary(s,prior->legacy_tick,&kind);if(e)return e;
 if(kind!=SSX3_REPLAY_ROSTER&&kind!=SSX3_REPLAY_EPOCH)return ENODATA;
 const struct ssx3_replay_timing_step *first=prior+1;
 if(kind==SSX3_REPLAY_ROSTER&&first->legacy_tick!=prior->legacy_tick+1u)return ENODATA;
 size_t end=s->cursor+1;
 while(end<s->count){
  const struct ssx3_replay_timing_step *next=s->steps+end;
  e=follows(next-1,next);if(e)return e;
  if(next->epoch!=first->epoch||next->legacy_tick!=first->legacy_tick)break;
  if(next->roster!=first->roster)return EILSEQ;
  ++end;
 }
 for(unsigned i=0;i<s->checkpoint_count;i++){
  const struct ssx3_replay_input_checkpoint *cp=s->checkpoints+i;
  if(cp->tick!=replay_tick)continue;
  if(cp->index!=end-1||!cp->bytes||!cp->size||!cp->world||!cp->world_size)return EILSEQ;
  *index=i;return 0;
 }
 return ENODATA;
}
int ssx3_replay_timing_row_time(const struct ssx3_native_fixed_clock *clock,uint64_t end,uint64_t *at)
{
 if(!clock||!at||clock->numerator!=90||clock->denominator!=1||clock->cancelled||!clock->completed)return EINVAL;
 uint64_t upper,lower;int e=ssx3_native_fixed_clock_deadline(clock,&upper);if(e)return e;
 struct ssx3_native_fixed_clock prior=*clock;--prior.completed;
 e=ssx3_native_fixed_clock_deadline(&prior,&lower);if(e)return e;
 if(lower>=upper)return EILSEQ;
 *at=end<lower?lower:end>=upper?upper-1:end;return 0;
}
static int next_clock(const struct ssx3_replay_timing_stream *s,const struct ssx3_native_fixed_clock *clock,
 struct ssx3_native_fixed_clock *next,uint64_t *deadline)
{
 if(!valid(s)||!clock||!next||!deadline||!s->cursor||clock->numerator!=90||clock->denominator!=1||
    !clock->paused||clock->cancelled)return EINVAL;
 if(s->pending_active)return EBUSY;
 if(s->cursor==s->count)return ENODATA;
 const struct ssx3_replay_timing_step *row=s->steps+s->cursor,*prior=row-1;
 if(row->epoch!=prior->epoch)return EXDEV;
 int e=follows(prior,row);if(e)return e;
 if(prior->step!=clock->completed||clock->origin_ns<prior->paused_ns)return ESTALE;
 uint64_t delta=row->paused_ns-prior->paused_ns;
 if(clock->pause_ns>UINT64_MAX-delta)return EOVERFLOW;
 *next=*clock;e=ssx3_native_fixed_clock_resume_at(next,clock->pause_ns+delta);if(e)return e;
 uint64_t due,offset;e=ssx3_native_fixed_clock_deadline(next,&due);if(e)return e;
 e=ssx3_replay_timing_cutoff(row,&offset);if(e)return e;
 if(due<offset||due-offset!=clock->origin_ns-prior->paused_ns||due<=clock->pause_ns+delta)return ESTALE;
 *deadline=due;return 0;
}
int ssx3_replay_timing_deadline(const struct ssx3_replay_timing_stream *s,const struct ssx3_native_fixed_clock *clock,uint64_t *deadline)
{
 struct ssx3_native_fixed_clock next;return next_clock(s,clock,&next,deadline);
}
int ssx3_replay_timing_finish(struct ssx3_replay_timing_stream *s,struct ssx3_native_fixed_clock *clock,uint64_t cutoff)
{
 struct ssx3_native_fixed_clock next;uint64_t due;
 int e=next_clock(s,clock,&next,&due);if(e)return e;
 if(due!=cutoff)return ESTALE;
 e=ssx3_native_fixed_clock_pause_at(&next,due);if(e)return e;
 e=ssx3_native_fixed_clock_complete(&next,1);if(e)return e;
 e=ssx3_replay_timing_advance(s);if(e)return e;
 *clock=next;return 0;
}
static void discard(struct ssx3_replay_timing_stream *s,unsigned i)
{
 free(s->checkpoints[i].bytes);free(s->checkpoints[i].world);
 --s->checkpoint_count;
 memmove(s->checkpoints+i,s->checkpoints+i+1,(s->checkpoint_count-i)*sizeof *s->checkpoints);
 s->checkpoints[s->checkpoint_count]=(struct ssx3_replay_input_checkpoint){0};
}
void ssx3_replay_timing_forget(struct ssx3_replay_timing_stream *s,uint32_t tick)
{
 if(!valid(s))return;
 for(unsigned i=0;i<s->checkpoint_count;i++)if(s->checkpoints[i].tick==tick){discard(s,i);break;}
}
static int matches(const struct ssx3_replay_timing_step *step,const struct ssx3_replay_input_checkpoint *cp,
 const struct ssx3_player_causal_replay_image *image)
{
 uint64_t cutoff;uint32_t roster=0;
 if(!cp->input_row||ssx3_replay_timing_cutoff(step,&cutoff)||cp->elapsed_ns<cutoff)return EILSEQ;
 for(unsigned i=0;i<image->roster_count;i++){
  const struct ssx3_player_causal_replay_roster *r=image->roster+i;
  roster|=((uint32_t)r->selection+1u)<<(i*3);
  if(r->count&&r->rows[r->count-1].end_ns>cp->elapsed_ns)return EILSEQ;
 }
 if(roster!=step->roster)return ESTALE;
 for(unsigned i=0;i<image->group_count;i++){
  const struct ssx3_native_decoded_replay_image *g=image->groups+i;
  if(!g->has_committed||(__uint128_t)g->committed.end_ns>(__uint128_t)g->lead_ns+cutoff)return ESTALE;
 }
 return 0;
}
static int checkpoint_order(const struct ssx3_replay_timing_stream *s,const struct ssx3_replay_input_checkpoint *cp,unsigned n)
{
 if(cp->index>=s->count)return EILSEQ;
 for(unsigned i=0;i<n;i++)if(cp->tick==s->checkpoints[i].tick)return EEXIST;
 if(n){
  const struct ssx3_replay_input_checkpoint *prev=s->checkpoints+n-1;
  if(prev->index>=cp->index)return EILSEQ;
  if(s->steps[prev->index].epoch==s->steps[cp->index].epoch&&
     (prev->elapsed_ns>cp->elapsed_ns||prev->input_row>=cp->input_row))return EILSEQ;
 }
 return 0;
}
int ssx3_replay_timing_layout(const struct ssx3_replay_timing_stream *s,uint32_t end)
{
 if(!valid(s))return EINVAL;
 if(s->pending_active||s->read_mask)return EBUSY;
 if(!s->count||!s->checkpoint_count)return ENODATA;
 if(!end||end>INT32_MAX)return EILSEQ;
 for(unsigned i=0;i<s->checkpoint_count;i++){
  const struct ssx3_replay_input_checkpoint *cp=s->checkpoints+i;
  int e=checkpoint_order(s,cp,i);if(e)return e;
  if(cp->tick>=end||!cp->bytes||!cp->size||!cp->world||!cp->world_size)return EILSEQ;
 }
 struct ssx3_replay_timing_stream view=*s;
 uint32_t tick=s->checkpoints[0].tick;
 unsigned index=0;
 for(view.cursor=s->checkpoints[0].index+1;view.cursor<=s->count;view.cursor++){
  const struct ssx3_replay_timing_step *step=s->steps+view.cursor-1;
  enum ssx3_replay_boundary boundary;
  int e=ssx3_replay_timing_boundary(&view,step->legacy_tick,&boundary);if(e)return e;
  if(index<s->checkpoint_count&&view.cursor-1==s->checkpoints[index].index){
   if(s->checkpoints[index].tick!=tick||boundary==SSX3_REPLAY_MORE)return EILSEQ;
   ++index;
  }
  if(boundary==SSX3_REPLAY_MORE){
   if(step[1].paused_ns!=step->paused_ns)return EILSEQ;
   continue;
  }
  ++tick;
  if(boundary==SSX3_REPLAY_GAP)return ENOTSUP;
  if(boundary==SSX3_REPLAY_END)return tick==end&&index==s->checkpoint_count?0:EILSEQ;
  if(tick>=end)return EILSEQ;
  if(boundary==SSX3_REPLAY_EPOCH||boundary==SSX3_REPLAY_ROSTER){
   unsigned next=0;e=ssx3_replay_timing_transition(&view,tick,&next);if(e)return e;
   if(next!=index)return EILSEQ;
  }
 }
 return EILSEQ;
}
int ssx3_replay_timing_capture(struct ssx3_replay_timing_stream *s,uint32_t tick,uint64_t elapsed,uint64_t row,
 const struct ssx3_player_causal_replay_image *image)
{return ssx3_replay_timing_capture_world(s,tick,elapsed,row,image,NULL);}
int ssx3_replay_timing_capture_world(struct ssx3_replay_timing_stream *s,uint32_t tick,uint64_t elapsed,uint64_t row,
 const struct ssx3_player_causal_replay_image *image,const struct ssx3_grid_timing_image *world)
{
 if(!valid(s)||!s->count||!image)return EINVAL;
 if(s->checkpoint_count&&!!s->checkpoints[0].world!=!!world)return ESTALE;
 if(s->pending_active||s->read_mask||s->cursor)return EBUSY;
 if(s->checkpoint_count>=SSX3_INPUT_CHECKPOINTS)return ENOSPC;
 struct ssx3_replay_input_checkpoint cp={.index=s->count-1,.tick=tick,.elapsed_ns=elapsed,.input_row=row};
 int e=checkpoint_order(s,&cp,s->checkpoint_count);if(e)return e;
 e=ssx3_player_causal_replay_validate(image);if(e)return e;
 e=matches(s->steps+cp.index,&cp,image);if(e)return e;
 e=ssx3_player_causal_replay_encode(image,&cp.bytes,&cp.size);if(e)return e;
 if(world){
  e=ssx3_grid_timing_encode(world,s->steps+cp.index,&cp.world,&cp.world_size);
  if(e){free(cp.bytes);return e;}
 }
 size_t total=cp.size+cp.world_size;
 for(unsigned i=0;i<s->checkpoint_count;i++)total+=s->checkpoints[i].size+s->checkpoints[i].world_size;
 if(total>SSX3_REPLAY_MAX_BYTES){free(cp.bytes);free(cp.world);return ENOSPC;}
 s->checkpoints[s->checkpoint_count++]=cp;return 0;
}
int ssx3_replay_timing_restore(struct ssx3_replay_timing_stream *s,uint32_t tick,uint64_t anchor,
 struct ssx3_native_fixed_clock *clock,struct ssx3_player_causal_replay_image *image,struct ssx3_causal_replay_readers *readers)
{
 return ssx3_replay_timing_restore_world(s,tick,anchor,clock,image,readers,NULL);
}
static int restore_at(struct ssx3_replay_timing_stream *s,uint32_t tick,uint64_t anchor,
 struct ssx3_native_fixed_clock *clock,struct ssx3_player_causal_replay_image *image,
 struct ssx3_causal_replay_readers *readers,struct ssx3_grid_timing_image *world,int rebase)
{
 if(!valid(s)||!clock||!image||!readers)return EINVAL;
 if(world&&(world->actors||world->bodies||world->epoch||world->count))return EBUSY;
 if(clock->active||image->version||readers->literal||s->pending_active||s->read_mask)return EBUSY;
 for(unsigned i=0;i<6;i++)if(readers->group[i])return EBUSY;
 for(unsigned i=0;i<s->checkpoint_count;i++){
  const struct ssx3_replay_input_checkpoint *cp=s->checkpoints+i;
  if(cp->tick!=tick)continue;
  if(!!world!=!!cp->world)return ENOTSUP;
  int e=checkpoint_order(s,cp,i);if(e)return e;
  const struct ssx3_replay_timing_step *step=s->steps+cp->index;
  e=ssx3_player_causal_replay_decode(cp->bytes,cp->size,image);if(e)return e;
  if(rebase){
   anchor=anchor>=cp->elapsed_ns?anchor-cp->elapsed_ns:0;
   for(unsigned j=0;j<image->group_count;j++)if(anchor<image->groups[j].lead_ns)anchor=image->groups[j].lead_ns;
  }
  struct ssx3_native_fixed_clock next={0};
  struct ssx3_grid_timing_image grid={0};
  if(cp->elapsed_ns>UINT64_MAX-anchor||step->paused_ns>UINT64_MAX-anchor)e=EOVERFLOW;
  if(!e)e=ssx3_native_fixed_clock_start(&next,anchor+step->paused_ns,90,1);
  if(!e)e=ssx3_native_fixed_clock_pause_at(&next,anchor+cp->elapsed_ns);
  if(!e)e=ssx3_native_fixed_clock_complete(&next,step->step);
  if(!e)e=matches(step,cp,image);
  if(!e&&world)e=ssx3_grid_timing_decode(cp->world,cp->world_size,step,&grid);
  if(!e)e=ssx3_player_causal_replay_restore(readers,image,anchor);
  if(e){ssx3_grid_timing_close(&grid);ssx3_player_causal_replay_image_close(image);return e;}
  if(world)*world=grid;
  *clock=next;s->cursor=cp->index+1;return 0;
 }
 return ENOENT;
}
int ssx3_replay_timing_restore_world(struct ssx3_replay_timing_stream *s,uint32_t tick,uint64_t anchor,
 struct ssx3_native_fixed_clock *clock,struct ssx3_player_causal_replay_image *image,
 struct ssx3_causal_replay_readers *readers,struct ssx3_grid_timing_image *world)
{return restore_at(s,tick,anchor,clock,image,readers,world,0);}
int ssx3_replay_timing_restore_position(struct ssx3_replay_timing_stream *s,uint32_t tick,uint64_t anchor,
 struct ssx3_native_fixed_clock *clock,struct ssx3_player_causal_replay_image *image,
 struct ssx3_causal_replay_readers *readers,struct ssx3_grid_timing_image *world)
{return restore_at(s,tick,anchor,clock,image,readers,world,1);}
int ssx3_replay_timing_truncate(struct ssx3_replay_timing_stream *s,uint64_t epoch,uint64_t step)
{
 size_t index;int e=locate(s,epoch,step,&index);if(e)return e;
 while(s->checkpoint_count&&s->checkpoints[s->checkpoint_count-1].index>index)discard(s,s->checkpoint_count-1);
 s->count=index+1;s->cursor=0;return 0;
}
int ssx3_replay_timing_trim(struct ssx3_replay_timing_stream *s,uint64_t epoch,uint64_t step)
{
 size_t index;int e=locate(s,epoch,step,&index);if(e)return e;
 if(s->cursor&&s->cursor<index)return EBUSY;
 while(s->checkpoint_count&&s->checkpoints[0].index<index)discard(s,0);
 for(unsigned i=0;i<s->checkpoint_count;i++)s->checkpoints[i].index-=index;
 s->count-=index;memmove(s->steps,s->steps+index,s->count*sizeof *s->steps);
 if(s->cursor)s->cursor-=index;
 return 0;
}
void ssx3_replay_timing_close(struct ssx3_replay_timing_stream *s)
{if(s){while(s->checkpoint_count)discard(s,s->checkpoint_count-1);free(s->steps);*s=(struct ssx3_replay_timing_stream){0};}}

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
 for(unsigned i=0;i<s->checkpoint_count;i++){
  const struct ssx3_replay_input_checkpoint *cp=s->checkpoints+i;
  int e=checkpoint_order(s,cp,i);if(e)return e;
  if(!cp->bytes||!cp->size||!!cp->world!=!!cp->world_size||!!cp->world!=!!s->checkpoints[0].world)return EILSEQ;
  size_t header=cp->world?32:28;
  if(bytes>SSX3_REPLAY_MAX_BYTES-header||cp->size>SSX3_REPLAY_MAX_BYTES-bytes-header)return ENOSPC;
  bytes+=header+cp->size;
  if(cp->world_size>SSX3_REPLAY_MAX_BYTES-bytes)return ENOSPC;
  bytes+=cp->world_size;
 }
 unsigned char *p=malloc(bytes);if(!p)return ENOMEM;
 memcpy(p,!s->checkpoint_count?"SSX3PT01":s->checkpoints[0].world?"SSX3PT03":"SSX3PT02",8);put32(p+8,90);put32(p+12,(uint32_t)s->count);put32(p+16,(uint32_t)bytes);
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
 for(unsigned i=0;i<s->checkpoint_count;i++){
  const struct ssx3_replay_input_checkpoint *cp=s->checkpoints+i;
  put32(p+at,(uint32_t)cp->index);put32(p+at+4,cp->tick);put64(p+at+8,cp->elapsed_ns);
  put64(p+at+16,cp->input_row);put32(p+at+24,(uint32_t)cp->size);at+=28;
  if(cp->world){put32(p+at,(uint32_t)cp->world_size);at+=4;}
  memcpy(p+at,cp->bytes,cp->size);at+=cp->size;
  if(cp->world){memcpy(p+at,cp->world,cp->world_size);at+=cp->world_size;}
 }
 put32(p+20,digest(p+HEADER,bytes-HEADER));*out=p;*length=bytes;return 0;
}
int ssx3_replay_timing_decode(const void *data,size_t bytes,struct ssx3_replay_timing_stream *out)
{
 if(!data||!valid(out)||out->checkpoint_count||out->capacity||out->pending_active||out->read_mask)return EINVAL;
 const unsigned char *p=data;
 if(bytes<HEADER||bytes>SSX3_REPLAY_MAX_BYTES)return EILSEQ;
 int world=!memcmp(p,"SSX3PT03",8);
 int extended=world||!memcmp(p,"SSX3PT02",8);
 if((!extended&&memcmp(p,"SSX3PT01",8))||get32(p+8)!=90||get32(p+16)!=bytes)return EILSEQ;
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
 if(extended!=(at<bytes))goto bad;
 struct ssx3_replay_timing_stream tmp={.steps=rows,.count=count,.capacity=count};
 while(at<bytes){
  if(bytes-at<(world?32u:28u)||tmp.checkpoint_count>=SSX3_INPUT_CHECKPOINTS){ssx3_replay_timing_close(&tmp);return EILSEQ;}
  struct ssx3_replay_input_checkpoint cp={.index=get32(p+at),.tick=get32(p+at+4),.elapsed_ns=get64(p+at+8),
   .input_row=get64(p+at+16),.size=get32(p+at+24)};at+=28;
  if(world){cp.world_size=get32(p+at);at+=4;}
  if(cp.size>bytes-at||cp.world_size>bytes-at-cp.size||checkpoint_order(&tmp,&cp,tmp.checkpoint_count)){ssx3_replay_timing_close(&tmp);return EILSEQ;}
  struct ssx3_player_causal_replay_image *image=calloc(1,sizeof *image);
  if(!image){ssx3_replay_timing_close(&tmp);return ENOMEM;}
  int e=ssx3_player_causal_replay_decode(p+at,cp.size,image);
  if(!e)e=matches(rows+cp.index,&cp,image);
  ssx3_player_causal_replay_image_close(image);free(image);
  if(e){ssx3_replay_timing_close(&tmp);return e;}
  cp.bytes=malloc(cp.size);if(!cp.bytes){ssx3_replay_timing_close(&tmp);return ENOMEM;}
  memcpy(cp.bytes,p+at,cp.size);at+=cp.size;
  if(world){
   struct ssx3_grid_timing_image grid={0};
   e=ssx3_grid_timing_decode(p+at,cp.world_size,rows+cp.index,&grid);
   ssx3_grid_timing_close(&grid);
   if(e){free(cp.bytes);ssx3_replay_timing_close(&tmp);return e;}
   cp.world=malloc(cp.world_size);
   if(!cp.world){free(cp.bytes);ssx3_replay_timing_close(&tmp);return ENOMEM;}
   memcpy(cp.world,p+at,cp.world_size);at+=cp.world_size;
  }
  tmp.checkpoints[tmp.checkpoint_count++]=cp;
 }
 *out=tmp;return 0;
bad:
 free(rows);return EILSEQ;
}
