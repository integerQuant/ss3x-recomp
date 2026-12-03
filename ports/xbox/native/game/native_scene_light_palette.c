#include "native_scene_light_palette.h"
#include <string.h>
const struct ssx3_quadratic_lighting *ssx3_scene_light_palette_index(
 const struct ssx3_scene_light_palette *palette,int32_t index)
{
 if(index>=palette->count) {
  uint32_t bits;memcpy(&bits,&palette->count,sizeof bits);--bits;
  memcpy(&index,&bits,sizeof index);
 }
 if(index<0 || !palette->entries)return 0;
 return &palette->entries[index];
}
const struct ssx3_quadratic_lighting *ssx3_scene_light_palette_resolve(
 const struct ssx3_scene_light_palette *palette,struct ssx3_scene_setting_name *name)
{
 if(!name->resolved) {
  if(!memchr(name->bytes,0,sizeof name->bytes))return 0;
  int32_t i=0;
  while(i<palette->count && strcmp((const char *)name->bytes,palette->names[i])!=0)++i;
  name->palette_index=i<palette->count?i:0;
  name->resolved=1;
 }
 return ssx3_scene_light_palette_index(palette,name->palette_index);
}

/* 148AA0: empty unresolved configuration uses the live default selector
 * without resolving/mutating the actual name object. */
const struct ssx3_quadratic_lighting *ssx3_scene_light_palette_default(
 const struct ssx3_scene_light_palette *palette,struct ssx3_scene_setting_name *name,
 int32_t default_index)
{
 if(!name->resolved && !name->bytes[0])
  return ssx3_scene_light_palette_index(palette,default_index);
 return ssx3_scene_light_palette_resolve(palette,name);
}
