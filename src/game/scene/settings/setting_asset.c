#include "scene/settings/setting_asset.h"
#include "scene/settings/setting_decode.h"
#include <stdlib.h>
#include <string.h>
static uint32_t u32(const uint8_t *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t u16(const uint8_t *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static float f32(const uint8_t *p){uint32_t b=u32(p);float f;memcpy(&f,&b,sizeof f);return f;}
static int contains(size_t length,size_t offset,size_t amount)
{return offset<=length && amount<=length-offset;}
void ssx3_scene_setting_asset_close(struct ssx3_scene_setting_asset *asset)
{
 ssx3_scene_setting_map_close(&asset->tree);free(asset->records);
 memset(asset,0,sizeof *asset);
}
int ssx3_scene_setting_asset_open(struct ssx3_scene_setting_asset *asset,
 const uint8_t *bytes,size_t length)
{
 if(!asset||!bytes||asset->opened||asset->records||asset->tree.nodes||!contains(length,0,12))return 0;
 size_t map_offset=u32(bytes),count=u32(bytes+4),entries=u32(bytes+8);
 if(!contains(length,map_offset,0x28))return 0;
 if(count>0 && count<=INT32_MAX &&
    (count>SIZE_MAX/8 || !contains(length,entries,count*8)))return 0;
 const uint8_t *map=bytes+map_offset;
 size_t nodes=u32(map+0x0c);
 if(nodes>SIZE_MAX/8 || !contains(length,map_offset+0x28,nodes*8))return 0;
 int32_t outside;uint32_t outside_bits=u32(map+0x1c);memcpy(&outside,&outside_bits,4);
 if(!ssx3_scene_setting_map_decode(&asset->tree,map+0x28,nodes*8,u16(map+0x14),
  f32(map),f32(map+4),f32(map+8),outside))return 0;
 if(count==0 || count>INT32_MAX) {
  if(!ssx3_scene_setting_layer_admit(&asset->layer,&asset->tree,NULL,0)) {
   ssx3_scene_setting_asset_close(asset);return 0;
  }
  asset->opened=1;return 1;
 }
 asset->records=calloc(count,sizeof *asset->records);
 if(!asset->records){ssx3_scene_setting_asset_close(asset);return 0;}
 asset->record_count=count;
 for(size_t i=0;i<count;i++) {
  const uint8_t *record=bytes+entries+i*8;
  struct ssx3_scene_setting_record *dst=&asset->records[i];
  dst->kind=u32(record);dst->valid=dst->kind!=11;
  uint32_t offset=u32(record+4);
  static const unsigned numeric_count[13]={0,0,0,0,1,6,7,6,1,9,1,0,19};
  if(dst->kind<=2){
   dst->valid=0;
   if(offset!=UINT32_MAX && contains(length,offset,dst->kind==0?12:8)){
    const uint8_t *value=bytes+offset;dst->transition=f32(value);
    for(unsigned j=0;j<(dst->kind==0?2u:1u);j++){uint32_t b=u32(value+4+j*4);memcpy(&dst->sound_pair[j],&b,4);}
    dst->valid=1;
   }
  }
  if(dst->kind>=4 && dst->kind<=12 && dst->kind!=11) {
   unsigned n=numeric_count[dst->kind];
   dst->valid=0;
   if(offset!=UINT32_MAX && contains(length,offset,4u+4u*n)) {
    const uint8_t *value=bytes+offset;dst->transition=f32(value);
    for(unsigned j=0;j<n;j++) {
     if(dst->kind==9 && j==6) {
      uint32_t bits=u32(value+4+j*4);
      memcpy(&dst->numeric_integer,&bits,sizeof bits);
     } else dst->numeric[j]=f32(value+4+j*4);
    }
    dst->valid=1;
   }
  }
  if(dst->kind==11 && offset!=UINT32_MAX && contains(length,offset,0x2c)) {
   const uint8_t *value=bytes+offset;dst->transition=f32(value);
   for(unsigned j=0;j<4;j++)ssx3_scene_setting_name_decode(&dst->value.names[j],value+4+j*8);
   dst->value.weight[0]=f32(value+0x24);dst->value.weight[1]=f32(value+0x28);
   dst->valid=1;
  }
 }
 if(!ssx3_scene_setting_layer_admit(&asset->layer,&asset->tree,asset->records,count)) {
  ssx3_scene_setting_asset_close(asset);return 0;
 }
 asset->opened=1;
 return 1;
}
