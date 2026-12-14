#include "physics/world/world_owner.h"
#include "physics/world/world_query.h"
#include "physics/triggers/placement_shape.h"
#include "gameplay/world/world.h"
#include "rendering/renderer/owner.h"
#include "grid/objects/object.h"
#include "rendering/renderer/grid_cache.h"
#include "physics/world/world_patch_contact.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static int32_t wrap(int32_t value,uint32_t factor,uint32_t add)
{uint32_t n;int32_t r;memcpy(&n,&value,4);n=n*factor+add;memcpy(&r,&n,4);return r;}
/* 1ECDE0 tests the input XY point, not the swept shape's Z bounds. Equality
 * and unordered comparisons follow the original FCOMP branches. */
static int intersects(const struct ssx3_scene_spatial_cell *cell,const float point[4])
{
 uint32_t bits=((uint32_t)cell->level+127u)<<23;float scale;memcpy(&scale,&bits,4);
 const int32_t axis[2]={cell->x,cell->y};
 for(unsigned i=0;i<2;i++){
  float low=ssx3_native_original_sub_mul_f32(ssx3_native_original_i32_f32(axis[i]),0x1.99999ap-3f,scale);
  if(ssx3_native_original_compare_f32(low,point[i])==SSX3_NUM_GREATER)return 0;
  float high=ssx3_native_original_add_mul_f32(ssx3_native_original_i32_f32(wrap(axis[i],1,1)),0x1.99999ap-3f,scale);
  if(ssx3_native_original_compare_f32(high,point[i])==SSX3_NUM_LESS)return 0;
 }
 return 1;
}
static int traverse(struct ssx3_player_world_query *q,const struct ssx3_scene_spatial_node *node,
 const struct ssx3_scene_spatial_cell *cell,const float point[4])
{
 if(!intersects(cell,point))return 0;
 /* 1EDF70 visits list 1 (patch) then list 0 (object). */
 for(struct ssx3_scene_spatial_item *p=node->items[1];p;p=p->next){
  struct ssx3_renderer_grid_patch *patch=(void *)((char *)p - offsetof(struct ssx3_renderer_grid_patch,spatial));
  int e=ssx3_world_patch_placement_collect(q->surfaces,patch,q->placement,&q->bounds,q->zero,q->records,64,&q->count);
  if(e)return e;
 }
 for(struct ssx3_scene_spatial_item *p=node->items[0];p;p=p->next){
  struct ssx3_grid_object *object=(void *)((char *)p - offsetof(struct ssx3_grid_object,spatial));
  int e=ssx3_world_object_collect(q,object);if(e)return e;
 }
 if(cell->level==11)return 0;
 struct ssx3_scene_spatial_cell child={wrap(cell->level,1,UINT32_MAX),wrap(cell->x,2,0),wrap(cell->y,2,0),wrap(cell->z,2,0)};
 static const unsigned order[8]={0,4,6,2,3,7,5,1};
 for(unsigned i=0;i<8;i++){
  unsigned n=order[i];if(!node->children[n])continue;
  struct ssx3_scene_spatial_cell c={child.level,wrap(child.x,1,(n>>2)&1),wrap(child.y,1,(n>>1)&1),wrap(child.z,1,n&1)};
  int e=traverse(q,node->children[n],&c,point);if(e)return e;
 }
 return 0;
}
static float absolute(float value)
{uint32_t bits;memcpy(&bits,&value,4);bits&=UINT32_C(0x7fffffff);memcpy(&value,&bits,4);return value;}
static int precedes(const struct ssx3_world_contact *a,const struct ssx3_world_contact *b)
{
 if(a->object)return !b->object||a->object->draw.lighting_subject.handle<b->object->draw.lighting_subject.handle;
 return !b->object&&a->patch->resource_key<b->patch->resource_key;
}
int ssx3_player_script_ground(struct ssx3_player_world_owner *owner,const float position[4],float *height,int *hit)
{
 if(!owner||!owner->world||!owner->world->render||!owner->surfaces.entries||!owner->surfaces.hash||!position||!height||!hit)return EINVAL;
 *hit=0;float low=ssx3_native_original_sub_f32(position[2],100000.0f);
 float high=ssx3_native_original_add_f32(position[2],100000.0f);
 double numerator=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(position[2]),20.0f);
 numerator=ssx3_native_pc24_sub_memory_extended(numerator,low);
 double denominator=ssx3_native_pc24_sub_extended(high,low);
 float t=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(numerator,denominator));
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(t,0.0f);
 if(order==SSX3_NUM_LESS)t=0.0f;
 else if(ssx3_native_original_compare_f32(t,1.0f)==SSX3_NUM_GREATER)t=1.0f;
 const float start[4]={position[0],position[1],low,1.0f},end[4]={position[0],position[1],high,1.0f};
 struct ssx3_player_placement_shape shape;int e=ssx3_player_placement_shape_init(&shape,start,end,t,2);if(e)return e;
 struct ssx3_player_world_query q={0};q.placement=&shape;q.surfaces=&owner->surfaces;q.capacity=64;q.object_filter=2;
 q.zero=owner->world->render->zero_vector;q.zero_direction=q.zero;
 memcpy(q.bounds.minimum,shape.minimum,sizeof q.bounds.minimum);memcpy(q.bounds.maximum,shape.maximum,sizeof q.bounds.maximum);
 memcpy(q.center,shape.center,sizeof q.center);
 for(unsigned i=0;i<8;i++)if(owner->world->spatial.roots[i].node){
  const struct ssx3_scene_spatial_root *r=&owner->world->spatial.roots[i];
  e=traverse(&q,r->node,&r->cell,position);if(e)return e;
 }
 if(!q.count)return 0;
 size_t chosen=0;float best=absolute(ssx3_native_original_sub_f32(q.records[0].point[2],position[2]));
 for(size_t i=1;i<q.count;i++){
  float v=absolute(ssx3_native_original_sub_f32(q.records[i].point[2],position[2]));
  enum ssx3_numeric_order c=ssx3_native_original_compare_f32(v,best);
  if(c==SSX3_NUM_LESS||(ssx3_native_float_equal(v,best)&&precedes(&q.records[i],&q.records[chosen])))
   {chosen=i;best=v;}
 }
 *height=q.records[chosen].point[2];*hit=1;return 0;
}
