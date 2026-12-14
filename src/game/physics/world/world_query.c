#include "physics/world/world_query.h"
#include "physics/world/world_patch_contact.h"
#include "physics/world/world_actor_contact.h"
#include "grid/world/collision_actor.h"
#include "rendering/renderer/grid_cache.h"
#include "grid/objects/object.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_player_world_query_initialize(struct ssx3_player_world_query *q,
 const struct ssx3_player_collision_body *body,struct ssx3_world_surface_cache *surfaces,
 const float zero[4],const float zero_direction[4])
{
 /* 1F7023 unconditionally clears the directional plane gate for this
  * query class. zero_direction is the actual two-sided normal-flip vector. */
 memset(q,0,sizeof *q);q->body=body;q->surfaces=surfaces;q->zero=zero;q->zero_direction=zero_direction;q->capacity=64;q->object_filter=2;
 int e=ssx3_player_collision_bounds(body,&q->bounds);if(e)return e;
 __m128 sum=_mm_add_ps(_mm_loadu_ps(q->bounds.minimum),_mm_loadu_ps(q->bounds.maximum));
 _mm_storeu_ps(q->center,_mm_mul_ps(sum,_mm_set1_ps(0.5f)));return 0;
}
int ssx3_player_world_actor_query_initialize(struct ssx3_player_world_query *q,struct ssx3_grid_collision_actor *actor,
 struct ssx3_world_surface_cache *surfaces,const float zero[4])
{
 if(!q||!actor||!surfaces||!zero)return EINVAL;memset(q,0,sizeof *q);
 q->collision_actor=actor;q->surfaces=surfaces;q->zero=zero;q->zero_direction=zero;q->capacity=64;q->object_filter=2;
 int e=ssx3_world_actor_bounds(actor,&q->bounds);if(e)return e;
 memcpy(q->center,actor->center,sizeof q->center);return 0;
}
/* 1F6FC0 copies the actual sphere tree, then 1F39C0 projects every sphere
 * into the object part's space and applies the reciprocal object scale. */
void ssx3_player_world_transform_body(struct ssx3_player_collision_body *out,
 const struct ssx3_player_collision_body *source,const float matrix[16],float scale)
{
 *out=*source;
 __m128 factors=_mm_set_ps(1.0f,scale,scale,scale);float projected[4];
 ssx3_native_project_vector(projected,out->root.center,matrix);
 _mm_storeu_ps(out->root.center,_mm_mul_ps(_mm_loadu_ps(projected),factors));
 out->root.radius=ssx3_native_original_mul_f32(scale,out->root.radius);
 for(int32_t i=0;i<out->count;i++){
  ssx3_native_project_vector(projected,out->parts[i].center,matrix);
  _mm_storeu_ps(out->parts[i].center,_mm_mul_ps(_mm_loadu_ps(projected),factors));
  out->parts[i].radius=ssx3_native_original_mul_f32(scale,out->parts[i].radius);
 }
}
/* 1F70D0 uses the transformed root sphere. Equality admits the box; an
 * unordered comparison declines, matching both original AH masks. */
int ssx3_player_world_body_overlaps_box(const struct ssx3_player_collision_body *body,
 const float minimum[3],const float maximum[3])
{
 float lo[4],hi[4];__m128 center=_mm_loadu_ps(body->root.center);
 __m128 radius=_mm_set_ps(0.0f,body->root.radius,body->root.radius,body->root.radius);
 _mm_storeu_ps(lo,_mm_sub_ps(center,radius));_mm_storeu_ps(hi,_mm_add_ps(center,radius));
 for(unsigned i=0;i<3;i++){
  enum ssx3_numeric_order a=ssx3_native_original_compare_f32(lo[i],maximum[i]);
  if(a==SSX3_NUM_GREATER||a==SSX3_NUM_UNORDERED)return 0;
  enum ssx3_numeric_order b=ssx3_native_original_compare_f32(hi[i],minimum[i]);
  if(b==SSX3_NUM_LESS||b==SSX3_NUM_UNORDERED)return 0;
 }
 return 1;
}
static int32_t wrap(int32_t v,uint32_t multiply,uint32_t add)
{uint32_t x;int32_t r;memcpy(&x,&v,4);x=x*multiply+add;memcpy(&r,&x,4);return r;}
static int contents(struct ssx3_player_world_query *q,const struct ssx3_scene_spatial_node *node)
{
 if(q->object_filter!=1)for(struct ssx3_scene_spatial_item *p=node->items[1];p;p=p->next){
  struct ssx3_renderer_grid_patch *patch=(void *)((char *)p-offsetof(struct ssx3_renderer_grid_patch,spatial));
  int e=q->collision_actor?ssx3_world_patch_actor_collect(q->surfaces,patch,q->collision_actor,&q->bounds,q->zero,q->records,q->capacity,&q->count,q->placement_hint):q->placement?ssx3_world_patch_placement_collect_hint(q->surfaces,patch,q->placement,&q->bounds,q->zero,q->records,64,&q->count,q->placement_hint):ssx3_world_patch_collect(q->surfaces,patch,q->body,&q->bounds,q->zero,q->records,64,&q->count);if(e)return e;
 }
 for(struct ssx3_scene_spatial_item *p=node->items[0];p;p=p->next){
  struct ssx3_grid_object *object=(void *)((char *)p-offsetof(struct ssx3_grid_object,spatial));
  int e=ssx3_world_object_collect(q,object);if(e)return e;
 }
 return 0;
}
static int full(struct ssx3_player_world_query *q,const struct ssx3_scene_spatial_node *node)
{
 int e=contents(q,node);if(e)return e;
 for(unsigned i=0;i<8;i++)if(node->children[i]&&(e=full(q,node->children[i])))return e;
 return 0;
}
static int partial(struct ssx3_player_world_query *q,const struct ssx3_scene_spatial_node *node,
 const struct ssx3_scene_spatial_cell *cell)
{
 int e=contents(q,node);if(e||cell->level==11)return e;
 struct ssx3_scene_spatial_cell child={wrap(cell->level,1,UINT32_MAX),wrap(cell->x,2,0),wrap(cell->y,2,0),wrap(cell->z,2,0)};
 uint32_t bits=((uint32_t)child.level+127u)<<23;float scale;memcpy(&scale,&bits,4);
 float lo[3][2],hi[3][2];int intersect[3][2],contains[3][2];int32_t origin[3]={child.x,child.y,child.z};
 for(unsigned a=0;a<3;a++){
  float c0=ssx3_native_original_i32_f32(origin[a]),c1=ssx3_native_original_i32_f32(wrap(origin[a],1,1));
  float c2=ssx3_native_original_i32_f32(wrap(origin[a],1,2));
  lo[a][0]=ssx3_native_original_sub_mul_f32(c0,0x1.99999ap-3f,scale);
  hi[a][0]=ssx3_native_original_add_mul_f32(c1,0x1.99999ap-3f,scale);
  lo[a][1]=ssx3_native_original_sub_mul_f32(c1,0x1.99999ap-3f,scale);
  hi[a][1]=ssx3_native_original_add_mul_f32(c2,0x1.99999ap-3f,scale);
  for(unsigned b=0;b<2;b++){
   intersect[a][b]=ssx3_native_original_compare_f32(q->bounds.minimum[a],hi[a][b])==SSX3_NUM_LESS&&ssx3_native_original_compare_f32(lo[a][b],q->bounds.maximum[a])==SSX3_NUM_LESS;
  }
  if(!intersect[a][0]&&!intersect[a][1])return 0;
 }
 for(unsigned a=0;a<3;a++)for(unsigned b=0;b<2;b++)
  contains[a][b]=ssx3_native_original_compare_f32(q->bounds.minimum[a],lo[a][b])==SSX3_NUM_LESS&&ssx3_native_original_compare_f32(hi[a][b],q->bounds.maximum[a])==SSX3_NUM_LESS;
 static const unsigned order[8]={0,1,3,2,6,7,5,4};
 for(unsigned i=0;i<8;i++){
  unsigned n=order[i];
  unsigned x=(n>>2)&1,y=(n>>1)&1,z=n&1;const struct ssx3_scene_spatial_node *next=node->children[n];
  if(!next||!intersect[0][x]||!intersect[1][y]||!intersect[2][z])continue;
  if(contains[0][x]&&contains[1][y]&&contains[2][z])e=full(q,next);
  else {struct ssx3_scene_spatial_cell next_cell={child.level,wrap(child.x,1,x),wrap(child.y,1,y),wrap(child.z,1,z)};e=partial(q,next,&next_cell);}
  if(e)return e;
 }
 return 0;
}
int ssx3_player_world_query_roots(struct ssx3_player_world_query *q,const struct ssx3_scene_spatial_root roots[8])
{
 if(!q||!roots||!q->capacity||q->capacity>128||q->count>q->capacity)return EINVAL;
 for(unsigned i=0;i<8;i++)if(roots[i].node){
  enum ssx3_scene_spatial_relation r=ssx3_scene_spatial_classify(&roots[i].cell,&q->bounds);int e=0;
  if(r==SSX3_SCENE_SPATIAL_INSIDE)e=full(q,roots[i].node);
  else if(r==SSX3_SCENE_SPATIAL_PARTIAL)e=partial(q,roots[i].node,&roots[i].cell);
  if(e)return e;
 }
 return 0;
}
