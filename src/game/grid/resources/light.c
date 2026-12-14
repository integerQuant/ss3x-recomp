#include "grid/resources/light.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float f32(const unsigned char *p)
{uint32_t bits=u32(p);float value;memcpy(&value,&bits,4);return value;}
static void destroy(void *owner){free(owner);}
static int eligible(const struct ssx3_grid_light *o)
{return !(o->flags&0x100u)&&o->light.subtype>=1&&o->light.subtype<=2;}
int ssx3_grid_light_open(struct ssx3_grid_light **out,const void *data,size_t size,
 struct ssx3_scene_spatial_owner *scene)
{
 if(!out||*out||!data||size<0x66||!scene)return 0;
 struct ssx3_grid_light *o=calloc(1,sizeof *o);if(!o)return 0;
 *out=o;o->lifetime=(struct ssx3_scene_spatial_lifetime){1,destroy,o};
 const unsigned char *p=data;
 o->light.spatial.lifetime=&o->lifetime;o->light.spatial.kind=u32(p+8);
 o->light.subtype=u32(p+0xc);o->flags=u32(p+0x10);
 o->light.scale=f32(p+0x14);o->light.brightness=f32(p+0x18);
 o->light.range.radius=f32(p+0x1c);
 for(unsigned i=0;i<3;i++){
  o->light.color_rgb[i]=f32(p+0x20+i*4);
  o->light.range.direction[i]=f32(p+0x2c+i*4);
  o->light.range.position[i]=f32(p+0x38+i*4);
  o->box.minimum[i]=f32(p+0x44+i*4);o->box.maximum[i]=f32(p+0x50+i*4);
 }
 o->box.minimum[3]=o->box.maximum[3]=1.0f;
 o->light.inner_cone=f32(p+0x5c);o->light.outer_cone=f32(p+0x60);
 memcpy(&o->light.distance_exponent,p+0x64,1);memcpy(&o->light.cone_exponent,p+0x65,1);
 if(eligible(o)){
  if(ssx3_native_original_compare_f32(o->light.range.radius,5000.0f)==SSX3_NUM_GREATER)
   o->light.range.radius=5000.0f;
  o->light.spatial.kind=6;
  if(!ssx3_scene_spatial_insert(scene->roots,&o->light.spatial,2,&o->box))return 0;
  o->registered=1;
 }
 o->ready=1;return 1;
}
int ssx3_grid_light_close(struct ssx3_grid_light **slot,struct ssx3_scene_spatial_owner *scene)
{
 if(!slot||!*slot||!scene)return 0;
 struct ssx3_grid_light *o=*slot;
 if(o->registered){
  if(!o->removal_started){++scene->revision;o->removal_started=1;}
  if(!ssx3_scene_spatial_remove(scene->roots,&o->light.spatial,2,&o->box))return 0;
  o->registered=0;
 }
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&o->lifetime);return 1;
}
