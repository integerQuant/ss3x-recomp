#include "grid/resources/descriptor.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include <limits.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int32_t i32(const unsigned char *p)
{uint32_t bits=u32(p);int32_t value;memcpy(&value,&bits,4);return value;}
static int16_t i16(const unsigned char *p)
{uint16_t bits=(uint16_t)(p[0]|(unsigned)p[1]<<8);int16_t value;memcpy(&value,&bits,2);return value;}
static int span(size_t start,size_t count,size_t width,size_t size,size_t *end)
{if(start>size||count>(size-start)/width)return 0;*end=start+count*width;return 1;}
static int visit_node(const struct ssx3_grid_descriptor *d,size_t index,unsigned char *mark)
{
 if(mark[index]==1)return 0;if(mark[index]==2)return 1;mark[index]=1;
 const struct ssx3_grid_descriptor_node *n=&d->nodes[index];
 if(n->child&&!visit_node(d,(size_t)(n->child-d->nodes),mark))return 0;
 if(n->next&&!visit_node(d,(size_t)(n->next-d->nodes),mark))return 0;
 mark[index]=2;return 1;
}
void ssx3_grid_descriptor_close(struct ssx3_grid_descriptor *d)
{if(!d)return;free(d->sections);free(d->nodes);free(d->groups);memset(d,0,sizeof *d);}
int ssx3_grid_descriptor_decode(struct ssx3_grid_descriptor *d,const void *data,size_t size)
{
 if(!d||!data||size<0x50||d->sections||d->nodes||d->groups)return 0;
 const unsigned char *b=data;size_t sections=u32(b+8),nodes=u32(b+12),groups=u32(b+16);
 size_t section_end,node_start,node_end,group_end;
 if(sections>255||!span(0x50,sections,0x58,size,&section_end)||section_end>SIZE_MAX-15)return 0;
 node_start=(section_end+15)&~(size_t)15;
 if(!span(node_start,nodes,0x60,size,&node_end)||!span(node_end,groups,0x44,size,&group_end))return 0;
 struct ssx3_grid_descriptor t={0};
 if(sections&&!(t.sections=calloc(sections,sizeof *t.sections)))goto fail;
 if(nodes&&!(t.nodes=calloc(nodes,sizeof *t.nodes)))goto fail;
 if(groups&&!(t.groups=calloc(groups,sizeof *t.groups)))goto fail;
 t.section_count=sections;t.node_count=nodes;t.group_count=groups;t.identity=u32(b+4);
 for(unsigned k=0;k<SSX3_WORLD_RESOURCE_TYPES;k++){t.shared_counts[k]=i16(b+0x18+k*2);if(t.shared_counts[k]<0)goto fail;}
 for(size_t i=0;i<groups;i++){
  const unsigned char *p=b+node_end+i*0x44;
  t.groups[i].records=(uint16_t)(p[0]|(unsigned)p[1]<<8);
  t.groups[i].identifier=(uint16_t)(p[2]|(unsigned)p[3]<<8);t.groups[i].offset=i32(p+4);
 }
 for(size_t i=0;i<nodes;i++){
  const unsigned char *p=b+node_start+i*0x60;
  memcpy(t.nodes[i].minimum,p,16);memcpy(t.nodes[i].maximum,p+0x10,16);
  memcpy(t.nodes[i].child_plane,p+0x20,16);memcpy(t.nodes[i].next_plane,p+0x30,16);
  int32_t child=i32(p+0x50),next=i32(p+0x54),group=i32(p+0x58);
  if((child>=0&&(size_t)child>=nodes)||(next>=0&&(size_t)next>=nodes)||
     (group>=0&&(size_t)group>=groups))goto fail;
  t.nodes[i].child=child<0?NULL:&t.nodes[child];t.nodes[i].next=next<0?NULL:&t.nodes[next];
  t.nodes[i].group=group<0?NULL:&t.groups[group];
  if(t.nodes[i].group&&t.nodes[i].group->identifier>=groups)goto fail;
 }
 unsigned char *mark=nodes?calloc(nodes,1):NULL;
 if(nodes&&!mark)goto fail;
 for(size_t i=0;i<nodes;i++)if(!visit_node(&t,i,mark)){free(mark);goto fail;}
 free(mark);
 for(size_t i=0;i<sections;i++){
  const unsigned char *p=b+0x50+i*0x58;
  memcpy(t.sections[i].name,p,24);t.sections[i].group_index=i32(p+0x18);
  int32_t root=i32(p+0x1c);if(root<0||(size_t)root>=nodes)goto fail;
  t.sections[i].root=&t.nodes[root];
  for(unsigned k=0;k<SSX3_WORLD_RESOURCE_TYPES;k++){
   t.sections[i].resource_counts[k]=i16(p+0x20+k*2);
   if(t.sections[i].resource_counts[k]<0)goto fail;
  }
 }
 *d=t;return 1;
fail:ssx3_grid_descriptor_close(&t);return 0;
}
struct descriptor_unpublish_call {struct ssx3_grid_world *grid;struct ssx3_render_world *world;int detached;};
static void descriptor_unpublish_source(void *argument)
{
 struct descriptor_unpublish_call *call=argument;
 if(call->world->grid_scene!=&call->grid->scene)return;
 call->world->grid_scene=NULL;
 if(call->grid->owns_spatial_publication)call->world->scene_spatial=NULL;
 call->detached=1;
}
int ssx3_grid_world_open_descriptor_spatial(struct ssx3_grid_world *w,struct ssx3_render_world *world,
 const struct ssx3_grid_descriptor *d,struct ssx3_scene_spatial_owner *spatial)
{
 if(!w||!world||!d||!spatial)return 0;
 if(!ssx3_grid_world_open_borrowed_spatial(w,world,spatial,d->section_count,d->group_count))return 0;
 /* The source constructs shared slot counts now; section slots are opened
  * later at the actual per-section request, not eagerly at file decode. */
 if(ssx3_grid_world_open_shared(w,d->shared_counts))return 1;
 struct descriptor_unpublish_call call={.grid=w,.world=world};int native=0;
 int joined=1;if(world->renderer)joined=ssx3_renderer_source_call(world->renderer,descriptor_unpublish_source,&call,&native);
 else descriptor_unpublish_source(&call);
 if(!joined)w->source_error=native?native:EIO;
 /* If Source cannot detach, retain the World for its actual close owner. */
 if(!call.detached)return 0;
 --spatial->world_owners;free(w->categories);free(w->groups);
 int source_error=w->source_error;size_t query_owners=w->spatial.query_owners;uint32_t revision=w->spatial.revision;
 memset(w,0,sizeof *w);w->source_error=source_error;w->spatial.query_owners=query_owners;w->spatial.revision=revision;return 0;
}

int ssx3_grid_world_open_descriptor(struct ssx3_grid_world *w,struct ssx3_render_world *world,const struct ssx3_grid_descriptor *d)
{return w?ssx3_grid_world_open_descriptor_spatial(w,world,d,&w->spatial):0;}
