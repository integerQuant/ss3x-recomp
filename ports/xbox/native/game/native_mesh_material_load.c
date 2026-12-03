#include "native_mesh_material_load.h"
#include <string.h>

static int16_t selector_low16(int32_t value)
{
 uint16_t bits=(uint16_t)(uint32_t)value;
 int16_t result;
 memcpy(&result,&bits,sizeof(result));
 return result;
}

int ssx3_mesh_resolve_part_material(struct ssx3_renderer *renderer,
 struct ssx3_texture_registry *registry,struct ssx3_mesh_part *part,
 const char names[5][4],const int32_t environment_selectors[10],
 struct ssx3_texture_load_outcome *outcome,int32_t *partial_texture)
{
 if(partial_texture)*partial_texture=-1;
 int16_t *destinations[4]={&part->texture_selector[0],
  &part->additional_texture_selector[0],&part->additional_texture_selector[1],
  &part->texture_selector[1]};
 for(unsigned i=0;i<4;++i) {
  int32_t selector=-1;
  if(!ssx3_texture_registry_resolve(renderer,registry,names[i],&selector,outcome)) {
   if(partial_texture)*partial_texture=selector;
   return 0;
  }
  *destinations[i]=selector_low16(selector);
 }
 unsigned index=0;
 if(names[4][0]=='e' && names[4][1]=='n' && names[4][2]=='v' &&
    names[4][3]>='0' && names[4][3]<='9')
  index=(unsigned)(names[4][3]-'0');
 part->texture_selector[2]=selector_low16(environment_selectors[index]);
 return 1;
}
