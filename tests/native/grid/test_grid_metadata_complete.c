#include "grid/resources/descriptor.h"
#include "grid/resources/metadata_parent.h"
#include "gameplay/world/world_section_map.h"
#include "rendering/startup/process.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
/* Component inputs use unmodified real BAM metadata. The 566 object and29
 * path slots are independent native instances of two real record templates;
 * this tests complete metadata effects, never full-world content or drawing. */
int ssx3_test_grid_metadata_complete(struct ssx3_renderer_process *process,
 const void *xdb,size_t xdb_size,const void *material,size_t material_size,
 const void *model,size_t model_size,const void *object,size_t object_size,
 const void *path,size_t path_size,const void *record12,size_t record12_size,
 const void *metadata,size_t metadata_size)
{
 struct ssx3_grid_descriptor descriptor={0};struct ssx3_grid_world world={0};
 struct ssx3_grid_world_load load={0};struct ssx3_grid_metadata_parent parent={0};
 struct ssx3_world_section_maps maps={0};struct ssx3_world_section_map *old=NULL;
 struct ssx3_grid_backend_context backend={0};int error=EIO;
 const char *stage="complete metadata owner admission";
 if(!process||!process->world||!ssx3_grid_descriptor_decode(&descriptor,xdb,xdb_size))return EINVAL;
 ssx3_grid_backend_context_initialize(&backend);
 if(descriptor.section_count<=1||descriptor.group_count<=2||
    descriptor.sections[1].resource_counts[3]!=566||descriptor.sections[1].resource_counts[8]!=29||
    !ssx3_grid_world_open_descriptor(&world,process->world,&descriptor)||
    !ssx3_grid_world_bind_backend(&world,&backend)||
    ssx3_grid_metadata_parent_open(&parent,&world,&descriptor,&maps)||
    ssx3_grid_metadata_parent_resize(&parent,descriptor.section_count)||
    !ssx3_grid_world_bind_metadata_parent(&world,&parent)||
    !ssx3_grid_world_open_category(&world,1,descriptor.sections[1].resource_counts)||
    !ssx3_grid_world_open_group(&world,0,descriptor.groups[0].records)||
    !ssx3_grid_world_open_group(&world,1,descriptor.groups[1].records)||
    !ssx3_grid_world_open_group(&world,2,descriptor.groups[2].records)||
    !ssx3_grid_world_load(&world,&load,0,0,1,material,material_size,0)||
    !ssx3_grid_world_load(&world,&load,1,2,1,model,model_size,0)||
    !ssx3_grid_world_load(&world,&load,1,12,1,record12,record12_size,0))goto done;
 for(uint32_t i=0;i<566;i++)if(!ssx3_grid_world_load(&world,&load,2,3,i*256u+1,object,object_size,0))goto done;
 for(uint32_t i=0;i<29;i++)if(!ssx3_grid_world_load(&world,&load,2,8,i*256u+1,path,path_size,0))goto done;
 /* Actual shared-map values hold nested maps. A native external reference
  * keeps the displaced map alive until its last real owner releases it. */
 if(ssx3_world_section_maps_reset(&maps,1)||ssx3_world_section_maps_reset(&maps,2)||
    !ssx3_world_section_map_retain(maps.slots[1]->map))goto done;
 old=maps.slots[1]->map;
 if(!ssx3_world_section_map_retain(maps.slots[2]->map))goto done;
 old->buckets[63].value.type=4;old->buckets[63].value.value.map=maps.slots[2]->map;
 struct ssx3_world_map_bucket *chain=calloc(1,sizeof *chain);if(!chain)goto done;
 old->buckets[0].next=chain;
 if(!ssx3_world_section_map_retain(maps.slots[2]->map))goto done;
 chain->key.type=4;chain->key.value.map=maps.slots[2]->map;
 stage="real metadata publication and map replacement";
 if(!ssx3_grid_world_load(&world,&load,2,16,1,metadata,metadata_size,0))goto done;
 struct ssx3_grid_metadata *m=parent.slots[1].value;
 if(!m||parent.slots[1].state!=3||m->phase!=5||m->object_index!=566||m->node_index!=217||m->path_index!=29||
    !maps.slots[1]||maps.slots[1]->map==old||maps.slots[1]->map->mask!=63||
    old->references!=1||maps.slots[2]->map->references!=3)goto done;
 ssx3_world_section_map_release(&old);
 if(maps.slots[2]->map->references!=1)goto done;
 stage="native metadata selection consumer";
 struct ssx3_grid_object *first=world.categories[1]->slots[3][0].object;
 struct ssx3_grid_object *last=world.categories[1]->slots[3][565].object;
 struct ssx3_grid_path *first_path=world.categories[1]->slots[8][0].object;
 if(first->material!=&m->nodes[0].material||last->material!=&m->nodes[22].material||
    first_path->metadata_high!=9||first_path->metadata_packed!=0x00030003)goto done;
 for(unsigned lane=0;lane<6;lane++){
  uint32_t selected=0;
  if(ssx3_grid_metadata_parent_select(&parent,first,lane,&selected)||
     selected!=(lane==1?13569u:UINT32_MAX))goto done;
 }
 if(ssx3_grid_metadata_parent_close(&parent)!=EBUSY)goto done;
 error=0;
done:
 if(error)fprintf(stderr,"grid complete metadata fixture: stage=%s error=%d\n",stage,error);
 if(world.world){int retired_error=0;
  if(!ssx3_grid_world_load_close(&world,&load)||!ssx3_grid_world_retire_group(&world,2)||
     !ssx3_grid_world_retire_group(&world,1)||!ssx3_grid_world_retire_group(&world,0)||
     !ssx3_grid_world_close(&world,&retired_error)||retired_error){fprintf(stderr,"grid complete metadata retained world\n");abort();}}
 if(parent.world&&ssx3_grid_metadata_parent_close(&parent)){fprintf(stderr,"grid complete metadata retained parent\n");abort();}
 ssx3_world_section_map_release(&old);ssx3_world_section_maps_close(&maps);
 ssx3_grid_descriptor_close(&descriptor);return error;
}
