#include "physics/player_ground_probe.h"
#include "physics/player_rail_owner.h"
#include "grid/grid_object.h"
#include "rendering/renderer_owner.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>
/* 1DA0C0 searches each real precomputed segment, then resolves the part
 * selector against the bound object's live material owner. */
int ssx3_player_nearby_rail_nearest(const struct ssx3_scene_spatial_item *item,
 const struct ssx3_render_world *world,const float low[4],const float high[4],
 const float center[4],unsigned filter,float *best,int *found,
 struct ssx3_player_ground_contact *out)
{
 if(!item||!world||!low||!high||!center||!best||!found||!out)return EINVAL;
 const struct ssx3_player_rail *rail=(const void *)((const char *)item - offsetof(struct ssx3_player_rail,spatial));
 if(rail->retiring)return EBUSY;
 if(!(rail->flags&filter))return 0;
 if(!rail->object||!rail->curves||!rail->nodes)return ENODATA;
 for(size_t i=0;i+1<rail->count;i++){
  int changed=0;int e=ssx3_player_curve_nearest(rail->curves[i],center,
   world->normalization_refinement,world->normalization_half,best,found,out,&changed);
  if(e)return e;
  if(changed){
   int32_t part=rail->nodes[i].material_part,index=part<1?0:part;
   const struct ssx3_grid_material_state *material=rail->object->material;
   if(!material||!material->parts||(size_t)index>=material->part_count)return ENODATA;
   int surface=ssx3_grid_material_surface(&material->parts[index]);
   memcpy(out->auxiliary0,world->zero_vector,16);memcpy(out->auxiliary1,world->zero_vector,16);out->kind=2;
   out->surface_index=surface==-1?0:surface;out->object=rail->object;out->path=NULL;
   out->material_part=part;out->segment=(int32_t)i;
  }
 }
 return 0;
}
