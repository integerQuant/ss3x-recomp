#include "native_grid_curve_resource.h"
#include "native_scene_light_region.h"
#include <stdlib.h>
#include <string.h>
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float f32(const unsigned char *p){uint32_t n=u32(p);float f;memcpy(&f,&n,4);return f;}
static int span(size_t size,size_t offset,size_t n){return offset<=size&&n<=size-offset;}
static void curve_destroy(void *owner)
{struct ssx3_grid_curve_resource *o=owner;if(o->parts)for(size_t i=0;i<o->capacity;i++)if(o->parts[i].shape){free(o->parts[i].shape->rows);free(o->parts[i].shape);}free(o->parts);free(o);}
/* 1A6EF0/1A6F10/1A6F80: relative pointers become native parts and rows.
 * The unbacked secondary curve graph stays guarded at its actual admission. */
int ssx3_grid_curve_resource_open(struct ssx3_grid_curve_resource **out,const void *data,size_t size,const float identity[16])
{
 if(!out||*out||!data||size<16||!identity)return 0;const unsigned char *p=data;int32_t count;uint32_t n=u32(p+8);memcpy(&count,&n,4);
 size_t parts=count>0?(size_t)count:0,table=u32(p+12);if(parts>SIZE_MAX/16||!span(size,table,parts*16)||parts>SIZE_MAX/sizeof(struct ssx3_grid_curve_part))return 0;
 struct ssx3_grid_curve_resource *o=calloc(1,sizeof *o);if(!o)return 0;*out=o;o->lifetime=(struct ssx3_scene_spatial_lifetime){1,curve_destroy,o};o->part_count=count;o->capacity=parts;
 if(parts){o->parts=calloc(parts,sizeof *o->parts);if(!o->parts)return 0;}
 for(size_t i=0;i<parts;i++){
  size_t at=table+16*i;uint32_t parent=u32(p+at),group=u32(p+at+4),secondary=u32(p+at+8),matrix=u32(p+at+12);memcpy(&o->parts[i].parent,&parent,4);
  if(secondary)return 0;
  if(matrix==UINT32_MAX)o->parts[i].transform=identity;else {if(!span(size,matrix,64))return 0;for(unsigned j=0;j<16;j++)o->parts[i].matrix[j]=f32(p+matrix+4*j);o->parts[i].transform=o->parts[i].matrix;}
  if(group){for(size_t j=0;j<i;j++)if(u32(p+table+16*j+4)==group)return 0;
   if(!span(size,group,40))return 0;struct ssx3_grid_curve_shape *shape=calloc(1,sizeof *shape);if(!shape)return 0;o->parts[i].shape=shape;
   shape->source_size=u32(p+group);for(unsigned j=0;j<3;j++){shape->minimum[j]=f32(p+group+4+4*j);shape->maximum[j]=f32(p+group+16+4*j);}shape->flags=u32(p+group+28);
   uint32_t raw=u32(p+group+32);memcpy(&shape->count,&raw,4);size_t rows=shape->count>0?(size_t)shape->count:0;int32_t rel;raw=u32(p+group+36);memcpy(&rel,&raw,4);
   int64_t pos=(int64_t)group+rel;if(pos<0||rows>SIZE_MAX/28||!span(size,(size_t)pos,rows*28)||rows>SIZE_MAX/sizeof *shape->rows)return 0;
   if(rows){shape->rows=calloc(rows,sizeof *shape->rows);if(!shape->rows)return 0;for(size_t j=0;j<rows;j++){
    for(unsigned k=0;k<3;k++)shape->rows[j].position[k]=f32(p+(size_t)pos+j*28+4*k);
    for(unsigned k=0;k<3;k++)shape->rows[j].parameters[k]=f32(p+(size_t)pos+j*28+12+4*k);
    shape->rows[j].scale=f32(p+(size_t)pos+j*28+24);
   }}
   shape->draw.count=shape->count;shape->draw.particles=shape->rows;
  }
 }
 o->draw.count=o->part_count;o->draw.first=&o->draw_first;
 o->draw_first.group=parts&&o->parts[0].shape?&o->parts[0].shape->draw:NULL;
 o->ready=1;return 1;
}
void ssx3_grid_curve_resource_close(struct ssx3_grid_curve_resource **slot){if(slot&&*slot){struct ssx3_grid_curve_resource *o=*slot;*slot=NULL;ssx3_scene_spatial_lifetime_release(&o->lifetime);}}
static void instance_destroy(void *owner){struct ssx3_grid_curve_instance *o=owner;if(o->curve)ssx3_scene_spatial_lifetime_release(&o->curve->lifetime);free(o);}
/* 1A7240/1A6B9C: bind the resolved kind4 owner once, then publish type7. */
int ssx3_grid_curve_instance_open(struct ssx3_grid_curve_instance **out,const void *data,size_t size,struct ssx3_grid_curve_resource *curve,struct ssx3_scene_spatial_owner *scene)
{
 if(!out||*out||!data||size<0x90||!scene)return 0;struct ssx3_grid_curve_instance *o=calloc(1,sizeof *o);if(!o)return 0;*out=o;
 o->lifetime=(struct ssx3_scene_spatial_lifetime){1,instance_destroy,o};o->spatial.lifetime=&o->lifetime;o->spatial.kind=7;
 if(curve){if(!curve->ready||!ssx3_scene_spatial_lifetime_retain(&curve->lifetime))return 0;o->curve=curve;}
 const unsigned char *p=data;for(unsigned i=0;i<16;i++)o->transform[i]=f32(p+0x10+4*i);for(unsigned i=0;i<4;i++)o->vector[i]=f32(p+0x50+4*i);o->source_60=u32(p+0x60);o->source_80=u32(p+0x80);o->source_88=u32(p+0x88);o->source_8c=u32(p+0x8c);
 for(unsigned i=0;i<3;i++){o->box.minimum[i]=f32(p+0x68+4*i);o->box.maximum[i]=f32(p+0x74+4*i);}o->box.minimum[3]=o->box.maximum[3]=1.0f;
 memcpy(o->draw.lower,o->box.minimum,sizeof o->draw.lower);memcpy(o->draw.upper,o->box.maximum,sizeof o->draw.upper);
 memcpy(o->draw.translation,o->transform+12,sizeof o->draw.translation);o->draw.groups=curve?&curve->draw:NULL;
 if(!ssx3_scene_spatial_insert(scene->roots,&o->spatial,2,&o->box))return 0;o->registered=1;o->ready=1;return 1;
}
int ssx3_grid_curve_instance_close(struct ssx3_grid_curve_instance **slot,struct ssx3_scene_spatial_owner *scene)
{
 if(!slot||!*slot||!scene)return 0;struct ssx3_grid_curve_instance *o=*slot;
 if(o->registered){if(!o->removal_started){++scene->revision;o->removal_started=1;}if(!ssx3_scene_spatial_remove(scene->roots,&o->spatial,2,&o->box))return 0;o->registered=0;}
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&o->lifetime);return 1;
}
