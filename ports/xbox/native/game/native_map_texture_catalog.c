#include "native_map_textures.h"
#include <errno.h>
#include <string.h>
_Static_assert(sizeof(struct ssx3_course_descriptor)==44,"course descriptor size");
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int within(size_t bytes,size_t offset,size_t n)
{return offset<=bytes&&n<=bytes-offset;}
/* Serialized XBE references are resolved only at this input boundary. */
static const unsigned char *span(const unsigned char *p,size_t bytes,uint32_t address,size_t n)
{
 if(!p||!within(bytes,0,0x124)||memcmp(p,"XBEH",4))return NULL;
 uint32_t base=u32(p+0x104),headers=u32(p+0x108),count=u32(p+0x11c),table=u32(p+0x120);
 if(headers>bytes||!count||count>64||table<base)return NULL;
 size_t at=(size_t)(table-base);
 if(!within(headers,at,(size_t)count*56))return NULL;
 for(uint32_t i=0;i<count;i++){
  const unsigned char *s=p+at+(size_t)i*56;
  uint32_t va=u32(s+4),raw=u32(s+12),length=u32(s+16);
  if(address<va)continue;
  size_t offset=(size_t)(address-va);
  if(within(length,offset,n)&&within(bytes,raw,length))return p+raw+offset;
 }
 return NULL;
}
int ssx3_map_texture_catalog_decode(struct ssx3_map_texture_catalog *out,const void *data,size_t bytes)
{
 if(!out||!data)return EINVAL;
 const unsigned char *p=data;
 /* Four 71530/71580 names and the 22 4EBB0 records from the USA data
  * sections. These offsets identify packed input, not runtime identities. */
 const unsigned char *names=span(p,bytes,UINT32_C(0x2f8ef4),16);
 const unsigned char *maps=span(p,bytes,UINT32_C(0x2f3468),22u*44u);
 if(!names||!maps)return EINVAL;
 struct ssx3_map_texture_catalog decoded;
 for(unsigned i=0;i<4;i++){
  uint32_t name=u32(names+i*4);size_t j;
  for(j=0;j<sizeof decoded.peak[i];j++){
   if(j>UINT32_MAX-name)return EINVAL;
   const unsigned char *c=span(p,bytes,name+(uint32_t)j,1);if(!c)return EINVAL;
   decoded.peak[i][j]=(char)*c;if(!*c)break;
  }
  if(j==sizeof decoded.peak[i])return ENAMETOOLONG;
 }
 for(unsigned i=0;i<22;i++){
  const unsigned char *row=maps+i*44;uint32_t key=u32(row);
  memcpy(&decoded.maps[i].key,&key,sizeof key);
  if(!memchr(row+4,0,sizeof decoded.maps[i].name))return EINVAL;
  memcpy(decoded.maps[i].name,row+4,sizeof decoded.maps[i].name);
  for(unsigned j=0;j<5;j++)decoded.maps[i].tail[j]=u32(row+24+j*4);
 }
 *out=decoded;return 0;
}
