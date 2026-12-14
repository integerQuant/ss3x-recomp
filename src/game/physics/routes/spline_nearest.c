#include "physics/routes/spline_nearest.h"
#include "physics/ground/ground_probe.h"
#include "grid/motion/path.h"
#include "rendering/renderer/matrix_math.h"
#include "rendering/renderer/owner.h"
#include <errno.h>
#include <string.h>
int ssx3_player_spline_nearest_transformed(struct ssx3_grid_path *path,
 struct ssx3_grid_object *object,int32_t part,const float transform[16],
 const struct ssx3_render_world *world,const float center[4],unsigned filter,
 float *best,int *found,struct ssx3_player_ground_contact *out)
{
 if(!path||!object||!transform||!world||!center||!best||!found||!out)return EINVAL;
 if(!((uint32_t)path->metadata_packed&filter))return 0;
 if(path->count&&!path->nodes)return ENODATA;
 const struct ssx3_grid_path_node *node=path->nodes;
 for(size_t i=0;i<path->count;i++){
  if(!node)return ENODATA;
  float matrix[16];memcpy(matrix,transform,sizeof matrix);
  ssx3_native_matrix_multiply(matrix,node->coefficients);
  int changed=0;int e=ssx3_player_curve_nearest(matrix,center,world->normalization_refinement,
   world->normalization_half,best,found,out,&changed);if(e)return e;
  if(changed){
   memcpy(out->auxiliary0,world->zero_vector,16);memcpy(out->auxiliary1,world->zero_vector,16);
   out->kind=2;out->surface_index=path->metadata_high;out->object=object;
   out->path=path;out->material_part=part;out->segment=-1;
  }
  node=node->next;
 }
 return 0;
}
