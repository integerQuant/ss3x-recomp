#include "native_scene_light_palette_asset.h"
#include <stdlib.h>
#include <string.h>
_Static_assert(sizeof(struct ssx3_quadratic_lighting)==160,"native lighting layout");
void ssx3_scene_light_palette_asset_close(struct ssx3_scene_light_palette_asset *asset)
{
 free(asset->name_backing);free(asset->names);free(asset->entries);
 memset(asset,0,sizeof *asset);
}
int ssx3_scene_light_palette_asset_open(struct ssx3_scene_light_palette_asset *asset,
 const uint8_t *bytes,size_t length)
{
 if(!asset||asset->opened||!bytes||length<4)return 0;
 uint32_t count=(uint32_t)bytes[0]|(uint32_t)bytes[1]<<8|
  (uint32_t)bytes[2]<<16|(uint32_t)bytes[3]<<24;
 if(count>INT32_MAX || (size_t)count>(length-4)/168)return 0;
 if(!count){asset->opened=1;return 1;}
 size_t name_bytes=(size_t)count*8;
 asset->name_backing=malloc(name_bytes);
 asset->names=malloc((size_t)count*sizeof *asset->names);
 asset->entries=malloc((size_t)count*sizeof *asset->entries);
 if(!asset->name_backing||!asset->names||!asset->entries) {
  ssx3_scene_light_palette_asset_close(asset);return 0;
 }
 memcpy(asset->name_backing,bytes+4,name_bytes);
 memcpy(asset->entries,bytes+4+name_bytes,(size_t)count*sizeof *asset->entries);
 for(uint32_t i=0;i<count;i++) {
  size_t offset=(size_t)i*8;
  if(!memchr(asset->name_backing+offset,0,name_bytes-offset)) {
   ssx3_scene_light_palette_asset_close(asset);return 0;
  }
  asset->names[i]=asset->name_backing+offset;
 }
 asset->palette.count=(int32_t)count;asset->palette.names=asset->names;
 asset->palette.entries=asset->entries;asset->opened=1;return 1;
}
