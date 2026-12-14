#include "scene/spatial/spatial_query.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>

static int32_t signed_bits(uint32_t bits)
{int32_t value;memcpy(&value,&bits,sizeof value);return value;}
static int32_t sar(int32_t value,unsigned shift)
{
 uint32_t bits;memcpy(&bits,&value,sizeof bits);shift&=31u;
 if(!shift)return value;
 uint32_t result=bits>>shift;
 if(bits&0x80000000u)result|=~0u<<(32u-shift);
 return signed_bits(result);
}
static int32_t plus_one(int32_t value)
{uint32_t bits;memcpy(&bits,&value,sizeof bits);return signed_bits(bits+1u);}
static float cell_scale(int32_t level)
{uint32_t bits=((uint32_t)level+127u)<<23;float value;memcpy(&value,&bits,sizeof value);return value;}
static int contains_box(const struct ssx3_scene_spatial_cell *cell,const struct ssx3_scene_spatial_box *box)
{
 const float overlap=0x1.99999ap-3f,scale=cell_scale(cell->level);
 int32_t coordinate[3]={cell->x,cell->y,cell->z};
 for(unsigned i=0;i<3;i++) {
  float c=ssx3_native_original_i32_f32(coordinate[i]);
  double edge=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_memory_extended(
   ssx3_native_pc24_load_extended(c),overlap),scale);
  enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(edge,ssx3_native_pc24_load_extended(box->minimum[i]));
  if(order==SSX3_NUM_GREATER||order==SSX3_NUM_UNORDERED)return 0;
 }
 for(unsigned i=0;i<3;i++) {
  float c=ssx3_native_original_i32_f32(plus_one(coordinate[i]));
  double edge=ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_memory_extended(
   ssx3_native_pc24_load_extended(c),overlap),scale);
  enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(edge,ssx3_native_pc24_load_extended(box->maximum[i]));
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)return 0;
 }
 return 1;
}
static int finite_bits(float value)
{uint32_t bits;memcpy(&bits,&value,sizeof bits);return (bits&0x7f800000u)!=0x7f800000u;}
/* 1F7A50. The native asset boundary admits finite, ordered bounds; source
 * exceptional boxes that cannot reach a finite containing cell fail here. */
static int box_cell(const struct ssx3_scene_spatial_box *box,struct ssx3_scene_spatial_cell *cell)
{
 for(unsigned i=0;i<3;i++)if(!finite_bits(box->minimum[i])||!finite_bits(box->maximum[i])||
    box->minimum[i]>box->maximum[i])return 0;
 __m128 low=_mm_loadu_ps(box->minimum),high=_mm_loadu_ps(box->maximum);
 __m128 difference=_mm_sub_ps(high,low);float width[4],center[4];
 _mm_storeu_ps(width,difference);
 enum ssx3_numeric_order xy=ssx3_native_original_compare_f32(width[0],width[1]);
 _mm_storeu_ps(center,_mm_add_ps(low,_mm_mul_ps(difference,_mm_set1_ps(0.5f))));
 float widest=xy==SSX3_NUM_LESS?width[1]:width[0];
 if(ssx3_native_original_compare_f32(widest,width[2])==SSX3_NUM_LESS)widest=width[2];
 float scaled=ssx3_native_original_mul_f32(widest,0x1.6db6dcp-1f);
 uint32_t bits;memcpy(&bits,&scaled,sizeof bits);
 int32_t level=(int32_t)((bits>>23)&255u)-127;if(level<11)level=11;
 if(level>126)return 0;
 float scale=cell_scale(level);
 cell->level=level;
 cell->x=ssx3_native_original_floor_i32_f32(ssx3_native_original_div_f32(center[0],scale));
 cell->y=ssx3_native_original_floor_i32_f32(ssx3_native_original_div_f32(center[1],scale));
 cell->z=ssx3_native_original_floor_i32_f32(ssx3_native_original_div_f32(center[2],scale));
 while(!contains_box(cell,box)) {
  if(cell->level>=126)return 0;
  cell->level++;cell->x=sar(cell->x,1);cell->y=sar(cell->y,1);cell->z=sar(cell->z,1);
 }
 return 1;
}
static int ancestor(const struct ssx3_scene_spatial_cell *parent,const struct ssx3_scene_spatial_cell *child)
{
 int64_t difference=(int64_t)parent->level-child->level;
 if(difference<0)return 0;
 unsigned shift=(unsigned)difference&31u;
 return sar(child->x,shift)==parent->x&&sar(child->y,shift)==parent->y&&sar(child->z,shift)==parent->z;
}
static unsigned root_index(const struct ssx3_scene_spatial_cell *cell)
{return (cell->x<0?4u:0u)|(cell->y<0?2u:0u)|(cell->z<0?1u:0u);}
static int child_index(const struct ssx3_scene_spatial_cell *parent,const struct ssx3_scene_spatial_cell *child,unsigned *out)
{
 unsigned shift=(unsigned)(parent->level-child->level-1)&31u;
 uint32_t x=(uint32_t)sar(child->x,shift)-(uint32_t)parent->x*2u;
 uint32_t y=(uint32_t)sar(child->y,shift)-(uint32_t)parent->y*2u;
 uint32_t z=(uint32_t)sar(child->z,shift)-(uint32_t)parent->z*2u;
 if(x>1||y>1||z>1)return 0;*out=(x<<2)|(y<<1)|z;return 1;
}
static int empty_node(const struct ssx3_scene_spatial_node *node)
{
 for(unsigned i=0;i<8;i++)if(node->children[i])return 0;
 for(unsigned i=0;i<3;i++)if(node->items[i])return 0;
 return 1;
}
int ssx3_scene_spatial_insert(struct ssx3_scene_spatial_root roots[8],
 struct ssx3_scene_spatial_item *item,unsigned kind,const struct ssx3_scene_spatial_box *box)
{
 if(!roots||!item||!box||kind>=3)return 0;
 struct ssx3_scene_spatial_cell target;if(!box_cell(box,&target))return 0;
 struct ssx3_scene_spatial_root *root=&roots[root_index(&target)];
 if(!root->node) {
  root->node=calloc(1,sizeof *root->node);if(!root->node)return 0;
  root->cell=target;
 }
 while(!ancestor(&root->cell,&target)) {
  if(root->cell.level>=126)return 0;
  struct ssx3_scene_spatial_cell parent={root->cell.level+1,sar(root->cell.x,1),sar(root->cell.y,1),sar(root->cell.z,1)};
  unsigned index;if(!child_index(&parent,&root->cell,&index))return 0;
  struct ssx3_scene_spatial_node *node=calloc(1,sizeof *node);if(!node)return 0;
  node->children[index]=root->node;root->node=node;root->cell=parent;
 }
 struct ssx3_scene_spatial_node *node=root->node;
 struct ssx3_scene_spatial_cell current=root->cell;
 while(current.level!=target.level) {
  unsigned index;if(!child_index(&current,&target,&index))return 0;
  if(!node->children[index]) {
   node->children[index]=calloc(1,sizeof *node);if(!node->children[index])return 0;
  }
  node=node->children[index];current.level--;
  current.x=signed_bits((uint32_t)current.x*2u+((index>>2)&1u));
  current.y=signed_bits((uint32_t)current.y*2u+((index>>1)&1u));
  current.z=signed_bits((uint32_t)current.z*2u+(index&1u));
 }
 item->next=node->items[kind];item->previous=NULL;
 if(item->next)item->next->previous=item;
 node->items[kind]=item;return 1;
}
static int remove_item(struct ssx3_scene_spatial_node **slot,struct ssx3_scene_spatial_cell current,
 const struct ssx3_scene_spatial_cell *target,struct ssx3_scene_spatial_item *item,unsigned kind)
{
 struct ssx3_scene_spatial_node *node=*slot;if(!node)return 0;
 if(current.level==target->level) {
  if(item->previous)item->previous->next=item->next;
  else if(node->items[kind]==item)node->items[kind]=item->next;
  else return 0;
  if(item->next)item->next->previous=item->previous;
 } else {
  unsigned index;if(!child_index(&current,target,&index))return 0;
  current.level--;current.x=signed_bits((uint32_t)current.x*2u+((index>>2)&1u));
  current.y=signed_bits((uint32_t)current.y*2u+((index>>1)&1u));
  current.z=signed_bits((uint32_t)current.z*2u+(index&1u));
  if(!remove_item(&node->children[index],current,target,item,kind))return 0;
 }
 if(empty_node(node)){free(node);*slot=NULL;}
 return 1;
}
int ssx3_scene_spatial_remove(struct ssx3_scene_spatial_root roots[8],
 struct ssx3_scene_spatial_item *item,unsigned kind,const struct ssx3_scene_spatial_box *box)
{
 if(!roots||!item||!box||kind>=3)return 0;
 struct ssx3_scene_spatial_cell target;if(!box_cell(box,&target))return 0;
 struct ssx3_scene_spatial_root *root=&roots[root_index(&target)];
 if(!root->node||!ancestor(&root->cell,&target))return 0;
 return remove_item(&root->node,root->cell,&target,item,kind);
}

static struct ssx3_scene_spatial_cell child_cell(struct ssx3_scene_spatial_cell cell,unsigned index)
{
 cell.level--;cell.x=signed_bits((uint32_t)cell.x*2u+((index>>2)&1u));
 cell.y=signed_bits((uint32_t)cell.y*2u+((index>>1)&1u));
 cell.z=signed_bits((uint32_t)cell.z*2u+(index&1u));return cell;
}
static int insert_below(struct ssx3_scene_spatial_node *node,struct ssx3_scene_spatial_cell cell,
 const struct ssx3_scene_spatial_cell *target,struct ssx3_scene_spatial_item *item,unsigned kind)
{
 while(cell.level!=target->level){unsigned i;if(!child_index(&cell,target,&i))return 0;
  if(!node->children[i]){node->children[i]=calloc(1,sizeof *node);if(!node->children[i])return 0;}
  node=node->children[i];cell=child_cell(cell,i);
 }
 item->next=node->items[kind];item->previous=NULL;
 if(item->next)item->next->previous=item;node->items[kind]=item;return 1;
}
/* 1F7D80 retains the common branch while moving an item. This matters when
 * an allocation fails and for intrusive-list order at the shared ancestor. */
static int move_below(struct ssx3_scene_spatial_node *node,struct ssx3_scene_spatial_cell cell,
 const struct ssx3_scene_spatial_cell *old,const struct ssx3_scene_spatial_cell *next,
 struct ssx3_scene_spatial_item *item,unsigned kind,int *removed)
{
 if(cell.level==old->level){
  if(item->previous)item->previous->next=item->next;
  else if(node->items[kind]==item)node->items[kind]=item->next;else return 0;
  if(item->next)item->next->previous=item->previous;*removed=1;
  return insert_below(node,cell,next,item,kind);
 }
 unsigned old_index;if(!child_index(&cell,old,&old_index))return 0;
 if(cell.level==next->level){
  if(!remove_item(&node->children[old_index],child_cell(cell,old_index),old,item,kind))return 0;
  *removed=1;return insert_below(node,cell,next,item,kind);
 }
 unsigned next_index;if(!child_index(&cell,next,&next_index))return 0;
 if(old_index==next_index){if(!node->children[old_index])return 0;
  return move_below(node->children[old_index],child_cell(cell,old_index),old,next,item,kind,removed);}
 if(!remove_item(&node->children[old_index],child_cell(cell,old_index),old,item,kind))return 0;
 *removed=1;return insert_below(node,cell,next,item,kind);
}
/* 1F81C0: identical cells do nothing. Within a root 1F8140/1F7D80
 * preserve the real common branch; different roots use 1F7960/1F8000. */
int ssx3_scene_spatial_move(struct ssx3_scene_spatial_root roots[8],struct ssx3_scene_spatial_item *item,
 unsigned kind,const struct ssx3_scene_spatial_box *old_box,const struct ssx3_scene_spatial_box *new_box,int *removed)
{
 if(!roots||!item||!old_box||!new_box||!removed||kind>=3)return 0;*removed=0;
 struct ssx3_scene_spatial_cell old,next;if(!box_cell(old_box,&old)||!box_cell(new_box,&next))return 0;
 if(old.level==next.level&&old.x==next.x&&old.y==next.y&&old.z==next.z)return 1;
 if(root_index(&old)!=root_index(&next)){
  if(!ssx3_scene_spatial_remove(roots,item,kind,old_box))return 0;*removed=1;
  if(!ssx3_scene_spatial_insert(roots,item,kind,new_box))return 0;*removed=0;return 1;
 }
 struct ssx3_scene_spatial_root *root=&roots[root_index(&old)];
 if(!root->node||!ancestor(&root->cell,&old))return 0;
 if(!ancestor(&root->cell,&next)){
  if(!ssx3_scene_spatial_remove(roots,item,kind,old_box))return 0;*removed=1;
  if(!ssx3_scene_spatial_insert(roots,item,kind,new_box))return 0;*removed=0;return 1;
 }
 int ok=move_below(root->node,root->cell,&old,&next,item,kind,removed);if(ok)*removed=0;return ok;
}
