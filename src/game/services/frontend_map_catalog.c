#include "media/title_data.h"
#include "frontend/mountain/map.h"
#include <errno.h>
#include <string.h>
#include <stdio.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int within(size_t n,size_t at,size_t count){return at<=n&&count<=n-at;}
static int decode_events(struct ssx3_frontend_map_event *out,const unsigned char *p,size_t count)
{
 for(size_t i=0;i<count;i++,p+=100){
  if(!memchr(p+14,0,30)||!memchr(p+44,0,35)||!memchr(p+79,0,21))return EINVAL;
  uint32_t word=u32(p);memcpy(&out[i].id,&word,4);word=u32(p+4);memcpy(&out[i].mode,&word,4);
  word=u32(p+8);memcpy(&out[i].argument,&word,4);memcpy(out[i].flag,p+12,2);
  memcpy(out[i].title,p+14,30);memcpy(out[i].help,p+44,35);memcpy(out[i].path,p+79,21);
 }
 return 0;
}
/* Decode the actual title string tables at the XBE admission boundary; the
 * resulting eight names contain no Xbox addresses or runtime lookups. */
static const unsigned char *lodge_address(const struct ssx3_title_data *tables,uint32_t address,size_t *available)
{return ssx3_title_data_field(tables,address,1,available);}
static int lodge_append(char out[100],size_t *used,const struct ssx3_title_data *tables,uint32_t address)
{
 size_t n=0;const unsigned char *part=lodge_address(tables,address,&n);if(!part)return EINVAL;const unsigned char *end=memchr(part,0,n);if(!end)return EINVAL;
 size_t length=(size_t)(end-part);if(length>99-*used)return EOVERFLOW;memcpy(out+*used,part,length);*used+=length;out[*used]=0;return 0;
}
static int lodge_trick_string(char out[100],const struct ssx3_title_data *tables,uint32_t first,uint32_t second)
{
 const uint32_t base[]={0x2efb30,0x2efb48,0x2ef970,0x2ef98c,0x2ef998,0x2ef9d4,0x2ef9ec,0x2efa00,0x2efadc,0x2efb80,0x2efb74,0x2efb80,0x2efcd4,0x2efce8,0x2efcf8,0x2efb18,0x2efd38};
 const uint32_t index[]={first&7,(first>>3)&15,(first>>7)&7,(first>>10)&3,(first>>12)&15,(first>>16)&7,(first>>19)&7,(first>>22)&63,first>>28,(second>>3)&127,(second>>10)&1,(second>>11)&127,second&7,(second>>18)&3,(second>>20)&15,(second>>24)&7,second>>27};
 size_t used=0;out[0]=0;for(unsigned i=0;i<17;i++){size_t n=0;const unsigned char *entry=lodge_address(tables,base[i]+4*index[i],&n);if(!entry||n<4)return EINVAL;
  int e=lodge_append(out,&used,tables,u32(entry));if(e)return e;}return 0;
}
static int retain_trick_fragments(struct ssx3_frontend_map_catalog *out,const struct ssx3_title_data *tables)
{
 static const uint32_t base[17]={0x2efb30,0x2efb48,0x2ef970,0x2ef98c,0x2ef998,0x2ef9d4,0x2ef9ec,0x2efa00,0x2efadc,0x2efb80,0x2efb74,0x2efb80,0x2efcd4,0x2efce8,0x2efcf8,0x2efb18,0x2efd38};
 static const uint8_t lengths[17]={8,16,8,4,16,8,8,64,16,128,2,128,8,4,16,8,32};
 memset(out->trick_fragment_offsets,0xff,sizeof out->trick_fragment_offsets);size_t used=0;
 for(unsigned i=0;i<17;i++)for(unsigned j=0;j<lengths[i];j++){
  size_t n=0;const unsigned char *entry=lodge_address(tables,base[i]+4*j,&n);if(!entry||n<4)continue;
  const unsigned char *part=lodge_address(tables,u32(entry),&n);if(!part)continue;
  const unsigned char *end=memchr(part,0,n);if(!end)continue;
  size_t length=(size_t)(end-part)+1;if(length>sizeof out->trick_fragment_pool-used)return EOVERFLOW;
  out->trick_fragment_offsets[i][j]=(uint16_t)used;memcpy(out->trick_fragment_pool+used,part,length);used+=length;
 }
 out->trick_fragment_used=(uint16_t)used;return 0;
}
int ssx3_frontend_map_format_trick(const struct ssx3_frontend_map_catalog *catalog,uint32_t first,uint32_t second,char *out,size_t capacity)
{
 if(!catalog||!out||!capacity)return EINVAL;
 const uint32_t index[17]={first&7,(first>>3)&15,(first>>7)&7,(first>>10)&3,(first>>12)&15,(first>>16)&7,(first>>19)&7,(first>>22)&63,first>>28,(second>>3)&127,(second>>10)&1,(second>>11)&127,second&7,(second>>18)&3,(second>>20)&15,(second>>24)&7,second>>27};
 size_t used=0;out[0]=0;
 for(unsigned i=0;i<17;i++){
  uint16_t offset=catalog->trick_fragment_offsets[i][index[i]];
  if(offset==UINT16_MAX||offset>=catalog->trick_fragment_used)return ENODATA;
  const char *part=catalog->trick_fragment_pool+offset;size_t remaining=catalog->trick_fragment_used-offset;
  const char *end=memchr(part,0,remaining);if(!end)return ENODATA;
  size_t length=(size_t)(end-part);if(length>=capacity-used)return EOVERFLOW;
  memcpy(out+used,part,length);used+=length;out[used]=0;
 }
 return 0;
}
static int lodge_tricks_decode(struct ssx3_frontend_map_catalog *out,const struct ssx3_title_data *tables)
{
 for(unsigned i=0;i<8;i++){size_t n=0;const unsigned char *idp=lodge_address(tables,0x2fbc58+4*i,&n);if(!idp||n<4)return EINVAL;uint32_t id=u32(idp);
  int e=lodge_trick_string(out->lodge_trick_name[i],tables,0,id<<27);if(e)return e;out->lodge_trick_detail[i][0]=0;
  for(unsigned j=0;j<24;j++){const unsigned char *entry=lodge_address(tables,0x2f0020+16*j,&n);if(!entry||n<16)return EINVAL;if(u32(entry)!=id)continue;
   uint32_t first=((((((uint32_t)entry[12]<<9)|(entry[11]&7u))<<3|(entry[10]&7u))<<4|(entry[9]&15u))<<2|(entry[8]&3u))<<10;
   uint32_t second=((((uint32_t)entry[14]&127u)<<8)|(entry[13]&127u))<<3;if(entry[14]&127u)second|=0x400;
   e=lodge_trick_string(out->lodge_trick_detail[i],tables,first,second);if(e)return e;break;}}
 return 0;
}
int ssx3_frontend_map_catalog_decode(struct ssx3_frontend_map_catalog *out,const void *xbe,size_t bytes)
{
 struct ssx3_title_data tables;
 if(!out||ssx3_title_data_open(&tables,xbe,bytes)||!tables.values.data||!tables.constants.data)return EINVAL;
 struct ssx3_frontend_map_catalog value={0};unsigned found=0;
 for(unsigned i=0;i<2;i++){
  const struct ssx3_title_block *b=i?&tables.constants:&tables.values;
  const unsigned char *p=b->data;
  uint32_t address=b->origin;
  size_t length=b->size;
  if(!i){
   if(address>0x2f0648)return EINVAL;
   size_t indexes=(size_t)(0x2f1b18-address),groups=(size_t)(0x2f069c-address);
   size_t track_sections=(size_t)(0x2f0f4c-address);
   if(!within(length,track_sections,50u*24u))return EINVAL;
   for(unsigned j=0;j<50;j++){const unsigned char *name=p+track_sections+j*24;
    if(!memchr(name,0,16))return EINVAL;memcpy(value.track_section[j],name,16);}
   size_t courses=(size_t)(0x2f0648-address),collectibles=(size_t)(0x2f2768-address);
   if(indexes<16||!within(length,indexes-16,88*36)||!within(length,courses,22*100+0x58)||!within(length,collectibles,23))return EINVAL;
   size_t competition_scores=(size_t)(0x2f3830-address),competition_events=(size_t)(0x2f3a10-address),competition_awards=(size_t)(0x2f3298-address);
   if(!within(length,competition_scores,30u*16u)||!within(length,competition_events,18u*20u)||!within(length,competition_awards,17u*20u))return EINVAL;
   for(unsigned j=0;j<240;j++){const unsigned char *v=p+competition_scores+2*j;uint16_t n=(uint16_t)v[0]|(uint16_t)((uint16_t)v[1]<<8);memcpy(&value.competition_scores[j/8][j%8],&n,2);}
   for(unsigned j=0;j<180;j++){const unsigned char *v=p+competition_events+2*j;value.competition_events[j/10][j%10]=(uint16_t)v[0]|(uint16_t)((uint16_t)v[1]<<8);}
   for(unsigned j=0;j<85;j++)value.competition_awards[j/5][j%5]=u32(p+competition_awards+4*j);
   size_t lodge_targets=(size_t)(0x2f3b7a-address);
   if(!within(length,lodge_targets,19u*4u+2u))return EINVAL;
   for(unsigned j=0;j<20;j++){const unsigned char *v=p+lodge_targets-2+4*j;value.lodge_interleaved[j]=(uint16_t)v[0]|(uint16_t)((uint16_t)v[1]<<8);uint16_t n=(uint16_t)p[lodge_targets+4*j]|(uint16_t)((uint16_t)p[lodge_targets+4*j+1]<<8);memcpy(&value.lodge_targets[j],&n,2);}
   memcpy(value.course_collectibles,p+collectibles,23);
   for(unsigned j=0;j<22;j++){
    const unsigned char *course=p+courses+j*100;
    if(!memchr(course+0x34,0,16)||!memchr(course+0x44,0,16))return EINVAL;
    memcpy(value.course_section[j],course+0x34,16);memcpy(value.course_world[j],course+0x44,16);
    uint32_t flag=u32(course+0x58);memcpy(&value.course_debug_enabled[j],&flag,4);
    flag=u32(course+0x60);memcpy(&value.course_difficulty[j],&flag,4);
   }
   for(unsigned j=0;j<23;j++){
    const unsigned char *course=p+courses+j*100;
    if(!memchr(course+4,0,32))return EINVAL;
    memcpy(value.course_name[j],course+4,32);
    /* 4FD30 returns the authored signed course identifier, which differs
     * from the selected array index used to locate this serialized row. */
    uint32_t n=u32(course);memcpy(&value.course_id[j],&n,4);
    n=u32(course+0x54);memcpy(&value.course_peak[j],&n,4);
   }
   size_t descriptors=(size_t)(0x2f1b08-address);
   if(!within(length,descriptors,88u*36u))return EINVAL;
   for(unsigned j=0;j<88;j++){
    const unsigned char *descriptor=p+descriptors+j*36u;
    value.descriptor_name[j]=u32(descriptor+4);value.descriptor_detail[j]=u32(descriptor+12);
    uint32_t identity=u32(descriptor),next=u32(descriptor+0x1c);
    uint16_t kind=(uint16_t)descriptor[0x18]|(uint16_t)((uint16_t)descriptor[0x19]<<8);
    uint16_t sound=(uint16_t)descriptor[0x22]|(uint16_t)((uint16_t)descriptor[0x23]<<8);
    memcpy(&value.descriptor_ids[j],&identity,4);memcpy(&value.descriptor_next[j],&next,4);memcpy(&value.descriptor_kind[j],&kind,2);memcpy(&value.descriptor_sound_kind[j],&sound,2);
    uint32_t index=u32(p+indexes+j*36);
    memcpy(&value.descriptor_courses[j],&index,4);
    if(index>(SIZE_MAX-groups)/100||!within(length,groups+(size_t)index*100,4))return EINVAL;
    uint32_t n=u32(p+groups+(size_t)index*100);memcpy(&value.descriptor_groups[j],&n,4);
   }
   found|=1;continue;
  }
  if(address>0x280490)return EINVAL;
  size_t first=(size_t)(0x28d5c0-address),second=(size_t)(0x28da70-address),third=(size_t)(0x28e050-address);
  size_t requirements=(size_t)(0x280978-address),thresholds=(size_t)(0x280490-address);
  if(!within(length,first,12*100)||!within(length,second,15*100)||!within(length,third,24*100)||
     !within(length,requirements,120)||!within(length,thresholds,108))return EINVAL;
  int e=decode_events(value.first,p+first,12);if(e)return e;
  e=decode_events(value.second,p+second,15);if(e)return e;
  e=decode_events(value.third,p+third,24);if(e)return e;
  memcpy(value.score_requirements,p+requirements,120);
  for(unsigned peak=0;peak<3;peak++){
   for(unsigned i=0;i<4;i++){
    uint32_t n=u32(p+thresholds+4*(peak*4+i));memcpy(&value.group_thresholds[peak][i],&n,4);
    n=u32(p+thresholds+48+4*(peak*4+i));memcpy(&value.marked_thresholds[peak][i],&n,4);
   }
   uint32_t n=u32(p+thresholds+96+4*peak);memcpy(&value.progress_thresholds[peak],&n,4);
  }
  found|=2;
 }
 if(found!=3)return EINVAL;int trick_error=retain_trick_fragments(&value,&tables);if(trick_error)return trick_error;trick_error=lodge_tricks_decode(&value,&tables);if(trick_error)return trick_error;*out=value;return 0;
}
