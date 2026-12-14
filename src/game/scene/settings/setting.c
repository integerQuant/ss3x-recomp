#include "scene/settings/setting.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
static int name_equal(const struct ssx3_scene_setting_name *a,
 const struct ssx3_scene_setting_name *b)
{
 if(a->resolved!=b->resolved)return 0;
 if(a->resolved)return a->palette_index==b->palette_index;
 return memcmp(a->bytes,b->bytes,sizeof a->bytes)==0;
}
/* 16DA80 initializes both copies of names and weights; elapsed uses the
 * source sentinel. */
void ssx3_scene_lighting_setting_initialize(struct ssx3_scene_lighting_setting *setting,
 const struct ssx3_scene_setting_name *default_name)
{
 for(unsigned i=0;i<4;i++)setting->current[i]=setting->target[i]=*default_name;
 setting->weight[0]=setting->target_weight[0]=1.0f;
 setting->weight[1]=setting->target_weight[1]=0.75f;
 uint32_t bits=0xc7c34f80u;memcpy(&setting->elapsed_distance,&bits,sizeof bits);
}
/* 16EEE0 changes only the current four names, weights and elapsed value. */
void ssx3_scene_lighting_setting_reset(struct ssx3_scene_lighting_setting *setting,
 const struct ssx3_scene_setting_name *default_name)
{
 for(unsigned i=0;i<4;i++)setting->current[i]=*default_name;
 setting->weight[0]=1.0f;setting->weight[1]=0.75f;setting->elapsed_distance=0.0f;
}
int ssx3_scene_lighting_setting_matches(const struct ssx3_scene_lighting_setting *setting,
 const struct ssx3_scene_lighting_setting_value *value)
{
 for(unsigned i=0;i<4;i++)if(!name_equal(&setting->current[i],&value->names[i]))return 0;
 if(!ssx3_native_float_equal(setting->weight[0],value->weight[0]))return 0;
 return ssx3_native_float_equal(setting->weight[1],value->weight[1]);
}
