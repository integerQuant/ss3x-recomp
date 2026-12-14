#include "rendering/scene/dynamic_lights.h"
#include "services/numeric/renderer_numeric.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

int ssx3_dynamic_lights_open(struct ssx3_dynamic_lights *owner,int32_t baseline)
{
 if(!owner||owner->items||baseline<0||baseline>INT32_MAX-256)return 0;
 size_t count=(size_t)baseline+256u;
 if(count>SIZE_MAX/sizeof *owner->items)return 0;
 struct ssx3_dynamic_light *items=malloc(count*sizeof *items);
 if(!items)return 0;
 for(size_t i=0;i<count;i++)items[i].kind=INT32_MAX;
 owner->items=items;owner->count=count;
 owner->baseline=baseline;owner->cursor=baseline;owner->peak=0;
 return 1;
}
void ssx3_dynamic_lights_close(struct ssx3_dynamic_lights *owner)
{
 if(!owner)return;
 free(owner->items);*owner=(struct ssx3_dynamic_lights){0};
}
int ssx3_dynamic_lights_allocate(struct ssx3_dynamic_lights *owner,int32_t *index)
{
 if(!owner||!owner->items||!index||owner->cursor<0||
    (size_t)owner->cursor>=owner->count||owner->cursor==INT32_MAX)return 0;
 int32_t value=owner->cursor;
 if(value>owner->peak)owner->peak=value;
 owner->cursor=value+1;*index=value;return 1;
}
struct ssx3_dynamic_light *ssx3_dynamic_lights_admit(struct ssx3_dynamic_lights *owner,int32_t index)
{return owner&&owner->items&&index>=0&&(size_t)index<owner->count?&owner->items[index]:NULL;}
void ssx3_dynamic_lights_reset_cursor(struct ssx3_dynamic_lights *owner)
{owner->cursor=owner->baseline;}
static void doubled_color(struct ssx3_dynamic_light *light,const float color[4])
{
 memcpy(light->color,color,sizeof light->color);
 for(unsigned i=0;i<4;i++) {
  double value=ssx3_native_pc24_load_extended(light->color[i]);
  light->color[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(value,value));
 }
}
static int32_t attenuation_kind(int32_t value)
{return value>=1&&value<=3?value:0;}
void ssx3_dynamic_light_ambient(struct ssx3_dynamic_light *light,const float color[4],float scale)
{
 double value=ssx3_native_pc24_load_extended(scale);
 light->kind=0;
 float doubled=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(value,value));
 memcpy(light->color,color,sizeof light->color);
 for(unsigned i=0;i<4;i++)light->color[i]=ssx3_native_original_mul_f32(doubled,light->color[i]);
}
void ssx3_dynamic_light_directional(struct ssx3_dynamic_light *light,const float color[4],const float direction[3])
{
 light->kind=1;doubled_color(light,color);
 memcpy(light->direction,direction,sizeof light->direction);
}
void ssx3_dynamic_light_point(struct ssx3_dynamic_light *light,const float color[4],const float position[3],float range,int32_t attenuation)
{
 light->kind=2;doubled_color(light,color);
 memcpy(light->position,position,sizeof light->position);light->range=range;
 light->attenuation=attenuation_kind(attenuation);
}
void ssx3_dynamic_light_spot(struct ssx3_dynamic_light *light,const float color[4],const float position[3],const float direction[3],float cone,float range,int32_t attenuation,float exponent)
{
 light->kind=3;doubled_color(light,color);
 memcpy(light->position,position,sizeof light->position);
 memcpy(light->direction,direction,sizeof light->direction);
 light->cone=cone;light->range=range;light->attenuation=attenuation_kind(attenuation);
 light->exponent=exponent;
}

int ssx3_dynamic_light_rig_create(struct ssx3_dynamic_lights *owner,
 struct ssx3_dynamic_light_rig *rig,const float ambient[4],
 const float direction1[3],const float color1[4],
 const float direction2[3],const float color2[4],
 const float direction3[3],const float color3[4])
{
 if(!owner||!rig||!ambient||!direction1||!color1||!direction2||!color2||!direction3||!color3)return 0;
 int32_t index[4];
 for(unsigned i=0;i<4;i++)if(!ssx3_dynamic_lights_allocate(owner,&index[i]))return 0;
 /* Both setup and this producer call the concrete provider's +1C method;
  * 2E6EA0 selects 1B8F10, which returns without an effect. */
 ssx3_dynamic_light_ambient(&owner->items[index[0]],ambient,1.0f);
 ssx3_dynamic_light_directional(&owner->items[index[1]],color1,direction1);
 ssx3_dynamic_light_directional(&owner->items[index[2]],color2,direction2);
 ssx3_dynamic_light_directional(&owner->items[index[3]],color3,direction3);
 for(unsigned i=0;i<4;i++)rig->selectors[i]=(uint32_t)index[i]<<8;
 return 1;
}
