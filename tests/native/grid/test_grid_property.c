#include "grid/resources/descriptor.h"
#include "grid/resources/property.h"
#include "rendering/startup/process.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* All byte spans are the actual BAM records; groups only provide ordinary
 * fixture ownership and do not claim the full world has been published. */
int ssx3_test_grid_property(struct ssx3_renderer_process *process,const void *xdb,size_t xdb_size,
 const void *property,size_t property_size,const void *object1,size_t object1_size,
 const void *model1,size_t model1_size,const void *material1a,size_t material1a_size,
 const void *material1b,size_t material1b_size,const void *object2,size_t object2_size,
 const void *model2,size_t model2_size,const void *material2a,size_t material2a_size,
 const void *material2b,size_t material2b_size)
{
 if(!process||!process->world||!xdb||!property||!object1||!model1||!material1a||!material1b||
    !object2||!model2||!material2a||!material2b)return EINVAL;
 struct ssx3_grid_descriptor d={0};struct ssx3_grid_world w={0};struct ssx3_grid_world_load op={0};
 struct ssx3_grid_backend_context backend={0};struct ssx3_grid_property_caches caches={0};
 struct ssx3_scene_light_regions regions={0};int regions_open=0,error=0,retired_error=0;const char *stage="descriptor";
 if(!ssx3_grid_descriptor_decode(&d,xdb,xdb_size))return EINVAL;
 if(d.section_count<2||d.group_count<4){error=EINVAL;goto done;}
 ssx3_grid_backend_context_initialize(&backend);
 if(!ssx3_grid_world_open_descriptor(&w,process->world,&d)||!ssx3_grid_world_bind_backend(&w,&backend)||
    !ssx3_grid_world_bind_property_caches(&w,&caches)||
    !ssx3_grid_world_open_category(&w,1,d.sections[1].resource_counts)||
    !ssx3_grid_world_open_group(&w,0,d.groups[0].records)||!ssx3_grid_world_open_group(&w,1,d.groups[1].records)||
    !ssx3_grid_world_open_group(&w,2,d.groups[2].records)||!ssx3_grid_world_open_group(&w,3,d.groups[3].records)){error=EIO;goto done;}
 stage="real object and model owners";
 if(!ssx3_grid_world_load(&w,&op,0,0,0x601,material1a,material1a_size,0)||
    !ssx3_grid_world_load(&w,&op,0,0,0x701,material1b,material1b_size,0)||
    !ssx3_grid_world_load(&w,&op,0,0,0xf01,material2a,material2a_size,0)||
    !ssx3_grid_world_load(&w,&op,0,0,0x1001,material2b,material2b_size,0)||
    !ssx3_grid_world_load(&w,&op,1,2,0x3401,model1,model1_size,0)||
    !ssx3_grid_world_load(&w,&op,1,2,0x2a01,model2,model2_size,0)||
    !ssx3_grid_world_load(&w,&op,2,3,0x21301,object1,object1_size,0)||
    !ssx3_grid_world_load(&w,&op,2,3,0x1ee01,object2,object2_size,0)){error=EIO;goto done;}
 stage="actual property relocation";
 if(!ssx3_grid_world_load(&w,&op,3,13,1,property,property_size,0)){error=op.property_error?op.property_error:EIO;goto done;}
 struct ssx3_grid_property_record *r=w.categories[1]->slots[13][0].object;
 if(!r||r->count!=456||r->body_count!=18||!r->entries[119].registered||!r->entries[255].registered||
    r->entries[44].object||r->entries[119].object->property!=&r->entries[119]||
    r->entries[255].object->property!=&r->entries[255]){error=EIO;goto done;}
 uint32_t values[4];if(ssx3_grid_property_shape_values(r->entries[119].object,values)||values[0]!=55||values[1]){error=EIO;goto done;}
 struct ssx3_grid_property_entry *held=&r->entries[119];struct ssx3_grid_object *held_object=held->object;
 float pos[4];for(unsigned i=0;i<3;i++)pos[i]=(held->box.minimum[i]+held->box.maximum[i])*0.5f;pos[3]=1.0f;
 if(ssx3_grid_property_cache_update(&caches,0,w.spatial_owner,pos)||ssx3_grid_property_cache_update(&caches,1,w.spatial_owner,pos)){error=EIO;goto done;}
 for(unsigned k=0;k<2;k++){int present=0;for(size_t i=0;i<caches.count[k];i++)if(caches.entries[k][i]==held)present=1;
  if(!present){error=EIO;goto done;}}
 ssx3_scene_light_regions_initialize(&regions,w.spatial_owner);regions_open=1;
 struct ssx3_scene_light_region *region=&regions.slots[0];
 if(!region->query||!ssx3_scene_light_region_rebuild(region,pos)){error=EIO;goto done;}
 int found=0;for(int32_t i=0;i<region->query->all_count;i++)if(region->query->all[i]==&held->spatial)found=1;
 if(!found){error=EIO;goto done;}
 /* The original type-1 oriented branch uses two actual cross products;
  * this native unit input has identity axes, making all six results exact. */
 unsigned char oriented[48]={0};uint32_t one=1;memcpy(oriented,&one,4);
 const float coordinates[3]={10,20,30},half[3]={1,2,3},axis[3]={1,0,0};
 memcpy(oriented+8,coordinates,sizeof coordinates);memcpy(oriented+20,half,sizeof half);memcpy(oriented+32,axis,sizeof axis);
 float lo[3],hi[3];if(ssx3_grid_property_shape_bounds(oriented,sizeof oriented,lo,hi)||
    lo[0]!=9||lo[1]!=18||lo[2]!=27||hi[0]!=11||hi[1]!=22||hi[2]!=33||
    ssx3_grid_property_falloff(0,0.5f)!=0.75f||ssx3_grid_property_falloff(2,0.5f)!=0.5f){error=EIO;goto done;}
 stage="property retirement and query ownership";
 if(!ssx3_grid_world_retire_group(&w,3)||
    held_object->property!=held||ssx3_grid_property_shape_values(held_object,values)||values[0]!=55||
    caches.records){error=EIO;goto done;}
 for(unsigned k=0;k<2;k++)for(size_t i=0;i<caches.count[k];i++)if(caches.entries[k][i]==held){error=EIO;goto done;}
 if(!ssx3_grid_world_retire_group(&w,2)||!ssx3_scene_light_region_rebuild(region,pos)||
    caches.records){error=EIO;goto done;}
done:
 if(error)fprintf(stderr,"grid property fixture: stage=%s error=%d native=%d\n",stage,error,op.property_error);
 if(w.world&&!ssx3_grid_world_load_close(&w,&op))abort();
 if(regions_open)ssx3_scene_light_regions_close(&regions);
 if(w.world&&(!ssx3_grid_world_close(&w,&retired_error)||retired_error)){fprintf(stderr,"grid property fixture retained world %d\n",retired_error);abort();}
 if(ssx3_grid_property_caches_close(&caches)){fprintf(stderr,"grid property fixture retained caches\n");abort();}
 ssx3_grid_descriptor_close(&d);return error;
}
