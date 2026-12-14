#include "scene/settings/setting_query.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
static float sentinel(void)
{
 uint32_t bits=0xc7c34f80u;float x;memcpy(&x,&bits,sizeof x);return x;
}
static int sentinel_bits(float x)
{
 uint32_t bits;memcpy(&bits,&x,sizeof bits);return bits==0xc7c34f80u;
}
void ssx3_scene_setting_query_initialize(struct ssx3_scene_setting_query *query,
 const struct ssx3_scene_setting_name *default_name)
{
 ssx3_scene_lighting_setting_initialize(&query->current,default_name);
 uint32_t bits=0x4f7f8000u;memcpy(&query->previous_x,&bits,sizeof bits);
 memcpy(&query->previous_y,&bits,sizeof bits);
}
static void apply(struct ssx3_scene_lighting_setting *current,
 const struct ssx3_scene_lighting_setting_value *incoming,float t)
{
 float result[2];
 ssx3_native_original_setting_mix_pair(t,current->weight,incoming->weight,result);
 for(unsigned i=0;i<4;i++)current->current[i]=incoming->names[i];
 memcpy(current->weight,result,sizeof result);
 memcpy(current->target_weight,incoming->weight,sizeof current->target_weight);
}
struct ssx3_scene_lighting_setting *ssx3_scene_setting_query_update(
 struct ssx3_scene_setting_query *query,const struct ssx3_scene_setting_layer *layer,
 const struct ssx3_scene_setting_name *default_name,float x,float y,float interpolation)
{
 struct ssx3_scene_lighting_setting *current=&query->current;
 int first=ssx3_native_float_equal(current->elapsed_distance,sentinel());
 if(!first) {
  const float previous[2]={query->previous_x,query->previous_y};
  const float position[2]={x,y};
  current->elapsed_distance=ssx3_native_original_setting_movement(
   previous,position,current->elapsed_distance);
 }
 query->previous_x=x;query->previous_y=y;
 if(!layer || !layer->present) {
  ssx3_scene_lighting_setting_reset(current,default_name);return current;
 }
 if(!layer->map) {
  if(first)ssx3_scene_lighting_setting_reset(current,default_name);
  ssx3_scene_lighting_setting_reset(current,default_name);return current;
 }
 int32_t index=ssx3_scene_setting_map_lookup(layer->map,x,y);
 if(index==-1) {ssx3_scene_lighting_setting_reset(current,default_name);return current;}
 const struct ssx3_scene_setting_record *record=&layer->values[index];
 if(record->kind!=0x0bu)return current;
 if(ssx3_scene_lighting_setting_matches(current,&record->value))current->elapsed_distance=0.0f;
 if(first) {apply(current,&record->value,-1.0f);current->elapsed_distance=0.0f;return current;}
 if(sentinel_bits(interpolation)) {
  enum ssx3_numeric_order duration=ssx3_native_original_compare_f32(record->transition,0.0f);
  if(duration!=SSX3_NUM_LESS && duration!=SSX3_NUM_UNORDERED) {
   enum ssx3_numeric_order elapsed=ssx3_native_original_compare_f32(current->elapsed_distance,record->transition);
   if(elapsed!=SSX3_NUM_LESS && elapsed!=SSX3_NUM_UNORDERED) {
    apply(current,&record->value,1.0f);current->elapsed_distance=0.0f;return current;
   }
  }
  apply(current,&record->value,ssx3_native_original_negate_f32(record->transition));
 } else apply(current,&record->value,interpolation);
 return current;
}
