#include "physics/triggers/course_trigger_query.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
/* Candidate 6C850/6BD70/6BFE0 traversal; pending Source comparison. */
static int32_t offset(int32_t v, uint32_t mul, uint32_t add)
{
 uint32_t x; int32_t result;
 memcpy(&x,&v,sizeof x); x=x*mul+add; memcpy(&result,&x,sizeof result);
 return result;
}
static int collect(ssx3_course_trigger_visit visit,void *context,
 const struct ssx3_scene_spatial_node *node)
{
 for (struct ssx3_scene_spatial_item *p=node->items[2];p;p=p->next)
  {int e=visit(context,p);if(e)return e;}
 for (unsigned i=0;i<8;i++)
  if(node->children[i]) {int e=collect(visit,context,node->children[i]);if(e)return e;}
 return 0;
}
/* 1F5190 uses strict ordered FCOMP tests, including unordered short circuit.
 * The node's own items precede all child traversal. */
static int partial(ssx3_course_trigger_visit visit,void *context,
 const struct ssx3_scene_spatial_node *node,const struct ssx3_scene_spatial_cell *cell,
 const struct ssx3_scene_spatial_box *box)
{
 for(struct ssx3_scene_spatial_item *p=node->items[2];p;p=p->next)
  {int e=visit(context,p);if(e)return e;}
 if(cell->level==11) return 0;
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
  if(!intersects[a][0]&&!intersects[a][1])return 0;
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
   {int e=collect(visit,context,next);if(e)return e;}
  else {
   struct ssx3_scene_spatial_cell next_cell={child.level,offset(child.x,1,x),offset(child.y,1,y),offset(child.z,1,z)};
   int e=partial(visit,context,next,&next_cell,box);if(e)return e;
  }
 }
 return 0;
}


int ssx3_course_trigger_query_roots(const struct ssx3_scene_spatial_root roots[8],
 const struct ssx3_scene_spatial_box *box,ssx3_course_trigger_visit visit,void *context)
{
 if(!roots||!box||!visit)return EINVAL;
 for(unsigned i=0;i<8;i++){
  const struct ssx3_scene_spatial_node *node=roots[i].node;if(!node)continue;
  enum ssx3_scene_spatial_relation relation=ssx3_scene_spatial_classify(&roots[i].cell,box);
  int e=0;if(relation==SSX3_SCENE_SPATIAL_INSIDE)e=collect(visit,context,node);
  else if(relation==SSX3_SCENE_SPATIAL_PARTIAL)e=partial(visit,context,node,&roots[i].cell,box);
  if(e)return e;
 }
 return 0;
}
