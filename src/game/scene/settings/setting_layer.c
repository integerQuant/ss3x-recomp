#include "scene/settings/setting_layer.h"
#include <stdlib.h>
struct state {const struct ssx3_scene_setting_map_node *node;unsigned depth;};
static int valid_index(int32_t i,const struct ssx3_scene_setting_record *values,size_t count)
{return i==-1||(i>=0&&(size_t)i<count && values[i].valid);}
int ssx3_scene_setting_layer_admit(struct ssx3_scene_setting_layer *out,
 const struct ssx3_scene_setting_map_owner *owner,
 const struct ssx3_scene_setting_record *values,size_t count)
{
 if(!out||!owner||!owner->nodes||!owner->map.root||(!values && count) ||
    !valid_index(owner->map.outside_index,values,count))return 0;
 size_t states=owner->count*16;
 unsigned char *seen=calloc(states,1);
 struct state *stack=malloc(states*sizeof *stack);
 if(!seen||!stack){free(seen);free(stack);return 0;}
 size_t n=0;stack[n++]=(struct state){owner->map.root,0};
 seen[(size_t)(owner->map.root-owner->nodes)*16]=1;
 while(n) {
  struct state state=stack[--n];
  const struct ssx3_scene_setting_map_node *node=state.node;
  if(!node->branch) {
   if(!valid_index(node->value.index,values,count)){free(seen);free(stack);return 0;}
  } else for(unsigned i=0;i<(state.depth<15?4u:1u);i++) {
   const struct ssx3_scene_setting_map_node *child=node->value.child[i];
   unsigned next_depth=state.depth<15?state.depth+1:15;
   size_t index=(size_t)(child-owner->nodes)*16+next_depth;
   if(!seen[index]){seen[index]=1;stack[n++]=(struct state){child,next_depth};}
  }
 }
 free(seen);free(stack);
 out->map=&owner->map;out->values=values;out->present=1;
 return 1;
}
