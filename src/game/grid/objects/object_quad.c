#include "grid/objects/object_quad.h"
#include "grid/objects/object.h"
#include "scene/patches/tile_asset.h"
#include "scene/patches/tile_registry.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>

static float component(int32_t v,float divisor,float scale)
{
 double q=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended((float)v),divisor);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(q,scale));
}
static float divided(int32_t v,float divisor)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended((float)v),divisor));}
int ssx3_grid_object_read_quad(const struct ssx3_grid_object *object,int32_t part,
 struct ssx3_grid_object_quad *out)
{
 if(!object||!out||!object->model||part<0)return EINVAL;
 const struct ssx3_patch_model *model=&object->model->model;
 if((size_t)part>=model->part_capacity||part>=model->part_count||!model->groups)return ERANGE;
 const struct ssx3_patch_source_group *group=model->groups[part];
 if(!group||group->draw.count<=0||!group->draw.strips||!group->draw.admitted_count||!group->draw.strips[0])return ENODATA;
 const struct ssx3_patch_strip *strip=group->draw.strips[0];
 if(!strip->indices||strip->index_count<4||strip->admitted_index_count<4)return ENODATA;
 struct ssx3_patch_tile_asset *primary=ssx3_patch_tile_acquire_primary(model->descriptor.primary_tile);
 if(!primary)return ENODATA;
 struct ssx3_patch_tile_asset *colors=object->draw.variant>=0?
  ssx3_patch_tile_acquire_secondary(object->draw.secondary_tile):
  ssx3_patch_tile_acquire_primary(model->descriptor.primary_tile);
 if(!colors){ssx3_patch_tile_release(primary);return ENODATA;}
 int error=0;struct ssx3_grid_object_quad result;
 for(unsigned i=0;i<4;i++){
  size_t index=(size_t)model->descriptor.first_vertex+strip->indices[i];
  size_t color_index=(object->draw.variant>=0?(size_t)object->draw.variant:(size_t)model->descriptor.first_vertex)+strip->indices[i];
  if(index>=primary->tile.position_count||index>=primary->tile.texcoord_count||color_index>=colors->tile.normal_color_count||
     !primary->source_positions||!primary->source_texcoords||!colors->source_colors){error=ERANGE;break;}
  for(unsigned k=0;k<3;k++)result.position[i][k]=component(primary->source_positions[index][k],32768.0f,model->descriptor.scale[k]);
  for(unsigned k=0;k<2;k++)result.uv[i][k]=divided(primary->source_texcoords[index][k],4096.0f);
  uint32_t color=colors->source_colors[color_index];
  for(unsigned k=0;k<4;k++)result.color[i][k]=divided((int32_t)((color>>(24-8*k))&255u),128.0f);
 }
 ssx3_patch_tile_release(colors);ssx3_patch_tile_release(primary);
 if(!error)*out=result;return error;
}
