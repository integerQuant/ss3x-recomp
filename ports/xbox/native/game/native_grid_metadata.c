#include "native_grid_metadata.h"
#include "native_grid_world.h"
#include "native_grid_descriptor.h"
#include "native_grid_record12.h"
#include "native_world_section_map.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(unsigned)p[1]<<8);}
static size_t positive(uint32_t value){int32_t v;memcpy(&v,&value,4);return v>0?(size_t)v:0;}
static int span(size_t size,size_t at,size_t count,size_t width)
{return at<=size&&(!width||count<=(size-at)/width);}
static int pointers(struct ssx3_grid_metadata *m,size_t count,size_t table,size_t stride,size_t value_at,size_t base,const unsigned char ***out)
{
 if(!span(m->size,table,count,stride))return EINVAL;
 if(!count){*out=NULL;return 0;}
 if(count>SIZE_MAX/sizeof **out)return EOVERFLOW;
 const unsigned char **list=calloc(count,sizeof *list);if(!list)return ENOMEM;
 for(size_t i=0;i<count;i++){
  size_t at=table+i*stride+value_at;uint32_t off=u32(m->bytes+at);
  if(base>m->size||off>m->size-base){free(list);return EINVAL;}
  list[i]=m->bytes+base+off;
 }
 *out=list;return 0;
}
static void *slot(struct ssx3_grid_world *world,unsigned kind,uint32_t selector)
{
 unsigned category=(uint8_t)selector;size_t index=selector>>8;
 struct ssx3_world_resource_collection *c=category==255?world->shared:
  (category<world->category_count?world->categories[category]:NULL);
 if(!c||kind>=SSX3_WORLD_RESOURCE_TYPES||index>=c->count[kind]||!c->slots[kind])return NULL;
 return c->slots[kind][index].object;
}
int ssx3_grid_metadata_open(struct ssx3_grid_metadata *m,struct ssx3_grid_world *world,
 unsigned category,const struct ssx3_grid_descriptor *descriptor,const void *data,size_t size)
{
 if(!m||m->bytes||!world||!world->world||!descriptor||!data||category>=world->category_count)return EINVAL;
 const unsigned char *input=data;
 if(size<2)return EINVAL;
 if(input[0]!=0||input[1]!=0x10)return ENODATA;
 if(size<16)return EINVAL;
 if(u32(input+0x0c)!=descriptor->identity)return ENODATA;
 if(size<0x5c)return EINVAL;
 m->bytes=malloc(size);if(!m->bytes)return ENOMEM;memcpy(m->bytes,data,size);
 m->size=size;m->world=world;m->category=category;
 m->table14_count=positive(u32(m->bytes+0x10));m->table1c_count=positive(u32(m->bytes+0x18));m->table34_count=positive(u32(m->bytes+0x30));
 size_t a=u32(m->bytes+0x14),b=u32(m->bytes+0x1c),c=u32(m->bytes+0x34);
 if(a>size||b>size||c>size){m->failure=EINVAL;return m->failure;}
 m->table14=m->bytes+a;m->table34=m->bytes+c;
 if(!span(size,b,m->table1c_count,24)||m->table1c_count>SIZE_MAX/sizeof *m->table1c){m->failure=EINVAL;return m->failure;}
 m->table1c=m->table1c_count?malloc(m->table1c_count*sizeof *m->table1c):NULL;
 if(m->table1c_count&&!m->table1c){m->failure=ENOMEM;return m->failure;}
 for(size_t i=0;i<m->table1c_count;i++)for(unsigned lane=0;lane<6;lane++)
  m->table1c[i].lanes[lane]=u32(m->bytes+b+i*24+lane*4);
 size_t nodes=positive(u32(m->bytes+0x4c)),objects=positive(u32(m->bytes+0x44)),paths=positive(u32(m->bytes+0x54));
 size_t node_base=u32(m->bytes+0x40),node_table=u32(m->bytes+0x50);
 m->objects_offset=u32(m->bytes+0x48);m->paths_offset=u32(m->bytes+0x58);
 if(!span(size,node_table,nodes,4)||!span(size,m->objects_offset,objects,2)||
    !span(size,m->paths_offset,paths,4)||nodes>SIZE_MAX/sizeof *m->nodes){m->failure=EINVAL;return m->failure;}
 m->nodes=nodes?calloc(nodes,sizeof *m->nodes):NULL;if(nodes&&!m->nodes){m->failure=ENOMEM;return m->failure;}
 m->node_count=nodes;m->object_count=objects;m->path_count=paths;
 for(size_t i=0;i<nodes;i++){
  uint32_t off=u32(m->bytes+node_table+i*4);
  if(node_base>size||off>size-node_base||!span(size,node_base+off,1,16)){m->failure=EINVAL;return m->failure;}
  const unsigned char *p=m->bytes+node_base+off;
  m->nodes[i].source=p;m->nodes[i].material.kind=u32(p);m->nodes[i].material.flags=u32(p+4);m->nodes[i].material.selection=u32(p+8);m->nodes[i].selector=u32(p+12);
  if(m->nodes[i].material.selection!=UINT32_MAX&&
     (m->nodes[i].material.selection>>8)>=m->table1c_count){m->failure=EINVAL;return m->failure;}
 }
 int e;m->table3c_count=positive(u32(m->bytes+0x38));m->table24_count=positive(u32(m->bytes+0x20));m->table2c_count=positive(u32(m->bytes+0x28));
 e=pointers(m,m->table3c_count,u32(m->bytes+0x3c),4,0,0,&m->table3c);
 if(!e)e=pointers(m,m->table24_count,u32(m->bytes+0x24),0x54,8,0,&m->table24);
 if(!e)e=pointers(m,m->table2c_count,u32(m->bytes+0x2c),0x40,8,0,&m->table2c);
 if(e){m->failure=e;return e;}
 m->phase=1;return 0;
}
/* The serialized material has one twelve-byte row per actual model part.
 * 1ED050 consumes its signed override at row+10. Admit the producer's model
 * span at this real ownership transfer, before any collision consumer runs.
 * Shared materials may be bound to another model with a longer part span;
 * Source serializes these transfers and no operation loans the array here. */
static int material_parts(struct ssx3_grid_metadata *m,struct ssx3_grid_metadata_node *node,size_t count)
{
 struct ssx3_grid_material_state *material=&node->material;
 if(count<=material->part_count)return 0;
 size_t at=(size_t)(node->source-m->bytes);
 if(at>m->size||m->size-at<16||!span(m->size,at+16,count,12)||count>SIZE_MAX/sizeof(struct ssx3_grid_material_part))return EINVAL;
 struct ssx3_grid_material_part *values=malloc(count*sizeof *values);if(!values)return ENOMEM;
 for(size_t i=0;i<count;i++){
  uint32_t bits=u32(m->bytes+at+0x10+i*12);memcpy(&values[i].factor,&bits,sizeof bits);
  bits=u32(m->bytes+at+0x14+i*12);memcpy(&values[i].response,&bits,sizeof bits);
  values[i].flags=u32(m->bytes+at+0x18+i*12);
 }
 free(material->parts);material->parts=values;
 material->part_count=count;return 0;
}
int ssx3_grid_metadata_apply(struct ssx3_grid_metadata *m,struct ssx3_world_section_maps *maps,int reset_maps)
{
 if(!m||!m->world)return EINVAL;if(m->failure)return m->failure;if(!m->phase)return EINVAL;
 while(m->phase==1&&m->object_index<m->object_count){
  size_t i=m->object_index;uint16_t node=u16(m->bytes+m->objects_offset+i*2);
  if(i>0xffffffu||node>=m->node_count){m->failure=EINVAL;return m->failure;}
  struct ssx3_grid_object *object=slot(m->world,3,((uint32_t)i<<8)|m->category);
  if(!object||!object->model){m->failure=ENODEV;return m->failure;}
  int32_t count=object->model->model.part_count;
  int e=material_parts(m,&m->nodes[node],count>0?(size_t)count:0);
  if(e){m->failure=e;return e;}
  if(!ssx3_grid_object_set_material(object,&m->nodes[node].material)){m->failure=ENODEV;return m->failure;}
  ++m->object_index;
 }
 if(m->phase==1)m->phase=2;
 while(m->phase==2&&m->node_index<m->node_count){
  struct ssx3_grid_metadata_node *n=&m->nodes[m->node_index];
  if(n->material.kind==1||n->material.kind==3){
   n->definition=slot(m->world,12,n->selector);n->material.definition=n->definition;
   if(n->definition){if(n->definition->metadata_readers==SIZE_MAX){m->failure=EOVERFLOW;return m->failure;}++n->definition->metadata_readers;}
  }
  ++m->node_index;
 }
 if(m->phase==2)m->phase=3;
 while(m->phase==3&&m->path_index<m->path_count){
  size_t i=m->path_index;if(i>0xffffffu){m->failure=EINVAL;return m->failure;}
  struct ssx3_grid_path *path=slot(m->world,8,((uint32_t)i<<8)|m->category);
  if(!path){m->failure=ENODEV;return m->failure;}
  uint32_t packed=u32(m->bytes+m->paths_offset+i*4);int16_t hi=(int16_t)(packed>>16),lo=(int16_t)packed;
  path->metadata_high=hi;path->metadata_packed=(int32_t)((uint32_t)(uint16_t)lo<<16|(uint16_t)lo);
  ++m->path_index;
 }
 if(m->phase==3)m->phase=4;
 if(m->phase==4){
  if(reset_maps){if(!maps||m->category>=50){m->failure=EINVAL;return m->failure;}
   m->reset_attempted=1;int e=ssx3_world_section_maps_reset(maps,m->category);if(e){m->failure=e;return e;}}
  m->phase=5;
 }
 return 0;
}
uint32_t ssx3_grid_metadata_select(const struct ssx3_grid_metadata *m,
 const struct ssx3_grid_object *object,unsigned lane)
{
 if(!object->material||!m||!m->bytes||object->material->selection==UINT32_MAX)return UINT32_MAX;
 return m->table1c[object->material->selection>>8].lanes[lane];
}
int ssx3_grid_metadata_script_retain(struct ssx3_grid_metadata *m)
{if(!m||m->script_references==SIZE_MAX)return 0;++m->script_references;return 1;}
void ssx3_grid_metadata_script_release(struct ssx3_grid_metadata *m)
{if(m&&m->script_references)--m->script_references;}
int ssx3_grid_metadata_close(struct ssx3_grid_metadata *m)
{
 if(!m||m->script_references)return 0;
 for(size_t i=0;i<m->node_count;i++)if(m->nodes[i].material.object_references)return 0;
 for(size_t i=0;i<m->node_index;i++)if(m->nodes[i].definition){
  struct ssx3_grid_record12 *record=m->nodes[i].definition;
  --record->metadata_readers;
  if(!record->metadata_readers&&!record->published){ssx3_grid_record12_close(record);free(record);}
 }
 for(size_t i=0;i<m->node_count;i++)ssx3_grid_material_state_close(&m->nodes[i].material);
 free(m->nodes);free(m->table1c);free(m->table3c);free(m->table24);free(m->table2c);free(m->bytes);memset(m,0,sizeof *m);return 1;
}
