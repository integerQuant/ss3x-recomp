#include "runtime/audio/pcm_ring.h"
#include <stdint.h>
#define FRAME_BYTES 12u
static int extent(const void *p,size_t n){return p&&n<=UINTPTR_MAX-(uintptr_t)p;}
static int overlaps(const void *a,size_t an,const void *b,size_t bn){
 return (uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;
}
static ssx3_pcm_ring_result result(int s){ssx3_pcm_ring_result r={0};r.status=s;return r;}
ssx3_pcm_ring_result ssx3_pcm_ring_read_frames(const ssx3_pcm_ring_source *v,
 const ssx3_pcm_ring_state *s,size_t n,void *pcm,size_t bytes){
 if(!extent(v,sizeof *v)||!extent(s,sizeof *s)||
    (uintptr_t)v%_Alignof(ssx3_pcm_ring_source)||(uintptr_t)s%_Alignof(ssx3_pcm_ring_state)||
    !n||n>SIZE_MAX/FRAME_BYTES||
    bytes<n*FRAME_BYTES||!extent(pcm,bytes)||overlaps(v,sizeof *v,s,sizeof *s)||
    overlaps(v,sizeof *v,pcm,bytes)||overlaps(s,sizeof *s,pcm,bytes)||!v->read||
    !v->capacity_frames||v->capacity_frames>0x1000000u||v->end_frame>=v->capacity_frames||
    v->loop_frame>v->end_frame||v->looping>1||s->active>1||s->paused>1||s->cursor>v->end_frame||
    !s->generation||s->generation==UINT64_MAX)
  return result(SSX3_PCM_RING_INVALID);
 if(!s->active)return result(SSX3_PCM_RING_ENDED);
 if(s->paused)return result(SSX3_PCM_RING_PAUSED);
 ssx3_pcm_ring_result r=result(SSX3_PCM_RING_OK);unsigned char *out=pcm;uint32_t cursor=s->cursor;
 r.ticket=(ssx3_pcm_ring_ticket){v,s,v->owner,v->read,s->generation,s->cursor,
                               v->capacity_frames,v->end_frame,v->loop_frame,0,v->looping};
 while(r.frames<n){
  size_t chunk=(size_t)v->end_frame-cursor+1;
  if(chunk>n-r.frames)chunk=n-r.frames;
  size_t requested=chunk*FRAME_BYTES,actual=0;
  int z=v->read(v->owner,(uint64_t)cursor*FRAME_BYTES,out+r.frames*FRAME_BYTES,requested,&actual);
  if(actual>requested){r.status=SSX3_PCM_RING_SOURCE_ERROR;r.source_error=z;break;}
  r.read_bytes+=actual;
  size_t complete=actual/FRAME_BYTES;
  r.frames+=complete;
  int terminal=complete==chunk && chunk==(size_t)v->end_frame-cursor+1;
  if(terminal&&v->looping)cursor=v->loop_frame;
  else if(!terminal)cursor+=(uint32_t)complete;
  if(z||actual!=requested){r.status=SSX3_PCM_RING_SOURCE_ERROR;r.source_error=z;break;}
  if(terminal&&!v->looping)break;
 }
 r.ticket.frames=r.frames;
 return r;
}
ssx3_pcm_ring_result ssx3_pcm_ring_consume(const ssx3_pcm_ring_source *v,
 ssx3_pcm_ring_state *s,const ssx3_pcm_ring_ticket *t,size_t n){
 if(!extent(v,sizeof *v)||!extent(s,sizeof *s)||!extent(t,sizeof *t)||
    (uintptr_t)v%_Alignof(ssx3_pcm_ring_source)||(uintptr_t)s%_Alignof(ssx3_pcm_ring_state)||
    (uintptr_t)t%_Alignof(ssx3_pcm_ring_ticket)||
    overlaps(v,sizeof *v,s,sizeof *s)||overlaps(v,sizeof *v,t,sizeof *t)||
    overlaps(s,sizeof *s,t,sizeof *t)||!n||n>t->frames||t->source!=v||t->state!=s||
    t->owner!=v->owner||t->read!=v->read||t->generation!=s->generation||
    !s->generation||s->generation==UINT64_MAX||!s->active||s->paused||s->cursor!=t->cursor||
    t->capacity_frames!=v->capacity_frames||t->end_frame!=v->end_frame||
    t->loop_frame!=v->loop_frame||t->looping!=v->looping||!v->capacity_frames||
    v->capacity_frames>0x1000000u||v->end_frame>=v->capacity_frames||
    v->loop_frame>v->end_frame||v->looping>1||s->cursor>v->end_frame||
    (!v->looping&&n>(size_t)v->end_frame-s->cursor+1))return result(SSX3_PCM_RING_INVALID);
 ssx3_pcm_ring_result r=result(SSX3_PCM_RING_OK);r.frames=n;
 size_t first=(size_t)v->end_frame-s->cursor+1;
 if(n<first)s->cursor+=(uint32_t)n;
 else if(!v->looping){s->cursor=v->end_frame;s->active=0;r.finished=1;r.status=SSX3_PCM_RING_ENDED;}
 else {size_t cycle=(size_t)v->end_frame-v->loop_frame+1;s->cursor=v->loop_frame+(uint32_t)((n-first)%cycle);}
 s->generation++;
 return r;
}
