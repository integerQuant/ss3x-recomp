#include "runtime/audio/mono_linear.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_mono_linear {
 const ssx3_mono_source *source;ssx3_mono_state *state;ssx3_mono_source geometry;ssx3_mono_state fetch;
 int16_t input[32],a,b;size_t pos,len;uint64_t generation,serial,ticket,phase,consumed,fetched;
 uint32_t play;int32_t pitch;unsigned av,bv,finished,pending,faulted;
};
static int geometry(const ssx3_mono_linear*p){const ssx3_mono_source*v=p->source,*g=&p->geometry;
 return v&&p->state&&v->owner==g->owner&&v->read==g->read&&v->bytes==g->bytes&&v->format==g->format&&v->looping==g->looping&&v->loop_frame==g->loop_frame&&v->end_frame==g->end_frame&&p->state->active&&!p->state->paused&&p->state->generation==p->generation;}
ssx3_mono_linear *ssx3_mono_linear_create(const ssx3_mono_source*v,ssx3_mono_state*s){
 if(!v||!s||!v->read||!s->active||s->paused||!s->generation||s->generation==UINT64_MAX)return NULL;
 ssx3_mono_linear*p=calloc(1,sizeof*p);if(!p)return NULL;p->source=v;p->state=s;p->geometry=*v;p->generation=s->generation;p->serial=1;p->fetch=*s;p->play=s->cursor;return p;}
static int next(ssx3_mono_linear*p,int16_t*out,int*error){
 if(p->pos==p->len){ssx3_mono_source v=*p->source;v.pitch_q12=0;ssx3_mono_result r=ssx3_mono_read(&v,&p->fetch,32,p->input,32);
  if(r.status!=SSX3_MONO_OK||!r.samples){*error=r.source_error;return r.status?r.status:SSX3_MONO_SOURCE;}
  ssx3_mono_ticket t=r.ticket;r=ssx3_mono_consume(&v,&p->fetch,&t,r.samples);
  if(r.status!=SSX3_MONO_OK&&r.status!=SSX3_MONO_ENDED)return r.status;
  if(UINT64_MAX-p->fetched<r.samples)return SSX3_MONO_INVALID;
  p->fetched+=r.samples;p->pos=0;p->len=r.samples;
 }*out=p->input[p->pos++];return SSX3_MONO_OK;
}
ssx3_mono_linear_result ssx3_mono_linear_render(ssx3_mono_linear*p,float*out,size_t cap){
 ssx3_mono_linear_result r={0};if(!p||!out||!cap||cap>256||p->pending||p->faulted||!geometry(p)||p->serial==UINT64_MAX){r.status=SSX3_MONO_INVALID;return r;}
 double rate=pow(2.0,(double)p->source->pitch_q12/4096.0);if(!isfinite(rate)||rate<1.0/256.0||rate>256.0){r.status=SSX3_MONO_UNSUPPORTED;return r;}
 uint64_t step=(uint64_t)llround(rate*4294967296.0);
 while(r.samples<cap&&!p->finished){
  if(!p->av){r.status=next(p,&p->a,&r.source_error);if(r.status)break;p->av=1;}
  if(p->phase&&!p->bv){if(!p->source->looping&&p->play==p->source->end_frame)p->b=p->a;else {r.status=next(p,&p->b,&r.source_error);if(r.status)break;}p->bv=1;}
  double x=(double)p->a;if(p->phase)x+=((double)p->b-(double)p->a)*(double)p->phase/4294967296.0;
  out[r.samples++]=(float)(x/32768.0);p->phase+=step;uint64_t advance=p->phase>>32;p->phase&=UINT32_MAX;
  while(advance--){
   if(UINT64_MAX==p->consumed){r.status=SSX3_MONO_INVALID;break;}p->consumed++;
   if(p->play==p->source->end_frame&&!p->source->looping){p->finished=1;p->phase=0;break;}
   p->play=p->play==p->source->end_frame?p->source->loop_frame:p->play+1;
   if(p->bv){p->a=p->b;p->av=1;p->bv=0;}else p->av=0;
   if(advance&&!p->av){r.status=next(p,&p->a,&r.source_error);if(r.status)break;p->av=1;}
  }if(r.status)break;
 }
 if(r.status){p->faulted=1;return r;}p->ticket=p->serial++;p->pitch=p->source->pitch_q12;p->pending=1;
 r.ticket=p->ticket;r.finished=p->finished;r.play_cursor=p->play;r.fetched_cursor=p->fetch.cursor;r.consumed_frames=p->consumed;r.fetched_frames=p->fetched;r.phase_q32=p->phase;return r;
}
int ssx3_mono_linear_commit(ssx3_mono_linear*p,uint64_t t){if(!p||!p->pending||p->ticket!=t||!geometry(p)||p->pitch!=p->source->pitch_q12||p->state->generation==UINT64_MAX)return SSX3_MONO_INVALID;
 p->state->cursor=p->play;if(p->finished)p->state->active=0;p->state->generation++;p->generation=p->state->generation;p->pending=0;return SSX3_MONO_OK;}
int ssx3_mono_linear_abort(ssx3_mono_linear*p,uint64_t t){if(!p||!p->pending||p->ticket!=t)return SSX3_MONO_INVALID;p->pending=0;p->faulted=1;return SSX3_MONO_OK;}
int ssx3_mono_linear_retarget(ssx3_mono_linear*p){
 if(!p||p->pending||p->faulted||!p->source||!p->state)return SSX3_MONO_INVALID;
 const ssx3_mono_source *v=p->source,*g=&p->geometry;const ssx3_mono_state *s=p->state;
 if(!s->active||s->paused||!s->generation||s->generation==UINT64_MAX||s->generation<p->generation||s->cursor!=p->play||
    v->owner!=g->owner||v->read!=g->read||v->bytes!=g->bytes||v->format!=g->format||v->looping>1||
    v->loop_frame>v->end_frame||v->end_frame>0xffffff||s->cursor>v->end_frame)return SSX3_MONO_INVALID;
 if(v->format==SSX3_MONO_PCM16){if(!v->bytes||(v->bytes%2)||(uint64_t)v->end_frame+1>v->bytes/2)return SSX3_MONO_INVALID;}
 else if(v->format==SSX3_MONO_XBOX_ADPCM){if(!v->bytes||(v->bytes%36)||(uint64_t)v->end_frame/64>=v->bytes/36)return SSX3_MONO_INVALID;}
 else return SSX3_MONO_UNSUPPORTED;
 p->geometry=*v;p->generation=s->generation;p->fetch=*s;p->pos=p->len=0;p->av=p->bv=0;return SSX3_MONO_OK;
}
int ssx3_mono_linear_reset(ssx3_mono_linear*p){if(!p||p->pending||!p->source||!p->state||!p->state->active||p->state->paused||!p->state->generation||p->state->generation==UINT64_MAX)return SSX3_MONO_INVALID;
 p->geometry=*p->source;p->generation=p->state->generation;p->fetch=*p->state;p->play=p->state->cursor;p->pos=p->len=0;p->phase=p->consumed=p->fetched=0;p->av=p->bv=p->finished=p->faulted=0;return SSX3_MONO_OK;}
void ssx3_mono_linear_destroy(ssx3_mono_linear*p){free(p);}
