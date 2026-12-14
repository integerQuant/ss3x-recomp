#include "physics/ground/ground_probe.h"
#include "physics/contacts/nearby_query.h"
#include "grid/motion/path.h"
#include "rendering/renderer/owner.h"
#include "grid/motion/spline_instance.h"
#include <errno.h>
#include <stddef.h>
#include <xmmintrin.h>
int ssx3_player_nearby_rail_nearest(const struct ssx3_scene_spatial_item *,const struct ssx3_render_world *,const float [4],const float [4],const float [4],unsigned,float *,int *,struct ssx3_player_ground_contact *);
/* Static kind 1 paths and admitted class-4 kind 2 splines borrow their
 * actual World resources through this nearby owner; kind 3 uses the real rail owner. */
int ssx3_player_nearby_nearest_ground(const struct ssx3_player_nearby_query *q,
 const struct ssx3_render_world *world,const float center[4],float radius,unsigned filter,
 struct ssx3_player_ground_contact *out,int *found)
{
 if(!q||!q->scene||!world||!center||!out||!found)return EINVAL;
 int admission=ssx3_player_nearby_functional(q);if(admission)return admission;
 if(q->other_count<0)return ENODATA;
 __m128 c=_mm_loadu_ps(center),r=_mm_set_ps(0.0f,radius,radius,radius);
 float low[4],high[4];_mm_storeu_ps(low,_mm_sub_ps(c,r));_mm_storeu_ps(high,_mm_add_ps(c,r));
 int hit=0;float best=0;
 for(int32_t i=0;i<q->other_count;i++){
  const struct ssx3_scene_spatial_item *item=q->other[i];int e=0;
  if(item->kind==1){
   const struct ssx3_grid_path_node *node=(const void *)((const char *)item - offsetof(struct ssx3_grid_path_node,spatial));
   if(!node->owner)return ENODATA;
   if((unsigned)node->owner->metadata_packed&filter)
    e=ssx3_player_route_nearest(node,low,high,center,world->normalization_refinement,
      world->normalization_half,world->zero_vector,&best,&hit,out);
  }else if(item->kind==2)
   e=ssx3_player_nearby_spline_nearest(item,world,low,high,center,filter,&best,&hit,out);
  else if(item->kind==3)e=ssx3_player_nearby_rail_nearest(item,world,low,high,center,filter,&best,&hit,out);
  if(e)return e;
 }
 *found=hit;return 0;
}
