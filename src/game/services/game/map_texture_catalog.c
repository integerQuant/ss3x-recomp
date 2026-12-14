#include "media/title_data.h"
#include "services/game/map_texture_catalog.h"
#include <errno.h>
#include <string.h>
_Static_assert(sizeof(struct ssx3_course_descriptor)==44,"course descriptor size");
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int ssx3_map_texture_catalog_decode(struct ssx3_map_texture_catalog *out,const void *data,size_t bytes)
{
 if(!out||!data)return EINVAL;
 struct ssx3_title_data t;if(ssx3_title_data_open(&t,data,bytes))return EINVAL;
 /* Four 71530/71580 names and the 22 4EBB0 records from the USA data
  * sections. These offsets identify packed input, not runtime identities. */
 const unsigned char *names=ssx3_title_data_field(&t,UINT32_C(0x2f8ef4),16,NULL);
 const unsigned char *maps=ssx3_title_data_field(&t,UINT32_C(0x2f3468),22u*44u,NULL);
 if(!names||!maps)return EINVAL;
 struct ssx3_map_texture_catalog decoded;
 for(unsigned i=0;i<4;i++){
  uint32_t name=u32(names+i*4);size_t j;
  for(j=0;j<sizeof decoded.peak[i];j++){
   if(j>UINT32_MAX-name)return EINVAL;
   const unsigned char *c=ssx3_title_data_field(&t,name+(uint32_t)j,1,NULL);if(!c)return EINVAL;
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
