#include "scene/spatial/spatial_query.h"
#include "services/numeric/renderer_numeric.h"
#include <stdint.h>
#include <string.h>

/* The source uses wrapping 32-bit SHL/INC/DEC on cell coordinates. */
static int32_t offset(int32_t v, uint32_t mul, uint32_t add)
{
 uint32_t x; int32_t result;
 memcpy(&x,&v,sizeof x); x=x*mul+add; memcpy(&result,&x,sizeof result);
 return result;
}
void ssx3_scene_spatial_collect(struct ssx3_scene_spatial_output *out,
 const struct ssx3_scene_spatial_node *node)
{
 for (struct ssx3_scene_spatial_item *p=node->items[2];p;p=p->next)
  out->items[out->count++]=p;
 for (unsigned i=0;i<8;i++)
  if(node->children[i]) ssx3_scene_spatial_collect(out,node->children[i]);
}
/* 1F5190 uses strict ordered FCOMP tests, including unordered short circuit.
 * The node's own items precede all child traversal. */
void ssx3_scene_spatial_query_partial(struct ssx3_scene_spatial_output *out,
 const struct ssx3_scene_spatial_node *node,const struct ssx3_scene_spatial_cell *cell,
 const struct ssx3_scene_spatial_box *box)
{
 for(struct ssx3_scene_spatial_item *p=node->items[2];p;p=p->next)
  out->items[out->count++]=p;
 if(cell->level==11) return;
 struct ssx3_scene_spatial_cell child={offset(cell->level,1,UINT32_MAX),
  offset(cell->x,2,0),offset(cell->y,2,0),offset(cell->z,2,0)};
 uint32_t bits=((uint32_t)child.level+127u)<<23;
 float scale;memcpy(&scale,&bits,sizeof scale);
 const float overlap=0x1.99999ap-3f;
 float low[3][2],high[3][2];int intersects[3][2],contains[3][2];
 int32_t origin[3]={child.x,child.y,child.z};
 for(unsigned a=0;a<3;a++) {
  float c0=ssx3_native_original_i32_f32(origin[a]);
  low[a][0]=ssx3_native_original_sub_mul_f32(c0,overlap,scale);
  float c1=ssx3_native_original_i32_f32(offset(origin[a],1,1));
  high[a][0]=ssx3_native_original_add_mul_f32(c1,overlap,scale);
  intersects[a][0]=ssx3_native_original_compare_f32(box->minimum[a],high[a][0])==SSX3_NUM_LESS &&
   ssx3_native_original_compare_f32(low[a][0],box->maximum[a])==SSX3_NUM_LESS;
  low[a][1]=ssx3_native_original_sub_mul_f32(c1,overlap,scale);
  float c2=ssx3_native_original_i32_f32(offset(origin[a],1,2));
  high[a][1]=ssx3_native_original_add_mul_f32(c2,overlap,scale);
  intersects[a][1]=ssx3_native_original_compare_f32(box->minimum[a],high[a][1])==SSX3_NUM_LESS &&
   ssx3_native_original_compare_f32(low[a][1],box->maximum[a])==SSX3_NUM_LESS;
  if(!intersects[a][0]&&!intersects[a][1])return;
 }
 for(unsigned a=0;a<3;a++) for(unsigned j=0;j<2;j++)
  contains[a][j]=ssx3_native_original_compare_f32(box->minimum[a],low[a][j])==SSX3_NUM_LESS &&
   ssx3_native_original_compare_f32(high[a][j],box->maximum[a])==SSX3_NUM_LESS;
 static const unsigned order[8]={0,1,3,2,6,7,5,4};
 for(unsigned i=0;i<8;i++) {
  unsigned n=order[i],x=(n>>2)&1,y=(n>>1)&1,z=n&1;
  const struct ssx3_scene_spatial_node *next=node->children[n];
  if(!next||!intersects[0][x]||!intersects[1][y]||!intersects[2][z])continue;
  if(contains[0][x]&&contains[1][y]&&contains[2][z])
   ssx3_scene_spatial_collect(out,next);
  else {
   struct ssx3_scene_spatial_cell next_cell={child.level,offset(child.x,1,x),offset(child.y,1,y),offset(child.z,1,z)};
   ssx3_scene_spatial_query_partial(out,next,&next_cell,box);
  }
 }
}

/* Source 1F6B10 and 1F68A0 examine the eight live roots in array order. */
void ssx3_scene_spatial_query_roots(struct ssx3_scene_spatial_output *out,
 const struct ssx3_scene_spatial_root roots[8],const struct ssx3_scene_spatial_box *box)
{
 for(unsigned i=0;i<8;i++) {
  const struct ssx3_scene_spatial_node *node=roots[i].node;
  if(!node) continue;
  enum ssx3_scene_spatial_relation relation=ssx3_scene_spatial_classify(&roots[i].cell,box);
  if(relation==SSX3_SCENE_SPATIAL_INSIDE) ssx3_scene_spatial_collect(out,node);
  else if(relation==SSX3_SCENE_SPATIAL_PARTIAL)
   ssx3_scene_spatial_query_partial(out,node,&roots[i].cell,box);
 }
}
