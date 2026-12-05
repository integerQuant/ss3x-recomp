#include "native_frontend_map.h"
#include "native_game_services.h"
#include "native_game_mode.h"
#include "native_rider_award_world.h"
#include "native_game_configuration.h"
#include <stdio.h>
#include "native_character_process.h"
#include "native_map_textures.h"
#include "native_ui_sprite.h"
#include "native_ui_screen.h"
#include "native_ui_context.h"
#include "native_ui_graph.h"
#include "native_fe_ui_context.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <string.h>

int32_t ssx3_frontend_map_event_type(int32_t course)
{
 static const int8_t types[17]={0,0,0,0,0,1,1,1,3,3,3,2,2,2,12,12,12};
 return course>=0&&course<17?types[course]:12;
}
/* C48F0 publishes into the real title-owned buffer. Languages outside the
 * four authored cases leave the preceding buffer untouched. */
int ssx3_frontend_map_format_time(struct ssx3_game_mode_process *mode,
 const struct ssx3_game_configuration *config,int32_t seconds,const char **out)
{
 if(!mode||!config||!out)return EINVAL;
 unsigned language=(config->current.flags>>22)&7u;
 if(language<4){
  int32_t whole=seconds/60,remainder=seconds%60;
  float minutes=ssx3_native_original_i32_f32(whole);
  float rest=ssx3_native_original_i32_f32(remainder);
  int n=snprintf(mode->map_time_text,sizeof mode->map_time_text,
   (language==0||language==2)?"%02.0f:%02.0f":"%02.0f\'%02.0f\"",(double)minutes,(double)rest);
  if(n<0||(size_t)n>=sizeof mode->map_time_text)return EOVERFLOW;
 }
 *out=mode->map_time_text;return 0;
}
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
static const unsigned char *lodge_address(const unsigned char *p,size_t bytes,uint32_t table,uint32_t count,uint32_t address,size_t *available)
{
 for(uint32_t i=0;i<count;i++){const unsigned char *s=p+table+(size_t)i*56;uint32_t va=u32(s+4),raw=u32(s+12),length=u32(s+16);
  if(address>=va&&(uint64_t)address-va<length){size_t delta=(size_t)(address-va);if(!within(bytes,raw,length))return NULL;*available=length-delta;return p+raw+delta;}}
 return NULL;
}
static int lodge_append(char out[100],size_t *used,const unsigned char *p,size_t bytes,uint32_t table,uint32_t count,uint32_t address)
{
 size_t n=0;const unsigned char *part=lodge_address(p,bytes,table,count,address,&n);if(!part)return EINVAL;const unsigned char *end=memchr(part,0,n);if(!end)return EINVAL;
 size_t length=(size_t)(end-part);if(length>99-*used)return EOVERFLOW;memcpy(out+*used,part,length);*used+=length;out[*used]=0;return 0;
}
static int lodge_trick_string(char out[100],const unsigned char *p,size_t bytes,uint32_t table,uint32_t count,uint32_t first,uint32_t second)
{
 const uint32_t base[]={0x2efb30,0x2efb48,0x2ef970,0x2ef98c,0x2ef998,0x2ef9d4,0x2ef9ec,0x2efa00,0x2efadc,0x2efb80,0x2efb74,0x2efb80,0x2efcd4,0x2efce8,0x2efcf8,0x2efb18,0x2efd38};
 const uint32_t index[]={first&7,(first>>3)&15,(first>>7)&7,(first>>10)&3,(first>>12)&15,(first>>16)&7,(first>>19)&7,(first>>22)&63,first>>28,(second>>3)&127,(second>>10)&1,(second>>11)&127,second&7,(second>>18)&3,(second>>20)&15,(second>>24)&7,second>>27};
 size_t used=0;out[0]=0;for(unsigned i=0;i<17;i++){size_t n=0;const unsigned char *entry=lodge_address(p,bytes,table,count,base[i]+4*index[i],&n);if(!entry||n<4)return EINVAL;
  int e=lodge_append(out,&used,p,bytes,table,count,u32(entry));if(e)return e;}return 0;
}
static int retain_trick_fragments(struct ssx3_frontend_map_catalog *out,const unsigned char *p,size_t bytes,uint32_t table,uint32_t count)
{
 static const uint32_t base[17]={0x2efb30,0x2efb48,0x2ef970,0x2ef98c,0x2ef998,0x2ef9d4,0x2ef9ec,0x2efa00,0x2efadc,0x2efb80,0x2efb74,0x2efb80,0x2efcd4,0x2efce8,0x2efcf8,0x2efb18,0x2efd38};
 static const uint8_t lengths[17]={8,16,8,4,16,8,8,64,16,128,2,128,8,4,16,8,32};
 memset(out->trick_fragment_offsets,0xff,sizeof out->trick_fragment_offsets);size_t used=0;
 for(unsigned i=0;i<17;i++)for(unsigned j=0;j<lengths[i];j++){
  size_t n=0;const unsigned char *entry=lodge_address(p,bytes,table,count,base[i]+4*j,&n);if(!entry||n<4)continue;
  const unsigned char *part=lodge_address(p,bytes,table,count,u32(entry),&n);if(!part)continue;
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
static int lodge_tricks_decode(struct ssx3_frontend_map_catalog *out,const unsigned char *p,size_t bytes,uint32_t table,uint32_t count)
{
 for(unsigned i=0;i<8;i++){size_t n=0;const unsigned char *idp=lodge_address(p,bytes,table,count,0x2fbc58+4*i,&n);if(!idp||n<4)return EINVAL;uint32_t id=u32(idp);
  int e=lodge_trick_string(out->lodge_trick_name[i],p,bytes,table,count,0,id<<27);if(e)return e;out->lodge_trick_detail[i][0]=0;
  for(unsigned j=0;j<24;j++){const unsigned char *entry=lodge_address(p,bytes,table,count,0x2f0020+16*j,&n);if(!entry||n<16)return EINVAL;if(u32(entry)!=id)continue;
   uint32_t first=((((((uint32_t)entry[12]<<9)|(entry[11]&7u))<<3|(entry[10]&7u))<<4|(entry[9]&15u))<<2|(entry[8]&3u))<<10;
   uint32_t second=((((uint32_t)entry[14]&127u)<<8)|(entry[13]&127u))<<3;if(entry[14]&127u)second|=0x400;
   e=lodge_trick_string(out->lodge_trick_detail[i],p,bytes,table,count,first,second);if(e)return e;break;}}
 return 0;
}
int ssx3_frontend_map_catalog_decode(struct ssx3_frontend_map_catalog *out,const void *xbe,size_t bytes)
{
 const unsigned char *p=xbe;if(!out||!p||!within(bytes,0,0x124)||memcmp(p,"XBEH",4))return EINVAL;
 uint32_t base=u32(p+0x104),headers=u32(p+0x108),count=u32(p+0x11c),table=u32(p+0x120);
 if(headers>bytes||!count||count>64||table<base||!within(headers,table-base,(size_t)count*56))return EINVAL;
 struct ssx3_frontend_map_catalog value={0};unsigned found=0;
 for(uint32_t i=0;i<count;i++){
  const unsigned char *s=p+(table-base)+(size_t)i*56;uint32_t name=u32(s+20);
  if(name<base||!within(headers,name-base,7))return EINVAL;
  uint32_t address=u32(s+4);size_t raw=u32(s+12),length=u32(s+16);
  if(!memcmp(p+name-base,".data",6)){
   if(address>0x2f0648||!within(bytes,raw,length))return EINVAL;
   size_t indexes=(size_t)(0x2f1b18-address),groups=(size_t)(0x2f069c-address);
   size_t track_sections=(size_t)(0x2f0f4c-address);
   if(!within(length,track_sections,50u*24u))return EINVAL;
   for(unsigned j=0;j<50;j++){const unsigned char *name=p+raw+track_sections+j*24;
    if(!memchr(name,0,16))return EINVAL;memcpy(value.track_section[j],name,16);}
   size_t courses=(size_t)(0x2f0648-address),collectibles=(size_t)(0x2f2768-address);
   if(indexes<16||!within(length,indexes-16,88*36)||!within(length,courses,22*100+0x58)||!within(length,collectibles,23))return EINVAL;
   size_t competition_scores=(size_t)(0x2f3830-address),competition_events=(size_t)(0x2f3a10-address),competition_awards=(size_t)(0x2f3298-address);
   if(!within(length,competition_scores,30u*16u)||!within(length,competition_events,18u*20u)||!within(length,competition_awards,17u*20u))return EINVAL;
   for(unsigned j=0;j<240;j++){const unsigned char *v=p+raw+competition_scores+2*j;uint16_t n=(uint16_t)v[0]|(uint16_t)((uint16_t)v[1]<<8);memcpy(&value.competition_scores[j/8][j%8],&n,2);}
   for(unsigned j=0;j<180;j++){const unsigned char *v=p+raw+competition_events+2*j;value.competition_events[j/10][j%10]=(uint16_t)v[0]|(uint16_t)((uint16_t)v[1]<<8);}
   for(unsigned j=0;j<85;j++)value.competition_awards[j/5][j%5]=u32(p+raw+competition_awards+4*j);
   size_t lodge_targets=(size_t)(0x2f3b7a-address);
   if(!within(length,lodge_targets,19u*4u+2u))return EINVAL;
   for(unsigned j=0;j<20;j++){const unsigned char *v=p+raw+lodge_targets-2+4*j;value.lodge_interleaved[j]=(uint16_t)v[0]|(uint16_t)((uint16_t)v[1]<<8);uint16_t n=(uint16_t)p[raw+lodge_targets+4*j]|(uint16_t)((uint16_t)p[raw+lodge_targets+4*j+1]<<8);memcpy(&value.lodge_targets[j],&n,2);}
   memcpy(value.course_collectibles,p+raw+collectibles,23);
   for(unsigned j=0;j<22;j++){
    const unsigned char *course=p+raw+courses+j*100;
    if(!memchr(course+0x34,0,16)||!memchr(course+0x44,0,16))return EINVAL;
    memcpy(value.course_section[j],course+0x34,16);memcpy(value.course_world[j],course+0x44,16);
    uint32_t flag=u32(course+0x58);memcpy(&value.course_debug_enabled[j],&flag,4);
    flag=u32(course+0x60);memcpy(&value.course_difficulty[j],&flag,4);
   }
   for(unsigned j=0;j<23;j++){
    const unsigned char *course=p+raw+courses+j*100;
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
    const unsigned char *descriptor=p+raw+descriptors+j*36u;
    value.descriptor_name[j]=u32(descriptor+4);value.descriptor_detail[j]=u32(descriptor+12);
    uint32_t identity=u32(descriptor),next=u32(descriptor+0x1c);
    uint16_t kind=(uint16_t)descriptor[0x18]|(uint16_t)((uint16_t)descriptor[0x19]<<8);
    uint16_t sound=(uint16_t)descriptor[0x22]|(uint16_t)((uint16_t)descriptor[0x23]<<8);
    memcpy(&value.descriptor_ids[j],&identity,4);memcpy(&value.descriptor_next[j],&next,4);memcpy(&value.descriptor_kind[j],&kind,2);memcpy(&value.descriptor_sound_kind[j],&sound,2);
    uint32_t index=u32(p+raw+indexes+j*36);
    memcpy(&value.descriptor_courses[j],&index,4);
    if(index>(SIZE_MAX-groups)/100||!within(length,groups+(size_t)index*100,4))return EINVAL;
    uint32_t n=u32(p+raw+groups+(size_t)index*100);memcpy(&value.descriptor_groups[j],&n,4);
   }
   found|=1;continue;
  }
  if(memcmp(p+name-base,".rdata",7))continue;
  if(address>0x280490||!within(bytes,raw,length))return EINVAL;
  size_t first=(size_t)(0x28d5c0-address),second=(size_t)(0x28da70-address),third=(size_t)(0x28e050-address);
  size_t requirements=(size_t)(0x280978-address),thresholds=(size_t)(0x280490-address);
  if(!within(length,first,12*100)||!within(length,second,15*100)||!within(length,third,24*100)||
     !within(length,requirements,120)||!within(length,thresholds,108))return EINVAL;
  int e=decode_events(value.first,p+raw+first,12);if(e)return e;
  e=decode_events(value.second,p+raw+second,15);if(e)return e;
  e=decode_events(value.third,p+raw+third,24);if(e)return e;
  memcpy(value.score_requirements,p+raw+requirements,120);
  for(unsigned peak=0;peak<3;peak++){
   for(unsigned i=0;i<4;i++){
    uint32_t n=u32(p+raw+thresholds+4*(peak*4+i));memcpy(&value.group_thresholds[peak][i],&n,4);
    n=u32(p+raw+thresholds+48+4*(peak*4+i));memcpy(&value.marked_thresholds[peak][i],&n,4);
   }
   uint32_t n=u32(p+raw+thresholds+96+4*peak);memcpy(&value.progress_thresholds[peak],&n,4);
  }
  found|=2;
 }
 if(found!=3)return EINVAL;int trick_error=retain_trick_fragments(&value,p,bytes,table-base,count);if(trick_error)return trick_error;trick_error=lodge_tricks_decode(&value,p,bytes,table-base,count);if(trick_error)return trick_error;*out=value;return 0;
}
const struct ssx3_frontend_map_event *ssx3_frontend_map_catalog_event(
 const struct ssx3_frontend_map_catalog *catalog,int32_t peak,unsigned row)
{
 if(!catalog)return NULL;
 /* B5E00 defaults an out-of-domain peak to the first authored descriptor. */
 switch(peak){
 case 0:return row<12?&catalog->first[row]:NULL;
 case 1:return row<15?&catalog->second[row]:NULL;
 case 2:return row<24?&catalog->third[row]:NULL;
 default:return &catalog->first[0];
 }
}
int ssx3_frontend_map_image_open(struct ssx3_frontend_map_image *image,struct ssx3_map_textures *textures)
{
 if(!image||!textures)return EINVAL;if(image->owned)return EBUSY;int32_t slot=-1;
 int e=ssx3_map_texture_reserve(textures,image,&slot);if(e)return e;
 *image=(struct ssx3_frontend_map_image){.slot=slot,.owned=1};return 0;
}
int ssx3_frontend_map_image_select(struct ssx3_frontend_map_image *image,struct ssx3_map_textures *textures,int32_t stage,int32_t peak)
{
 if(!image||!textures||!image->owned||image->slot<0||image->slot>=5)return EINVAL;
 int32_t desired;if(stage==0)desired=1;else if(stage>0&&stage<3){
  if(peak<0||peak>=3)return EINVAL;desired=peak+2;
 }else return 0;
 if(image->phase&&image->pending!=desired)return EBUSY;
 if(!image->phase){if(image->displayed==desired)return 0;image->pending=desired;image->phase=1;}
 if(image->phase==1){int e=ssx3_map_texture_release_owned(textures,image,(unsigned)image->slot);if(e)return e;image->phase=2;}
 int e=desired==1?ssx3_map_texture_queue_mountain_owned(textures,image,(unsigned)image->slot,1):
  ssx3_map_texture_queue_peak_owned(textures,image,(unsigned)(desired-2),(unsigned)image->slot,1);
 if(e)return e;image->displayed=desired;image->pending=0;image->phase=0;image->ready=0;return 0;
}
int ssx3_frontend_map_image_close(struct ssx3_frontend_map_image *image,struct ssx3_map_textures *textures)
{
 if(!image||!textures||!image->owned||image->slot<0||image->slot>=5)return EINVAL;
 int e=ssx3_map_texture_release_owned(textures,image,(unsigned)image->slot);if(e)return e;
 e=ssx3_map_texture_unreserve(textures,image,(unsigned)image->slot);if(e)return e;
 *image=(struct ssx3_frontend_map_image){.slot=-1};return 0;
}
static void map_visibility(struct ssx3_ui_screen *screen,const char *name,int visible)
{struct ssx3_ui_object *o=ssx3_ui_context_find(screen->context,ssx3_ui_name_id(name));if(o)ssx3_ui_object_set_visible(o,visible);}
int ssx3_frontend_map_image_update(struct ssx3_frontend_map_image *image,struct ssx3_map_textures *textures,
 struct ssx3_ui_screen *screen,struct ssx3_ui_sprite *sprite,int32_t stage,int32_t context_kind,
 int32_t selected_peak,int map_tab,int closing)
{
 if(!image||!textures||!screen||!sprite||!image->owned||image->slot<0||image->slot>=5)return EINVAL;
 if(image->ready){
  if(ssx3_native_original_compare_f32(image->opacity,1.0f)==SSX3_NUM_LESS)
   image->opacity=ssx3_native_original_add_f32(image->opacity,0.1f);
  sprite->object.color[0]=image->opacity;ssx3_ui_object_set_visible(&sprite->object,1);
 }else {image->opacity=0.0f;ssx3_ui_object_set_visible(&sprite->object,0);}
 if(stage==0){map_visibility(screen,"peak1outline",image->ready);map_visibility(screen,"peak2outline",image->ready);
  map_visibility(screen,"peak3outline   ",image->ready);}
 else map_visibility(screen,"Indicators",image->ready);
 if(closing)return 0;
 static const char *const here[]={"P1you are here","P2you are here","P3you are here"};
 for(int i=0;i<3;i++)map_visibility(screen,here[i],image->ready&&stage==0&&i==selected_peak&&!map_tab&&context_kind!=0&&context_kind!=1);
 if(!image->ready&&ssx3_map_texture_state(textures,(unsigned)image->slot)==3){
  int32_t selector=textures->slots[image->slot].texture;if(selector<0)return EIO;
  sprite->texture=NULL;sprite->fallback_texture_selector=selector;image->ready=1;image->opacity=0.0f;
 }
 return 0;
}

/* B6C60: session two requires both actual profile records to have each
 * peak; the other sessions use the selected live player's mapped record. */
int ssx3_frontend_map_event_completed(struct ssx3_character_settings *settings,
 struct ssx3_character_settings *scores,const struct ssx3_frontend_map_event *event,int32_t peak,int *completed)
{
 if(!settings||!scores||!event||!completed)return EINVAL;
 *completed=0;if(event->id==23)return 0;
 if(event->argument==4||event->argument==5){
  unsigned lane=peak==1?1:peak==2?2:0;
  unsigned bit=(event->argument==4?14u:17u)+lane;
  *completed=((settings->selection_flags>>bit)&1u)==0;return 0;
 }
 struct ssx3_character_score *score=ssx3_character_score_for_event(scores,event->id,event->argument);
 *completed=score&&score->selection!=-1;return 0;
}
/* B5FA0: Event contexts deliberately decline the alternate map unlock;
 * other callers inspect the genuine profile flag bits through 50AA0/50D00. */
int ssx3_frontend_map_career_group(const struct ssx3_frontend_map_catalog *catalog,
 const struct ssx3_character_settings *mapped,const struct ssx3_character_settings *raw,
 int32_t peak,int32_t *items,int32_t *item_total,int32_t *challenges,int32_t *challenge_total)
{
 if(!catalog||!mapped||!raw||!items||!item_total||!challenges||!challenge_total)return EINVAL;
 int32_t found=0,total=0,marked=0,all=0;
 for(unsigned i=0;i<22;i++)if(catalog->course_peak[i]==peak){
  int8_t value;memcpy(&value,&mapped->records[i].enabled,1);found+=value;total+=catalog->course_collectibles[i];}
 for(unsigned i=0;i<88;i++)if(catalog->descriptor_groups[i]==peak){
  ++all;if(raw->descriptors[i]&8u)++marked;}
 *items=found;*item_total=total;*challenges=marked;*challenge_total=all;return 0;
}
int ssx3_frontend_map_career_stats(const struct ssx3_frontend_map_catalog *catalog,
 struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw,
 struct ssx3_frontend_map_career_stats *out)
{
 if(!catalog||!mapped||!raw||!out)return EINVAL;
 struct ssx3_frontend_map_career_stats value={0};
 for(unsigned p=0;p<3;p++)for(unsigned group=0;group<2;group++){
  unsigned count=group==0?(p==2?3u:4u):5u;
  for(unsigned i=0;i<count;i++){
   const struct ssx3_frontend_map_event *e=group==0?&catalog->first[p*4+i]:&catalog->second[p*5+i];
   int v=e->argument;
   if((group==0&&(v==4||v==6||v==7||v==8))||
      (group==1&&(v==5||v==9||v==10||v==11)))continue;
   const struct ssx3_character_score *score=ssx3_character_score_for_event(raw,e->id,v);
   if(score&&(score->selection==0||score->selection==1))value.gold++;
  }
 }
 for(int id=14;id<=16;id++){
  int variants[4]={4,6+(id-14),5,9+(id-14)};
  for(unsigned i=0;i<4;i++){
   const struct ssx3_character_score *score=ssx3_character_score_for_event(raw,id,variants[i]);
   if(score&&score->selection!=-1)value.rival++;
  }
 }
 for(int peak=0;peak<3;peak++){
  int32_t items,total,challenges,all;
  int failure=ssx3_frontend_map_career_group(catalog,mapped,raw,peak,&items,&total,&challenges,&all);
  if(failure)return failure;
  value.items+=items;value.item_total+=total;value.challenges+=challenges;value.challenge_total+=all;
 }
 uint8_t high_bytes[8];memcpy(high_bytes,raw->secondary_counters,sizeof high_bytes);
 for(unsigned i=0;i<8;i++){int8_t n;memcpy(&n,&high_bytes[i],1);value.high+=n;}
 *out=value;return 0;
}
/* B7C30's x87 operations retain PC24 stages until the final F32 store. */
int32_t ssx3_frontend_map_career_percent(const struct ssx3_frontend_map_career_stats *s)
{
 if(!s)return 0;
 float challenges=ssx3_native_original_i32_f32(s->challenges);
 float all=ssx3_native_original_i32_f32(s->challenge_total);
 double sum=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(challenges),all);
 float items=ssx3_native_original_i32_f32(s->items);
 float item_total=ssx3_native_original_i32_f32(s->item_total);
 double next=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(items),item_total);
 sum=ssx3_native_pc24_add_registers(sum,next);
 float high=ssx3_native_original_i32_f32(s->high);
 sum=ssx3_native_pc24_add_registers(sum,ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(high),24.0f));
 float rival=ssx3_native_original_i32_f32(s->rival);
 sum=ssx3_native_pc24_add_registers(sum,ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(rival),12.0f));
 float gold=ssx3_native_original_i32_f32(s->gold);
 sum=ssx3_native_pc24_add_registers(sum,ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(gold),14.0f));
 float result=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(sum,0.05f));
 uint32_t bits;memcpy(&bits,&result,sizeof bits);if(bits==UINT32_C(0x42c80000))return 100;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(result,99.0f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)return ssx3_float_to_game_int(result);
 return 99;
}
int ssx3_frontend_map_event_unlocked(const struct ssx3_character_settings *settings,
 int32_t context_kind,int32_t mode,int32_t peak,int *unlocked)
{
 if(!settings||!unlocked)return EINVAL;
 *unlocked=0;if(context_kind==0||context_kind==1)return 0;
 unsigned bit;
 if(mode==4||mode==5){if(peak<0||peak>2)return 0;bit=(mode==4?6u:9u)+(unsigned)peak;}
 else if(mode>=6&&mode<=11)bit=14u+(unsigned)(mode-6);
 else return 0;
 *unlocked=(int)((settings->selection_flags>>bit)&1u);return 0;
}
/* B8A20's location data comes from the actual player profile and kind-13
 * leaderboard; the C48F0 buffer remains title-owned across map contexts. */
int ssx3_frontend_map_location_stats(struct ssx3_game_services_owner *services,
 struct ssx3_game_mode_process *mode,const struct ssx3_frontend_map_catalog *catalog,
 struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw,
 const struct ssx3_frontend_map_event *event,unsigned group,
 struct ssx3_frontend_map_location_stats *out,int *error)
{
 if(!error||!out)return 0;*error=0;
 if(!services||!mode||!catalog||!mapped||!raw||!event||group>=3||event->id<0||event->id>=22){*error=EINVAL;return 0;}
 struct ssx3_frontend_map_location_stats value={0};
 value.event_type=event->argument==12?ssx3_frontend_map_event_type(event->id):event->argument;
 const struct ssx3_character_score *score=ssx3_character_score_for_event(raw,event->id,event->argument);
 value.rank=score?score->selection:-1;
 if(group!=2&&!ssx3_game_services_map_highscore(services,raw,event->id,event->argument,&value.high_score,error))return 0;
 int8_t items;memcpy(&items,&mapped->records[event->id].enabled,1);
 value.items=items;value.item_total=catalog->course_collectibles[event->id];
 for(unsigned i=0;i<88;i++)if(catalog->descriptor_courses[i]==event->id){
  value.challenge_total++;if(raw->descriptors[i]&8u)value.challenges++;}
 if(group==0){struct ssx3_game_configuration *config=NULL;
  if(!ssx3_game_services_configuration(services,&config,error))return 0;
  *error=ssx3_frontend_map_format_time(mode,config,value.high_score,&value.time_text);if(*error)return 0;}
 *out=value;return 1;
}
int ssx3_frontend_map_refresh_peaks(struct ssx3_frontend_map_peaks *peaks,
 struct ssx3_game_services_owner *services,int8_t session,int *error)
{
 if(!error)return 0;*error=0;if(!peaks||!services){*error=EINVAL;return 0;}
 struct ssx3_frontend_map_peaks next={{1,1,1}};
 for(unsigned peak=1;peak<=2;peak++){
  int available=0;
  if(session==2){
   int32_t character;if(!ssx3_game_services_current_character(services,0,&character,error))return 0;
   if(character<0||character>=10){*error=EINVAL;return 0;}
   if(!ssx3_game_services_peak_available(services,0,(unsigned)character,(int32_t)peak,&available,error))return 0;
   if(available){if(!ssx3_game_services_current_character(services,1,&character,error))return 0;
    if(character<0||character>=10){*error=EINVAL;return 0;}
    if(!ssx3_game_services_peak_available(services,1,(unsigned)character,(int32_t)peak,&available,error))return 0;}
  }else if(!ssx3_game_services_player_peak_available(services,0,(int32_t)peak,&available,error))return 0;
  if(available)next.unavailable[peak]=0;
 }
 *peaks=next;return 1;
}
int ssx3_frontend_map_score_complete(const struct ssx3_frontend_map_catalog *catalog,
 struct ssx3_character_process *characters,const struct ssx3_native_gameplay_state *gameplay,
 unsigned profile,unsigned character,unsigned peak,unsigned kind,int *complete,int *error)
{
 if(!error||!complete)return 0;*error=0;
 if(!catalog||!characters||profile>=3||character>=10||peak>=3){*error=EINVAL;return 0;}
 *complete=0;if(kind>3)return 1;
 struct ssx3_character_settings *settings=&characters->profiles[profile][character];
 if(kind<2){
  for(unsigned i=0;i<5;i++){
   /* 280978 stores (event kind, course). 52C00 reverses their argument
    * order for 58BC0; the typed score owner receives (course, event kind). */
   int event_kind=catalog->score_requirements[peak][kind][i][0];
   int course=catalog->score_requirements[peak][kind][i][1];
   if(event_kind<0)break;
   struct ssx3_character_score *score=ssx3_character_score_for_event(settings,course,event_kind);
   if(!score||score->selection==-1)return 1;
  }
  *complete=1;return 1;
 }
 if(kind==3){
  uint32_t progress=profile<=1?settings->progress[1]:0;
  *complete=progress>=(uint32_t)catalog->progress_thresholds[peak];return 1;
 }
 if(gameplay){if(profile!=0){*error=ENOTSUP;return 0;}int32_t mapped_profile;
  if(!ssx3_character_selected_category(characters,0,&mapped_profile)||mapped_profile<0||mapped_profile>=3){*error=EINVAL;return 0;}
  int failure=ssx3_rider_award_world_score_complete(catalog,&characters->profiles[mapped_profile][character],
   &characters->profiles[0][character],(int32_t)peak,complete);
  if(failure){*error=failure;return 0;}return 1;}
 uint32_t groups;if(!ssx3_character_local_group_count(characters,profile,character,(int32_t)peak,&groups)){*error=EINVAL;return 0;}
 int32_t marked=0;for(unsigned i=0;i<88;i++)if(catalog->descriptor_groups[i]==(int32_t)peak&&(settings->descriptors[i]&8u))marked++;
 int have_group=0,have_marked=0;
 for(unsigned i=0;i<4;i++){
  if((int32_t)groups>=catalog->group_thresholds[peak][i])have_group=1;
  if(marked>=catalog->marked_thresholds[peak][i])have_marked=1;
 }
 *complete=have_group&&have_marked;return 1;
}
