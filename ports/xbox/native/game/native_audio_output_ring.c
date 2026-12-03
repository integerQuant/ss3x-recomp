#include "native_audio_output_ring.h"
#include "native_audio_buffers.h"
#include "native_audio_engine.h"
#include "native_music_voice.h"
#include <errno.h>
#include <stdlib.h>
#include <stdint.h>

/* 191E00/1920A0: 48 kHz, six S16 lanes, 50 ms ring, 20 ms lead. */
enum { RING_FRAMES=2400, LEAD_FRAMES=960, BLOCK_FRAMES=512, LANES=6 };
struct ssx3_audio_output_ring {
 struct ssx3_native_audio_voice *voice;
 struct ssx3_audio_buffer *buffer;
 struct ssx3_audio_channel_actor *actor;
 uint32_t write_frame,target,remaining;
 int updating,rendered;
 size_t block_frames;
 float buses[LANES][BLOCK_FRAMES];
 int16_t pcm[LANES*BLOCK_FRAMES];
};
int ssx3_audio_output_ring_open(struct ssx3_audio_output_ring **out,
 struct ssx3_native_audio_engine *engine,struct ssx3_audio_buffers *buffers,
 struct ssx3_audio_channel_actor *actor)
{
 if(!out||*out||!engine||!buffers||!actor)return EINVAL;
 struct ssx3_audio_output_ring *r=calloc(1,sizeof *r);if(!r)return ENOMEM;
 r->actor=actor;*out=r;
 int e=ssx3_audio_buffer_create(buffers,RING_FRAMES*LANES*sizeof(int16_t),&r->buffer);if(e)return e;
 /* Source 191FA3 clears the actual backing before playback starts. */
 for(unsigned offset=0;offset<RING_FRAMES;offset+=BLOCK_FRAMES){
  size_t n=RING_FRAMES-offset;if(n>BLOCK_FRAMES)n=BLOCK_FRAMES;
  e=ssx3_audio_buffer_write(r->buffer,offset*LANES*sizeof(int16_t),r->pcm,n*LANES*sizeof(int16_t));if(e)return e;
 }
 ssx3_native_audio_format format={SSX3_NATIVE_AUDIO_PCM16,LANES,16,LANES*sizeof(int16_t),48000,1};
 e=ssx3_native_audio_voice_create(engine,&format,&r->voice);if(e)return e;
 ssx3_native_audio_source source={r->buffer,0,RING_FRAMES*LANES*sizeof(int16_t)};
 e=ssx3_native_audio_voice_bind(r->voice,source);if(e)return e;
 e=ssx3_native_audio_voice_volume(r->voice,0,0);if(e)return e;
 ssx3_native_audio_mixbin routes[LANES];
 for(unsigned i=0;i<LANES;i++)routes[i]=(ssx3_native_audio_mixbin){i,0};
 e=ssx3_native_audio_voice_routes(r->voice,routes,LANES);if(e)return e;
 return ssx3_native_audio_voice_play(r->voice,(ssx3_native_audio_play_options){true,false});
}
int ssx3_audio_output_ring_update(struct ssx3_audio_output_ring *r,uint32_t cursor)
{
 if(!r||!r->voice||!r->buffer||cursor>=RING_FRAMES*12)return EINVAL;
 if(!r->updating){
  uint32_t position=(cursor/12)&0x00fffff0u;
  uint32_t target=(position+LEAD_FRAMES)&0x000ffff0u;
  if(target>=RING_FRAMES)target-=RING_FRAMES;
  r->target=target;
  r->remaining=target>=r->write_frame?target-r->write_frame:RING_FRAMES-r->write_frame+target;
  r->updating=1;
 }
 while(r->remaining){
  if(!r->rendered){
   size_t n=r->remaining,span=RING_FRAMES-r->write_frame;
   if(n>span)n=span;
   if(n>BLOCK_FRAMES)n=BLOCK_FRAMES;
   float *buses[LANES];for(unsigned i=0;i<LANES;i++)buses[i]=r->buses[i];
   r->block_frames=n;
   int e=ssx3_native_audio_actor_render(r->actor,buses,LANES,n,r->pcm,n*LANES);
   if(e)return e;
   r->rendered=1;
  }
  int e=ssx3_audio_buffer_write(r->buffer,r->write_frame*LANES*sizeof(int16_t),r->pcm,r->block_frames*LANES*sizeof(int16_t));
  if(e)return e;
  r->write_frame=(r->write_frame+(uint32_t)r->block_frames)%RING_FRAMES;
  r->remaining-=(uint32_t)r->block_frames;r->rendered=0;
 }
 r->write_frame=r->target;r->updating=0;return 0;
}
struct ssx3_native_audio_voice *ssx3_audio_output_ring_voice(struct ssx3_audio_output_ring *r)
{return r?r->voice:NULL;}
int ssx3_audio_output_ring_close(struct ssx3_audio_output_ring **owner)
{
 if(!owner||!*owner)return EINVAL;
 struct ssx3_audio_output_ring *r=*owner;
 /* An incomplete render retains its actor buffers and cannot be abandoned. */
 if(r->updating)return EBUSY;
 if(r->voice){int e=ssx3_native_audio_voice_stop(r->voice);if(e)return e;
  e=ssx3_native_audio_voice_release(&r->voice);if(e)return e;}
 if(r->buffer){int e=ssx3_audio_buffer_close(&r->buffer);if(e)return e;}
 free(r);*owner=NULL;return 0;
}
