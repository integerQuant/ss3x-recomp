#include "runtime/audio/mono_voice.h"
#include "runtime/audio/decode.h"
#include <stdint.h>
static ssx3_mono_result result(int status){ssx3_mono_result r={0};r.status=status;return r;}
static int extent(const void *p,size_t n,size_t align){return p&&(uintptr_t)p%align==0&&n<=UINTPTR_MAX-(uintptr_t)p;}
static int overlap(const void *a,size_t an,const void *b,size_t bn){return (uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
static int valid(const ssx3_mono_source *v,const ssx3_mono_state *s){
 if(!v->read||!v->bytes||v->looping>1||v->loop_frame>v->end_frame||v->end_frame>0xffffff||
    s->active>1||s->paused>1||s->cursor>v->end_frame||!s->generation||s->generation==UINT64_MAX)return 0;
 if(v->format==SSX3_MONO_PCM16)return !(v->bytes%2)&&((uint64_t)v->end_frame+1<=v->bytes/2);
 if(v->format==SSX3_MONO_XBOX_ADPCM)return !(v->bytes%36)&&((uint64_t)v->end_frame/64<v->bytes/36);
 return 0;
}
ssx3_mono_result ssx3_mono_read(const ssx3_mono_source *v,const ssx3_mono_state *s,size_t n,int16_t *out,size_t cap){
 if(!extent(v,sizeof *v,_Alignof(ssx3_mono_source))||!extent(s,sizeof *s,_Alignof(ssx3_mono_state))||
    !n||cap<n||n>SIZE_MAX/36||cap>SIZE_MAX/sizeof *out||!extent(out,cap*sizeof *out,_Alignof(int16_t))||
    overlap(v,sizeof *v,s,sizeof *s)||overlap(v,sizeof *v,out,cap*sizeof *out)||overlap(s,sizeof *s,out,cap*sizeof *out))return result(SSX3_MONO_INVALID);
 if(v->format!=SSX3_MONO_PCM16&&v->format!=SSX3_MONO_XBOX_ADPCM)return result(SSX3_MONO_UNSUPPORTED);
 if(!valid(v,s))return result(SSX3_MONO_INVALID);
 if(v->pitch_q12)return result(SSX3_MONO_UNSUPPORTED);
 if(!s->active)return result(SSX3_MONO_ENDED);
 if(s->paused)return result(SSX3_MONO_PAUSED);
 ssx3_mono_result r=result(SSX3_MONO_OK);
 r.ticket=(ssx3_mono_ticket){v,s,v->owner,v->read,s->generation,v->bytes,s->cursor,v->end_frame,v->loop_frame,v->pitch_q12,0,v->format,v->looping};
 uint32_t at=s->cursor,cached=UINT32_MAX;int16_t decoded[65];int deferred_error=0;
 while(r.samples<n){
  int16_t sample=0;
  if(v->format==SSX3_MONO_PCM16){
   uint8_t b[128];size_t available=(size_t)v->end_frame-at+1;
   size_t chunk=n-r.samples;if(chunk>available)chunk=available;if(chunk>64)chunk=64;
   size_t requested=chunk*2,actual=0;int z=v->read(v->owner,(uint64_t)at*2,b,requested,&actual);
   if(actual>requested){r.status=SSX3_MONO_SOURCE;r.source_error=z;break;}
   r.read_bytes+=actual;size_t complete=actual/2;
   for(size_t i=0;i<complete;i++){
    uint32_t q=(uint32_t)b[2*i]|((uint32_t)b[2*i+1]<<8);
    out[r.samples++]=(int16_t)(q<0x8000?(int32_t)q:(int32_t)q-0x10000);
   }
   int terminal=complete==chunk&&chunk==available;
   if(terminal&&v->looping)at=v->loop_frame;else if(!terminal)at+=(uint32_t)complete;
   if(z||actual!=requested){r.status=SSX3_MONO_SOURCE;r.source_error=z;break;}
   if(terminal&&!v->looping)break;
   continue;
  }else{
   uint32_t block=at/64;
   if(block!=cached){
    uint8_t b[36];size_t actual=0;int z=v->read(v->owner,(uint64_t)block*36,b,36,&actual);
    if(actual>36){r.status=SSX3_MONO_SOURCE;r.source_error=z;break;}
    r.read_bytes+=actual;if(actual<36){r.status=SSX3_MONO_SOURCE;r.source_error=z;break;}
    if(ssx3_decode_xbox_adpcm(1,b,36,decoded,sizeof decoded)!=SSX3_DECODE_OK){r.status=SSX3_MONO_DECODE;break;}
    cached=block;deferred_error=z;
   }
   sample=decoded[at%64];
  }
  out[r.samples++]=sample;
  int terminal=at==v->end_frame;
  if(terminal&&v->looping)at=v->loop_frame;else if(!terminal)at++;
  if(deferred_error){r.status=SSX3_MONO_SOURCE;r.source_error=deferred_error;break;}
  if(terminal&&!v->looping)break;
 }
 r.ticket.samples=r.samples;return r;
}
ssx3_mono_result ssx3_mono_consume(const ssx3_mono_source *v,ssx3_mono_state *s,const ssx3_mono_ticket *t,size_t n){
 if(!extent(v,sizeof *v,_Alignof(ssx3_mono_source))||!extent(s,sizeof *s,_Alignof(ssx3_mono_state))||!extent(t,sizeof *t,_Alignof(ssx3_mono_ticket))||
    overlap(v,sizeof *v,s,sizeof *s)||overlap(v,sizeof *v,t,sizeof *t)||overlap(s,sizeof *s,t,sizeof *t)||!valid(v,s)||!n||n>t->samples||
    t->source!=v||t->state!=s||t->owner!=v->owner||t->read!=v->read||t->generation!=s->generation||t->cursor!=s->cursor||
    t->bytes!=v->bytes||t->end_frame!=v->end_frame||t->loop_frame!=v->loop_frame||t->pitch_q12!=v->pitch_q12||
    t->format!=v->format||t->looping!=v->looping||v->pitch_q12||!s->active||s->paused||
    (!v->looping&&n>(size_t)v->end_frame-s->cursor+1))return result(SSX3_MONO_INVALID);
 ssx3_mono_result r=result(SSX3_MONO_OK);r.samples=n;size_t first=(size_t)v->end_frame-s->cursor+1;
 if(n<first)s->cursor+=(uint32_t)n;
 else if(!v->looping){s->cursor=v->end_frame;s->active=0;r.finished=1;r.status=SSX3_MONO_ENDED;}
 else {size_t cycle=(size_t)v->end_frame-v->loop_frame+1;s->cursor=v->loop_frame+(uint32_t)((n-first)%cycle);}
 s->generation++;return r;
}
