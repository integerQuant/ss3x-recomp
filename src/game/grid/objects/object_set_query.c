#include "grid/objects/object_set_query.h"
#include "grid/objects/object.h"
#include "grid/resources/metadata_parent.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
struct query {
 const struct ssx3_scene_spatial_box *boxes;size_t box_count;
 const struct ssx3_grid_metadata_parent *metadata;
 struct ssx3_grid_object **out;size_t capacity,count;
};
static int32_t wrap(int32_t v,uint32_t multiplier,uint32_t add)
{uint32_t u;int32_t out;memcpy(&u,&v,4);u=u*multiplier+add;memcpy(&out,&u,4);return out;}
/* 1B3F0 rejects unordered comparisons, unlike the distinct 1F7740 query. */
static int overlaps(const struct ssx3_scene_spatial_cell *c,const struct ssx3_scene_spatial_box *b)
{
 uint32_t bits=((uint32_t)c->level+127u)<<23;float scale;memcpy(&scale,&bits,4);
 int32_t coord[3]={c->x,c->y,c->z};
 for(unsigned i=0;i<3;i++){
  double low=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_memory_extended(
   ssx3_native_pc24_load_extended(ssx3_native_original_i32_f32(coord[i])),0x1.99999ap-3f),scale);
  enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(low,ssx3_native_pc24_load_extended(b->maximum[i]));
  if(order==SSX3_NUM_GREATER||order==SSX3_NUM_UNORDERED)return 0;
 }
 for(unsigned i=0;i<3;i++){
  double high=ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_memory_extended(
   ssx3_native_pc24_load_extended(ssx3_native_original_i32_f32(wrap(coord[i],1,1))),0x1.99999ap-3f),scale);
  enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(high,ssx3_native_pc24_load_extended(b->minimum[i]));
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)return 0;
 }
 return 1;
}
static int add_objects(struct query *q,const struct ssx3_scene_spatial_node *node)
{
 for(struct ssx3_scene_spatial_item *p=node->items[0];p;p=p->next){
  struct ssx3_grid_object *o=(struct ssx3_grid_object *)p;
  if(!o->actor){
   unsigned category=(unsigned char)o->draw.lighting_subject.handle;
   if(category>=q->metadata->count||q->metadata->slots[category].state!=3)continue;
   uint32_t lane1,lane3;
   int e=ssx3_grid_metadata_parent_select(q->metadata,o,1,&lane1);if(e)return e;
   e=ssx3_grid_metadata_parent_select(q->metadata,o,3,&lane3);if(e)return e;
   if(lane1==UINT32_MAX&&lane3==UINT32_MAX)continue;
  }
  if(q->count==q->capacity)return EOVERFLOW;
  q->out[q->count++]=o;
 }
 return 0;
}
static int collect(struct query *q,const struct ssx3_scene_spatial_node *node)
{
 int e=add_objects(q,node);if(e)return e;
 for(unsigned i=0;i<8;i++)if(node->children[i]&&(e=collect(q,node->children[i])))return e;
 return 0;
}
static int visit(struct query *q,const struct ssx3_scene_spatial_node *node,const struct ssx3_scene_spatial_cell *cell)
{
 int hit=0;for(size_t i=0;i<q->box_count;i++)if(overlaps(cell,&q->boxes[i])){hit=1;break;}
 if(!hit)return 0;
 if(cell->level<=13)return collect(q,node);
 int e=add_objects(q,node);if(e)return e;
 struct ssx3_scene_spatial_cell child={wrap(cell->level,1,UINT32_MAX),wrap(cell->x,2,0),wrap(cell->y,2,0),wrap(cell->z,2,0)};
 static const unsigned order[8]={0,4,6,2,3,7,5,1};
 for(unsigned j=0;j<8;j++){unsigned i=order[j];if(node->children[i]){
  struct ssx3_scene_spatial_cell c={child.level,wrap(child.x,1,(i>>2)&1),wrap(child.y,1,(i>>1)&1),wrap(child.z,1,i&1)};
  if((e=visit(q,node->children[i],&c)))return e;
 }
 }
 return 0;
}
int ssx3_grid_object_set_query(const struct ssx3_scene_spatial_root roots[8],
 const struct ssx3_scene_spatial_box *boxes,size_t box_count,const struct ssx3_grid_metadata_parent *metadata,
 struct ssx3_grid_object **out,size_t capacity,size_t *count)
{
 if(!roots||(!boxes&&box_count)||!metadata||(!out&&capacity)||!count)return EINVAL;
 struct query q={boxes,box_count,metadata,out,capacity,0};
 for(unsigned i=0;i<8;i++)if(roots[i].node){int e=visit(&q,roots[i].node,&roots[i].cell);if(e)return e;}
 *count=q.count;return 0;
}
