#include "scene/assets/refpack.h"
#include <string.h>

static uint32_t be_number(const unsigned char *p,unsigned n)
{uint32_t v=0;while(n--)v=(v<<8)|*p++;return v;}
static enum ssx3_scene_expand_status header(const unsigned char *src,size_t size,
 size_t *allocation,size_t *tokens)
{
 if(size<2)return SSX3_SCENE_EXPAND_INVALID;
 unsigned kind=src[0]&0xfeu,width;
 if(src[1]!=0xfbu)return SSX3_SCENE_EXPAND_RAW;
 /* 17C7D0 recognizes more probe tags than 17C790 will decompress. */
 switch(kind) {
 case 0x10:case 0x18:case 0x1a:case 0x1e:case 0x30:case 0x32:case 0x34:case 0x46:width=3;break;
 case 0x90:case 0x98:case 0x9a:case 0x9e:case 0xb0:case 0xb2:case 0xb4:case 0xc6:width=4;break;
 default:return SSX3_SCENE_EXPAND_RAW;
 }
 if(size<2u+width)return SSX3_SCENE_EXPAND_INVALID;
 uint32_t first=be_number(src+2,width);int32_t signed_first;
 memcpy(&signed_first,&first,sizeof signed_first);
 if(signed_first<=0)return SSX3_SCENE_EXPAND_RAW;
 /* 17C790 declines these other recognized probe tags. Do not publish its
  * unwritten destination as a decoded asset. */
 if(kind!=0x10u && kind!=0x90u)return SSX3_SCENE_EXPAND_INVALID;
 *allocation=first;
 size_t start=2u+width;
 if(src[0]&1u) {
  if(size-start<width)return SSX3_SCENE_EXPAND_INVALID;
  start+=width;
 }
 *tokens=start;
 return SSX3_SCENE_EXPAND_OK;
}
enum ssx3_scene_expand_status ssx3_scene_refpack_allocation(const void *data,size_t size,size_t *allocation)
{
 if(!data || !allocation)return SSX3_SCENE_EXPAND_INVALID;
 size_t tokens=0;return header(data,size,allocation,&tokens);
}
static enum ssx3_scene_expand_status decode(const void *data,size_t size,
 void *destination,size_t capacity,size_t *written,int exact)
{
 if(!data || !destination || !written)return SSX3_SCENE_EXPAND_INVALID;
 const unsigned char *src=data;unsigned char *dst=destination;
 size_t allocation=0,in=0,out=0;
 enum ssx3_scene_expand_status status=header(src,size,&allocation,&in);
 if(status!=SSX3_SCENE_EXPAND_OK)return status;
 if(capacity<allocation)return SSX3_SCENE_EXPAND_INVALID;
 while(in<size) {
  unsigned c=src[in++];size_t literal=0,distance=0,match=0;
  if(c<0x80) {
   if(size-in<1)return SSX3_SCENE_EXPAND_INVALID;
   unsigned b=src[in++];literal=c&3u;distance=((c&0x60u)<<3)+b+1;match=((c>>2)&7u)+3;
  } else if(c<0xc0) {
   if(size-in<2)return SSX3_SCENE_EXPAND_INVALID;
   unsigned b=src[in++],d=src[in++];literal=b>>6;distance=((b&0x3fu)<<8)+d+1;match=(c&0x3fu)+4;
  } else if(c<0xe0) {
   if(size-in<3)return SSX3_SCENE_EXPAND_INVALID;
   unsigned b=src[in++],d=src[in++],e=src[in++];literal=c&3u;
   distance=((c&0x10u)<<12)+(b<<8)+d+1;match=((c&0x0cu)<<6)+e+5;
  } else literal=c<0xfc?((c&0x1fu)<<2)+4:c&3u;
  if(literal>size-in || literal>capacity-out)return SSX3_SCENE_EXPAND_INVALID;
  memcpy(dst+out,src+in,literal);in+=literal;out+=literal;
  if(c>=0xfc) {
   if(exact&&(in!=size||out!=allocation))return SSX3_SCENE_EXPAND_INVALID;
   *written=out;return SSX3_SCENE_EXPAND_OK;
  }
  if(match) {
   if(distance>out || match>capacity-out)return SSX3_SCENE_EXPAND_INVALID;
   for(size_t k=0;k<match;++k){dst[out]=dst[out-distance];++out;}
  }
 }
 return SSX3_SCENE_EXPAND_INVALID;
}
enum ssx3_scene_expand_status ssx3_scene_refpack_decode(const void *data,size_t size,
 void *destination,size_t capacity,size_t *written)
{return decode(data,size,destination,capacity,written,0);}
enum ssx3_scene_expand_status ssx3_scene_refpack_decode_exact(const void *data,size_t size,
 void *destination,size_t capacity,size_t *written)
{return decode(data,size,destination,capacity,written,1);}
