#include "replay/replay_original_file.h"
#include "replay/replay_original_codec.h"
#include "services/saves/game_save_restore.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
enum {FILE_BYTES=0x80000,PREFIX=SSX3_GAME_SAVE_STATE_BYTES,FRAME_CAPACITY=0x14000,INPUT_BYTES=0x8000};
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int header(const void *bytes,size_t size,const unsigned char **out)
{
 if(!bytes||!out||size!=FILE_BYTES)return EINVAL;const unsigned char *p=bytes,*h=p+PREFIX;
 if(u32(h)!=0xabcd0001)return ENOTSUP;
 if(u32(p+PREFIX-4)!=(uint32_t)ssx3_game_save_checksum(p,PREFIX-4))return EBADMSG;
 uint32_t sum=0xdeadbeef;for(size_t i=PREFIX;i<FILE_BYTES-8;i++){int8_t v;memcpy(&v,p+i,1);sum+=(uint32_t)(int32_t)v;}
 if(u32(p+FILE_BYTES-8)!=FILE_BYTES-PREFIX-8||u32(p+FILE_BYTES-4)!=sum)return EBADMSG;
 if(!u32(h+4)||u32(h+4)>10||u32(h+12)>1||u32(h+24)>2)return EILSEQ;*out=h;return 0;
}
int ssx3_replay_original_file_peek(const void *bytes,size_t size,struct ssx3_replay_file_header *out)
{
 if(!out)return EINVAL;const unsigned char *h;int e=header(bytes,size,&h);if(e)return e;
 out->frames=u32(h+4);uint32_t v=u32(h+24);memcpy(&out->humans,&v,4);v=u32(h+32);memcpy(out->participants,&v,4);v=u32(h+36);memcpy(out->participants+1,&v,4);return 0;
}
int ssx3_replay_original_file_close(struct ssx3_replay_original_file **slot)
{
 if(!slot)return EINVAL;struct ssx3_replay_original_file *f=*slot;if(!f)return 0;
 for(unsigned i=0;i<10;i++)if(f->frames[i].reference_borrowers)return EBUSY;
 for(unsigned i=0;i<10;i++){int e=ssx3_replay_frame_close(&f->frames[i]);if(e)return e;}
 free(f->inputs[0]);free(f->inputs[1]);free(f);*slot=NULL;return 0;
}
static int block(const unsigned char *p,size_t end,size_t *at,void *out,size_t bytes)
{
 if(*at>end||end-*at<4)return EILSEQ;uint32_t n=u32(p+*at);*at+=4;if(!n||n>end-*at)return EILSEQ;
 int e=ssx3_replay_original_unpack(p+*at,n,out,bytes);if(!e)*at+=n;return e;
}
int ssx3_replay_original_file_open(struct ssx3_replay_original_file **slot,const void *bytes,size_t size)
{
 if(!slot||*slot)return EINVAL;const unsigned char *h;int e=header(bytes,size,&h);if(e)return e;
 struct ssx3_replay_original_file *f=calloc(1,sizeof *f);if(!f)return ENOMEM;*slot=f;e=ssx3_replay_original_file_peek(bytes,size,&f->header);if(e)return e;
 f->keyframe_interval=u32(h+8);f->capacity_stop=u32(h+12);f->recording_tick=u32(h+16);f->input_tick=u32(h+20);
 const unsigned char *p=bytes;size_t at=PREFIX+40,end=FILE_BYTES-8;
 for(unsigned i=0;i<f->header.frames;i++){if(at>end||end-at<40)return EILSEQ;const unsigned char *q=p+at;at+=40;
  uint32_t n=u32(q+4);if(u32(q)!=0x11111113||u32(q+36)!=0x11111111||!n||n>FRAME_CAPACITY)return EILSEQ;
  struct ssx3_replay_frame *frame=&f->frames[i];e=ssx3_replay_frame_allocate(frame,FRAME_CAPACITY);if(e)return e;frame->encoding=SSX3_REPLAY_FRAME_ORIGINAL;
  e=block(p,end,&at,frame->payload,n);if(e)return e;frame->bytes=n;frame->read_cursor=frame->payload;frame->write_cursor=frame->payload+n;
  uint32_t v=u32(q+8);memcpy(&frame->tick,&v,4);v=u32(q+12);memcpy(&frame->sequence,&v,4);frame->flags=u32(q+16);for(unsigned j=0;j<4;j++){v=u32(q+20+4*j);memcpy(frame->offsets+j,&v,4);}if(i&&frame->tick<f->frames[i-1].tick)return EILSEQ;
 }
 for(int32_t i=0;i<f->header.humans;i++){if(at>end||end-at<8)return EILSEQ;uint32_t magic=u32(p+at),n=u32(p+at+4);at+=8;if(magic!=0x11111112||n>4096)return EILSEQ;
  unsigned char *raw=malloc(INPUT_BYTES);if(!raw)return ENOMEM;e=block(p,end,&at,raw,INPUT_BYTES);if(e){free(raw);return e;}
  f->counts[i]=n;if(n){f->inputs[i]=malloc((size_t)n*sizeof *f->inputs[i]);if(!f->inputs[i]){free(raw);return ENOMEM;}for(uint32_t j=0;j<n;j++){f->inputs[i][j].first=u32(raw+8*j);f->inputs[i][j].second=u32(raw+8*j+4);if(!(f->inputs[i][j].first&4095u)){free(raw);return EILSEQ;}}}free(raw);
 }
 for(;at<end;at++)if(p[at])return EILSEQ;return 0;
}
