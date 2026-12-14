#include "scene/settings/setting_map.h"
#include "services/numeric/renderer_numeric.h"
int32_t ssx3_scene_setting_map_lookup(const struct ssx3_scene_setting_map *map,float x,float y)
{
 int32_t ix=ssx3_native_original_setting_map_coordinate(x,map->origin[0],map->scale);
 int32_t iy=ssx3_native_original_setting_map_coordinate(y,map->origin[1],map->scale);
 if(ix<0||ix>32767||iy<0||iy>32767)return map->outside_index;
 uint32_t ux=(uint32_t)ix<<1,uy=(uint32_t)iy<<1;
 const struct ssx3_scene_setting_map_node *node=map->root;
 while(node->branch) {
  unsigned child=(((uint16_t)ux>>15)<<1)|((uint16_t)uy>>15);
  node=node->value.child[child];ux<<=1;uy<<=1;
 }
 return node->value.index;
}
