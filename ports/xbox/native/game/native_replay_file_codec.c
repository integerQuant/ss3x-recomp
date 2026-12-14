#include "native_replay_file_codec.h"
#include "native_scene_refpack.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static uint32_t hash(const unsigned char *p)
{return (((uint32_t)p[0]*251u+p[1])*251u+p[2])&65535u;}
int ssx3_replay_file_pack(const void *input,size_t bytes,void **output,size_t *size)
{
 if(!input||!output||!size||!bytes||bytes>INT32_MAX)return EINVAL;*output=NULL;*size=0;
 if(bytes>(SIZE_MAX-16)/2||bytes>SIZE_MAX/sizeof(int32_t))return EOVERFLOW;
 unsigned char *out=malloc(bytes*2+16);int32_t *previous=malloc(bytes*sizeof *previous),*heads=malloc(65536*sizeof *heads);
 if(!out||!previous||!heads){free(out);free(previous);free(heads);return ENOMEM;}
 for(unsigned i=0;i<65536;i++)heads[i]=-1;
 const unsigned char *src=input;size_t used=bytes>0xffffffu?6:5,at=0,anchor=0;
 out[0]=bytes>0xffffffu?0x90:0x10;out[1]=0xfb;for(size_t i=2;i<used;i++)out[i]=(unsigned char)(bytes>>((used-i-1)*8));
 while(at+2<bytes){uint32_t h=hash(src+at);int32_t candidate=heads[h];size_t length=0,distance=0;
  for(unsigned tries=0;candidate>=0&&tries<128;candidate=previous[candidate],tries++){
   size_t d=at-(size_t)candidate;if(d>131072)break;size_t n=0,limit=bytes-at;if(limit>1028)limit=1028;
   while(n<limit&&src[at+n]==src[(size_t)candidate+n])++n;
   if((n>=3&&d<=1024)||(n>=4&&d<=16384)||n>=5){if(n>length){length=n;distance=d;if(n==limit)break;}}
  }
  if(!length){previous[at]=heads[h];heads[h]=(int32_t)at;++at;continue;}
  size_t literals=at-anchor;
  while(literals>3){size_t n=literals&~(size_t)3;if(n>112)n=112;out[used++]=(unsigned char)(0xe0u+((n-4)>>2));memcpy(out+used,src+anchor,n);used+=n;anchor+=n;literals-=n;}
  size_t d=distance-1;
  if(distance<=1024&&length<=10){out[used++]=(unsigned char)(((d>>8)<<5)|((length-3)<<2)|literals);out[used++]=(unsigned char)d;}
  else if(distance<=16384&&length<=67){out[used++]=(unsigned char)(0x80u+length-4);out[used++]=(unsigned char)((literals<<6)|(d>>8));out[used++]=(unsigned char)d;}
  else {out[used++]=(unsigned char)(0xc0u|((d>>16)<<4)|(((length-5)>>8)<<2)|literals);out[used++]=(unsigned char)(d>>8);out[used++]=(unsigned char)d;out[used++]=(unsigned char)(length-5);}
  memcpy(out+used,src+anchor,literals);used+=literals;
  size_t end=at+length;while(at<end){if(at+2<bytes){h=hash(src+at);previous[at]=heads[h];heads[h]=(int32_t)at;}++at;}anchor=at;
 }
 size_t literals=bytes-anchor;
 while(literals>3){size_t n=literals&~(size_t)3;if(n>112)n=112;out[used++]=(unsigned char)(0xe0u+((n-4)>>2));memcpy(out+used,src+anchor,n);used+=n;anchor+=n;literals-=n;}
 out[used++]=(unsigned char)(0xfcu|literals);memcpy(out+used,src+anchor,literals);used+=literals;
 free(previous);free(heads);*output=out;*size=used;return 0;
}
int ssx3_replay_file_unpack(const void *input,size_t bytes,void *output,size_t expected)
{
 if(!input||!output||!expected)return EINVAL;size_t declared=0,written=0;
 if(ssx3_scene_refpack_allocation(input,bytes,&declared)!=SSX3_SCENE_EXPAND_OK||declared!=expected)return EILSEQ;
 if(ssx3_scene_refpack_decode_exact(input,bytes,output,expected,&written)!=SSX3_SCENE_EXPAND_OK||written!=expected)return EILSEQ;return 0;
}
