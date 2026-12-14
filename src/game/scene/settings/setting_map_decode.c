#include "scene/settings/setting_map_decode.h"
#include <stdlib.h>
#include <string.h>
static uint16_t word(const uint8_t *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
struct frame {uint32_t node;unsigned depth,child;};
void ssx3_scene_setting_map_close(struct ssx3_scene_setting_map_owner *o)
{
 free(o->nodes);memset(o,0,sizeof *o);
}
int ssx3_scene_setting_map_decode(struct ssx3_scene_setting_map_owner *o,
 const uint8_t *packed,size_t bytes,uint16_t root,float scale,
 float origin_x,float origin_y,int32_t outside_index)
{
 if(o->nodes || !packed || bytes==0 || bytes%8 || bytes/8>65536 || root>=bytes/8)return 0;
 size_t count=bytes/8;
 struct ssx3_scene_setting_map_node *nodes=calloc(count,sizeof *nodes);
 /* The coordinates provide 15 branching bits. Thereafter only child 0
  * can be visited, so validate states by node and remaining bit depth. */
 size_t states=count*16;
 unsigned char *color=calloc(states,1);
 struct frame *stack=malloc(states*sizeof *stack);
 if(!nodes||!color||!stack){free(nodes);free(color);free(stack);return 0;}
 for(size_t i=0;i<count;i++) {
  const uint8_t *raw=packed+i*8;nodes[i].branch=(raw[0]&1)!=0;
  if(nodes[i].branch) {
   for(unsigned j=0;j<4;j++) {
    size_t index=word(raw+j*2)>>1;
    nodes[i].value.child[j]=index<count?&nodes[index]:NULL;
   }
  } else {
   uint32_t value=(uint32_t)raw[4]|(uint32_t)raw[5]<<8|
    (uint32_t)raw[6]<<16|(uint32_t)raw[7]<<24;
   memcpy(&nodes[i].value.index,&value,sizeof value);
  }
 }
 size_t depth=1;stack[0]=(struct frame){root,0,0};color[(size_t)root*16]=1;
 while(depth) {
  struct frame *f=&stack[depth-1];
  size_t state=(size_t)f->node*16+f->depth;
  unsigned child_limit=f->depth<15?4:1;
  if(!nodes[f->node].branch||f->child==child_limit){color[state]=2;--depth;continue;}
  struct ssx3_scene_setting_map_node *child=nodes[f->node].value.child[f->child++];
  if(!child){free(nodes);free(color);free(stack);return 0;}
  size_t index=(size_t)(child-nodes);
  unsigned next_depth=f->depth<15?f->depth+1:15;
  size_t next_state=index*16+next_depth;
  if(color[next_state]==1){free(nodes);free(color);free(stack);return 0;}
  if(color[next_state]==0){color[next_state]=1;stack[depth++]=(struct frame){(uint32_t)index,next_depth,0};}
 }
 free(color);free(stack);
 o->nodes=nodes;o->count=count;o->map.root=&nodes[root];o->map.scale=scale;
 o->map.origin[0]=origin_x;o->map.origin[1]=origin_y;o->map.outside_index=outside_index;
 return 1;
}
