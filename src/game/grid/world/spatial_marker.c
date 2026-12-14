#include "grid/world/spatial_marker.h"
#include "services/numeric/renderer_numeric.h"
#include "scene/lighting/region.h"
#include <stdlib.h>
#include <string.h>
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float f32(const unsigned char *p){uint32_t n=u32(p);float f;memcpy(&f,&n,4);return f;}
static void destroy(void *p){free(p);}
/* Initialized process globals 301CA8/AC/B0; their lifetime is independent of
 * any particular GameProcess context or streamed world. */
struct ssx3_grid_spatial_marker_tuning ssx3_grid_spatial_marker_tuning={{180.0f,100.0f,350.0f},{100.0f,80.0f,200.0f},0x1.47ae14p-8f};
/* 1A6AD9/1A70B0: preserve the loaded scalar/color fields, compute the actual
 * six published bounds from the process's 146730 cells, and register list 2. */
int ssx3_grid_spatial_marker_open(struct ssx3_grid_spatial_marker **out,const void *data,size_t size,
 struct ssx3_scene_spatial_owner *scene)
{
 if(!out||*out||!data||size<0x50||!scene)return 0;
 struct ssx3_grid_spatial_marker *o=calloc(1,sizeof *o);if(!o)return 0;*out=o;
 o->lifetime=(struct ssx3_scene_spatial_lifetime){1,destroy,o};o->spatial.lifetime=&o->lifetime;o->spatial.kind=8;
 const unsigned char *p=data;o->flags=u32(p+0x0c);
 for(unsigned i=0;i<3;i++){o->color[i]=f32(p+0x10+i*4);o->position[i]=f32(p+0x1c+i*4);}
 o->source_48=u32(p+0x48);o->source_4c=u32(p+0x4c);
 uint32_t k=o->flags&0x70;float radius=k==0x10?ssx3_grid_spatial_marker_tuning.radius[0]:k==0x20?ssx3_grid_spatial_marker_tuning.radius[1]:k==0x40?ssx3_grid_spatial_marker_tuning.radius[2]:0.0f;
 for(unsigned i=0;i<3;i++){o->box.minimum[i]=ssx3_native_original_sub_f32(o->position[i],radius);o->box.maximum[i]=ssx3_native_original_add_f32(radius,o->position[i]);}
 o->box.minimum[3]=o->box.maximum[3]=1.0f;
 if(!ssx3_scene_spatial_insert(scene->roots,&o->spatial,2,&o->box))return 0;o->registered=1;o->ready=1;return 1;
}
int ssx3_grid_spatial_marker_close(struct ssx3_grid_spatial_marker **slot,struct ssx3_scene_spatial_owner *scene)
{
 if(!slot||!*slot||!scene)return 0;struct ssx3_grid_spatial_marker *o=*slot;
 if(o->registered){if(!o->removal_started){++scene->revision;o->removal_started=1;}
  if(!ssx3_scene_spatial_remove(scene->roots,&o->spatial,2,&o->box))return 0;o->registered=0;}
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&o->lifetime);return 1;
}
