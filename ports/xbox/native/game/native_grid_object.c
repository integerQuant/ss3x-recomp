#include "native_grid_object.h"
#include "native_grid_property.h"
#include "native_patch_tile_registry.h"
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float f32(const unsigned char *p){uint32_t v=u32(p);float f;memcpy(&f,&v,4);return f;}
static uint32_t object_flags(uint32_t flags)
{
 uint32_t high=flags&0xffff0000u,bits=high|0x20000u;
 return high|(bits>>16)|((bits&0x80000000u)?0xffff0000u:0u);
}
int ssx3_grid_object_set_material(struct ssx3_grid_object *o,struct ssx3_grid_material_state *material)
{
 if(!o||!o->model||!material)return 0;
 if(o->material!=material){
  if(material->object_references==SIZE_MAX)return 0;
  ++material->object_references;
  if(o->material)--o->material->object_references;
  o->material=material;
 }
 o->draw.lighting_subject.flags=object_flags(material->flags);
 o->spatial.kind=o->draw.lighting_subject.flags;return 1;
}
int ssx3_grid_material_state_close(struct ssx3_grid_material_state *material)
{if(!material||material->object_references)return 0;free(material->parts);memset(material,0,sizeof *material);return 1;}
int ssx3_grid_object_open(struct ssx3_grid_object *o,const void *data,size_t size,
 struct ssx3_patch_model_asset *model,const struct ssx3_grid_backend_context *backend,
 struct ssx3_patch_tile_registry *tiles,struct ssx3_scene_spatial_owner *spatial)
{
 if(!o||o->model||o->registered||!data||size<160||!model||!backend||!spatial||
    !tiles||model->dependent_readers==SIZE_MAX)return 0;
 /* A caller may reuse its own closed object only after the actual CPU
  * borrowers and property link retire. Preserve borrowed retired backing. */
 if(o->retired){if(o->property_readers||o->property)return 0;memset(o,0,sizeof *o);}
 const unsigned char *p=data;
 /* A serialized live pose needs its actual native actor producer. */
 if(u32(p+0x88))return 0;
 o->model=model;++model->dependent_readers;o->backend=backend;
 o->draw.model=&model->model;o->draw.scale=f32(p+0x84);
 o->draw.lighting_subject.handle=u32(p+0x78);
 o->draw.lighting_subject.flags=object_flags(backend->flags);
 o->spatial.kind=o->draw.lighting_subject.flags;
 for(unsigned i=0;i<16;i++)o->draw.lighting_subject.transform[i]=f32(p+0x10+i*4);
 for(unsigned i=0;i<4;i++)o->center_radius[i]=f32(p+0x50+i*4);
 for(unsigned i=0;i<3;i++){o->box.minimum[i]=f32(p+0x60+i*4);o->box.maximum[i]=f32(p+0x6c+i*4);}
 o->box.minimum[3]=o->box.maximum[3]=1.0f;
 o->type=u32(p+0x0c);o->key=u32(p+0x7c); /* 1A7360 clears +90. */
 o->word94=u32(p+0x94);o->word9c=u32(p+0x9c);
 o->draw.secondary_tile=ssx3_patch_tile_key_admit(tiles,o->type);if(!o->draw.secondary_tile)return 0;
 o->draw.transform_flags=p[0x96];memcpy(&o->draw.variant,&o->word9c,4);
 if(!ssx3_scene_spatial_insert(spatial->roots,&o->spatial,0,&o->box))return 0;
 o->registered=1;return 1;
}
int ssx3_grid_object_draw(struct ssx3_grid_object *o,struct ssx3_renderer *renderer,
 struct ssx3_patch_source_world *world,const float (*parts)[16],size_t count,
 const float *uv,uint32_t flags,const struct ssx3_patch_tint_source *tint)
{
 if(!o||!o->registered||!o->model||!renderer||!world)return 0;
 /* Bit 1 needs the still-unconverted actual tint producer. */
 if((o->draw.transform_flags&2u)&&!tint&&
    ((flags&1u)||(o->draw.lighting_subject.flags&0x4000u)))return 0;
 struct ssx3_patch_source_object object=o->draw;object.tint=tint;
 struct ssx3_patch_model_request request={.object=&object,
  .bindings=o->model->bindings,.binding_count=o->model->binding_count,
  .transform=o->draw.lighting_subject.transform,.blend=1.0f,
  .part_transforms=parts,.part_transform_count=count,.uv_offset=uv,.flags=flags};
 return ssx3_renderer_submit_patch_model(renderer,world,&request);
}
int ssx3_grid_object_close(struct ssx3_grid_object *o,struct ssx3_scene_spatial_owner *spatial)
{
 if(!o||!spatial)return 0;
 if(o->registered){if(!o->removal_started){++spatial->revision;o->removal_started=1;}
  if(!ssx3_scene_spatial_remove(spatial->roots,&o->spatial,0,&o->box))return 0;o->registered=0;}
 /* Removal/revision precede this real backing wait. The next Player
  * refresh can observe removal and release its retained old query. */
 if(o->query_readers)return 0;
 if(o->material){--o->material->object_references;o->material=NULL;}
 if(o->model){--o->model->dependent_readers;o->model=NULL;}
 o->retired=1;return 1;
}
int ssx3_grid_object_property_retain(struct ssx3_grid_object *o)
{if(!o||(o->retired&&o->spatial.lifetime)||o->property_readers==SIZE_MAX)return 0;++o->property_readers;return 1;}
int ssx3_grid_object_query_retain(struct ssx3_grid_object *o)
{if(!o||o->retired||o->query_readers==SIZE_MAX)return 0;++o->query_readers;return 1;}
void ssx3_grid_object_query_release(struct ssx3_grid_object *o)
{if(o&&o->query_readers)--o->query_readers;}
void ssx3_grid_object_property_release(struct ssx3_grid_object *o)
{if(o&&o->property_readers&&!--o->property_readers&&o->retired&&!o->spatial.lifetime)free(o);}


int ssx3_grid_object_retire(struct ssx3_grid_object **slot,struct ssx3_scene_spatial_owner *scene)
{
 if(!slot||!*slot)return 0;struct ssx3_grid_object *o=*slot;
 if(o->property&&o->property_readers==SIZE_MAX)return 0;
 if(!ssx3_grid_object_close(o,scene))return 0;
 /* Hold the object across release: that release can destroy the record and
  * its own reader of this same object. */
 if(o->property){++o->property_readers;struct ssx3_grid_property_entry *e=o->property;o->property=NULL;
  ssx3_grid_property_entry_release(e);--o->property_readers;}
 *slot=NULL;if(!o->property_readers)free(o);return 1;
}
