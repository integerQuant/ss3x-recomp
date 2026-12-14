#include "gameplay/course/course_input_stream.h"
#include "scene/assets/huffman_pack.h"
#include "input/input_consumer.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static uint32_t le32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
void ssx3_course_input_stream_reset(struct ssx3_course_input_stream *s)
{if(s){memset(s,0,sizeof *s);s->capacity=SSX3_COURSE_INPUT_CAPACITY;}}
int ssx3_course_input_stream_decode(struct ssx3_course_input_stream *s,const void *source,size_t bytes)
{
 if(!s||!source)return EINVAL;
 size_t size=0x1c22cu,written=0;unsigned char *decoded=malloc(size);if(!decoded)return ENOMEM;
 int e=ssx3_huffman_pack_decode(source,bytes,decoded,size,&written);if(e)goto finish;
 if(written!=size||le32(decoded)!=UINT32_C(0xdbac0101)){e=EILSEQ;goto finish;}
 uint32_t capacity=le32(decoded+4),cursor=le32(decoded+8),used=le32(decoded+12);
 if(capacity!=SSX3_COURSE_INPUT_CAPACITY||used>capacity||cursor>used){e=EILSEQ;goto finish;}
 size_t at=0;int boundary=cursor==0;
 while(at<used){unsigned count=decoded[16+at];if(count>24||count+1u>used-at){e=EILSEQ;goto finish;}
  at+=count+1u;if(at==cursor)boundary=1;}
 if(!boundary){e=EILSEQ;goto finish;}
 s->capacity=capacity;s->cursor=cursor;s->used=used;
 uint32_t tick=le32(decoded+0x1c210);memcpy(&s->tick,&tick,4);
 uint32_t words[6];for(unsigned i=0;i<6;i++)words[i]=le32(decoded+0x1c214+4*i);
 memcpy(&s->random,words,sizeof words);memcpy(s->values,decoded+16,capacity);
finish:free(decoded);return e;
}
int ssx3_course_input_stream_frame(struct ssx3_course_input_stream *s,int32_t mode,
 const struct ssx3_native_game_controls *source,struct ssx3_native_game_controls *record,int *blocked)
{
 if(!blocked)return EINVAL;*blocked=0;
 if(mode!=1&&mode!=3)return 0;
 if(!s||!record||record->count<0||record->count>24||s->capacity!=SSX3_COURSE_INPUT_CAPACITY||s->used>s->capacity||s->cursor>s->capacity)return EINVAL;
 float values[24];unsigned count;
 if(mode==1){
  if(s->cursor>=s->used){*blocked=1;return 0;}
  count=s->values[s->cursor];if(count>24||count+1u>s->used-s->cursor)return EILSEQ;
  for(unsigned i=0;i<count;i++)values[i]=ssx3_native_original_div_f32((float)s->values[s->cursor+1+i],255.0f);
 }else{
  if(s->cursor>=s->capacity-24){*blocked=1;return 0;}
  if(!source||source->count<0||source->count>24)return EINVAL;
  count=(unsigned)source->count;if(count+1u>s->capacity-s->cursor||count+1u>s->capacity-s->used)return EOVERFLOW;
  s->values[s->cursor]=(unsigned char)count;
  for(unsigned i=0;i<count;i++){
   unsigned char byte=(unsigned char)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(source->controls[i].value,255.0f));
   s->values[s->cursor+1+i]=byte;values[i]=ssx3_native_original_div_f32((float)byte,255.0f);
  }
 }
 int e=ssx3_native_game_controls_update(record,values,count);if(e)return e;
 s->cursor+=count+1u;if(mode==3)s->used+=count+1u;return 0;
}
