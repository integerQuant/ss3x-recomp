#include "scene/lighting/weight.h"
#include "services/numeric/renderer_numeric.h"

/* 151FB0 followed by its actual F32-store consumer in 152130. */
float ssx3_scene_light_weight(const struct ssx3_scene_light *light,const float point[3])
{
 if(light->subtype==0)return ssx3_native_original_load_store_f32(light->brightness);
 if(light->subtype!=1 && light->subtype!=2)return 0.0f;
 float distance,reciprocal,cosine;
 if(!ssx3_scene_light_distance(&light->range,point,&distance,&reciprocal,
                                light->subtype==1?&cosine:0))return 0.0f;
 if(light->subtype==1) {
  enum ssx3_numeric_order outer=ssx3_native_original_compare_f32(cosine,light->outer_cone);
  if(outer==SSX3_NUM_LESS || outer==SSX3_NUM_UNORDERED)return 0.0f;
 }
 float fade=ssx3_native_original_scene_light_fade(light->range.radius,distance);
 float base=ssx3_native_original_scene_light_base(reciprocal,light->distance_exponent,light->scale,fade);
 if(light->subtype==1) {
  enum ssx3_numeric_order inner=ssx3_native_original_compare_f32(cosine,light->inner_cone);
  if(inner==SSX3_NUM_LESS || inner==SSX3_NUM_UNORDERED) {
   base=ssx3_native_original_scene_light_power_mul(light->inner_cone,light->cone_exponent,base);
   base=ssx3_native_original_scene_light_cone_mix(cosine,light->outer_cone,light->inner_cone,base);
  } else base=ssx3_native_original_scene_light_power_mul(cosine,light->cone_exponent,base);
 }
 return ssx3_native_original_mul_f32(base,light->brightness);
}

/* 152130's actual 152420 caller requests four. Stable native region and
 * light ownership cover the one captured list throughout these pure calls. */
static void select_lights(const struct ssx3_scene_light *const *lights,
 uint32_t count,const float point[3],const struct ssx3_scene_light **out,unsigned capacity)
{
 float weights[8]={0};
 unsigned filled=0;
 for(unsigned i=0;i<capacity;i++)out[i]=0;
 for(uint32_t i=0;i<count;i++) {
  const struct ssx3_scene_light *light=lights[i];
  if(light->spatial.kind!=6)continue;
  float weight=ssx3_scene_light_weight(light,point);
  /* Source FCOMP admits only an ordered improvement over the last slot. */
  if(ssx3_native_original_compare_f32(weight,weights[capacity-1])!=SSX3_NUM_GREATER)continue;
  unsigned at=0;
  while(at<filled && ssx3_native_original_compare_f32(weights[at],weight)==SSX3_NUM_GREATER)++at;
  if(at==capacity)continue;
  if(filled<capacity)++filled;
  for(unsigned j=filled-1;j>at;j--) {out[j]=out[j-1];weights[j]=weights[j-1];}
  out[at]=light;weights[at]=weight;
 }
}

/* 152130 has the same insertion order for the renderer four-light caller
 * and Player22560's eight-light caller. Region/result ownership admits the
 * list once before either operation. */
void ssx3_scene_light_select_four(const struct ssx3_scene_light *const *lights,
 uint32_t count,const float point[3],const struct ssx3_scene_light *out[4])
{select_lights(lights,count,point,out,4);}
void ssx3_scene_light_select_eight(const struct ssx3_scene_light *const *lights,
 uint32_t count,const float point[3],const struct ssx3_scene_light *out[8])
{select_lights(lights,count,point,out,8);}
