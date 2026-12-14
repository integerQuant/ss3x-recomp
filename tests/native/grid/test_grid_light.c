#include "grid/resources/descriptor.h"
#include "grid/world/world.h"
#include "grid/resources/light.h"
#include "rendering/startup/process.h"
#include "scene/mesh/owner.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int ssx3_test_grid_light(struct ssx3_renderer_process *process,
 const void *xdb,size_t xdb_size,const void *excluded,size_t excluded_size,
 const void *point,size_t point_size)
{
 struct ssx3_grid_descriptor descriptor={0};struct ssx3_grid_world grid={0};
 struct ssx3_grid_world_load load={0};struct ssx3_scene_light_regions regions={0};
 int error=EIO;const char *stage="light owner admission";
 if(!process||!process->world||!xdb||!excluded||!point||excluded_size!=102||point_size!=102)return EINVAL;
 if(!ssx3_grid_descriptor_decode(&descriptor,xdb,xdb_size))return EINVAL;
 if(descriptor.section_count<=1||descriptor.group_count<=2||descriptor.sections[1].resource_counts[6]<3||
    !ssx3_grid_world_open_descriptor(&grid,process->world,&descriptor)||
    !ssx3_grid_world_open_category(&grid,1,descriptor.sections[1].resource_counts)||
    !ssx3_grid_world_open_group(&grid,2,descriptor.groups[2].records))goto done;
 if(!ssx3_grid_world_load(&grid,&load,2,6,1,excluded,excluded_size,0)||
    !ssx3_grid_world_load(&grid,&load,2,6,513,point,point_size,0)||
    !ssx3_grid_world_load(&grid,&load,2,6,513,NULL,0,0))goto done;
 struct ssx3_grid_light *ignored=grid.categories[1]->slots[6][0].object;
 struct ssx3_grid_light *light=grid.categories[1]->slots[6][2].object;
 if(!ignored||ignored->registered||ignored->light.subtype!=3||ignored->light.spatial.kind!=1||
    !light||!light->registered||light->light.subtype!=2||light->light.spatial.kind!=6||
    grid.categories[1]->slots[6][2].references!=2)goto done;
 stage="actual light query and coefficients";
 ssx3_scene_light_regions_initialize(&regions,&grid.spatial);
 float position[4]={light->light.range.position[0]+100.0f,light->light.range.position[1],
  light->light.range.position[2],1.0f};
 struct ssx3_scene_light_region *region=&regions.slots[0];
 if(!region->query||!ssx3_scene_light_region_rebuild(region,position)||
    region->query->all_count!=1||region->query->all[0]!=&light->light.spatial||
    light->lifetime.references!=2)goto done;
 struct ssx3_quadratic_lighting before={0},after={0};
 ssx3_scene_light_region_apply(&before,region,position);
 if(!isfinite(before.constant[0])||before.constant[0]==0.0f)goto done;
 stage="removed light held by cached query";
 uint32_t revision=grid.spatial.revision;
 if(!ssx3_grid_world_retire_group(&grid,2)||light->registered||light->lifetime.references!=1||
    grid.spatial.revision!=revision+1||grid.categories[1]->slots[6][2].object)goto done;
 ssx3_scene_light_region_apply(&after,region,position);
 if(memcmp(&before,&after,sizeof before)||!ssx3_scene_light_region_rebuild(region,position)||
    region->query->all_count!=0)goto done;
 stage="radius clamp and slot reuse";
 unsigned char large[102];memcpy(large,point,sizeof large);
 const unsigned char radius[4]={0,0,0xfa,0x45}; /* 8000.0f */
 memcpy(large+0x1c,radius,4);
 if(!ssx3_grid_world_open_group(&grid,2,descriptor.groups[2].records)||
    !ssx3_grid_world_load(&grid,&load,2,6,513,large,sizeof large,0))goto done;
 light=grid.categories[1]->slots[6][2].object;
 if(!light||light->light.range.radius!=5000.0f||!ssx3_grid_world_retire_group(&grid,2))goto done;
 error=0;
done:
 if(error)fprintf(stderr,"grid light fixture: stage=%s error=%d\n",stage,error);
 ssx3_scene_light_regions_close(&regions);
 if(grid.world){int retired_error=0;
  if(!ssx3_grid_world_load_close(&grid,&load)||!ssx3_grid_world_close(&grid,&retired_error)||retired_error){
   fprintf(stderr,"grid light fixture retained native owner\n");abort();}}
 ssx3_grid_descriptor_close(&descriptor);return error;
}
