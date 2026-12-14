#include "scene/patches/material.h"
#include <stdlib.h>
#include <string.h>
static uint32_t read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int ssx3_patch_material_open(struct ssx3_patch_material *out,const void *bytes,size_t size)
{
 if(!out||!bytes||size<20||out->tail||out->model_references||out->published)return 0;
 const unsigned char *p=bytes;struct ssx3_patch_material m={0};
 m.binding.texture[0]=(int16_t)((uint16_t)p[0]|(uint16_t)p[1]<<8);
 m.binding.texture[1]=(int16_t)((uint16_t)p[2]|(uint16_t)p[3]<<8);
 m.word4=read32(p+4);m.word8=read32(p+8);m.binding.flags=read32(p+12);
 if(read32(p+16)!=UINT32_MAX){
  m.tail_size=size-20;
  /* A non-null zero-length tail still represents the real inline address. */
  m.tail=malloc(m.tail_size?m.tail_size:1);if(!m.tail)return 0;
  if(m.tail_size)memcpy(m.tail,p+20,m.tail_size);
  /* 1E9210: the inline source tail starts with a signed count, then
   * four-byte entries whose first word is the signed texture selector. */
  if(m.tail_size>=4){int32_t count=(int32_t)read32(m.tail);
   if(count>=0&&(size_t)count<=(m.tail_size-4)/4){m.animation_count=(size_t)count;
    if(count){m.animation_frames=malloc((size_t)count*sizeof *m.animation_frames);if(!m.animation_frames){free(m.tail);return 0;}
     for(int32_t i=0;i<count;i++){const unsigned char *q=m.tail+4+4*(size_t)i;uint16_t bits=(uint16_t)q[0]|(uint16_t)q[1]<<8;memcpy(&m.animation_frames[i],&bits,2);}}
    m.animation_valid=1;}}
 }
 *out=m;return 1;
}
int ssx3_patch_material_close(struct ssx3_patch_material *m)
{if(!m||m->model_references)return 0;free(m->animation_frames);free(m->tail);memset(m,0,sizeof *m);return 1;}
