#include "grid/resources/descriptor.h"
#include "grid/resources/metadata.h"
#include "grid/world/collision_cache.h"
#include "grid/resources/metadata_parent.h"
#include "gameplay/world/world_section_map.h"
#include "rendering/startup/process.h"
#include "scene/lighting/region.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Real group-2 records: this checks actual owner publication and the first
 * metadata prefix. Later metadata objects are deliberately absent, so this
 * component does not claim full category or gameplay-parent adoption. */
int ssx3_test_grid_metadata(struct ssx3_renderer_process *process,
 const void *xdb,size_t xdb_size,const void *material,size_t material_size,
 const void *model,size_t model_size,const void *object,size_t object_size,
 const void *path,size_t path_size,const void *record12,size_t record12_size,
 const void *metadata,size_t metadata_size,const void *record12_3,size_t record12_3_size)
{
 if(!process||!process->world||!xdb||!material||!model||!object||!path||!record12||!metadata||!record12_3)return EINVAL;
 struct ssx3_grid_descriptor descriptor={0};struct ssx3_grid_world world={0};
 struct ssx3_grid_world_load load={0};struct ssx3_grid_metadata_parent metadata_parent={0};
 struct ssx3_world_section_maps maps={0};struct ssx3_grid_metadata *m=NULL;
 struct ssx3_grid_collision_cache collision_cache={0};
 struct ssx3_grid_backend_context backend={0};struct ssx3_scene_light_regions regions={0};
 struct ssx3_grid_path **extra=NULL;size_t extra_count=0;
 int regions_open=0,error=0,retired_error=0;const char *stage="world resource admission";
 if(!ssx3_grid_descriptor_decode(&descriptor,xdb,xdb_size))return EINVAL;
 if(descriptor.section_count<=1||descriptor.group_count<=4||descriptor.identity!=0x3f63f136u){error=EINVAL;goto done;}
 ssx3_grid_backend_context_initialize(&backend);
 error=ssx3_grid_collision_cache_open(&collision_cache);if(error)goto done;
 if(!ssx3_grid_world_open_descriptor(&world,process->world,&descriptor)||
    !ssx3_grid_world_bind_backend(&world,&backend)||
    !ssx3_grid_world_bind_collision_cache(&world,&collision_cache)||
    ssx3_grid_metadata_parent_open(&metadata_parent,&world,&descriptor,&maps)||
    ssx3_grid_metadata_parent_resize(&metadata_parent,descriptor.section_count)||
    !ssx3_grid_world_bind_metadata_parent(&world,&metadata_parent)||
    !ssx3_grid_world_open_category(&world,1,descriptor.sections[1].resource_counts)||
    !ssx3_grid_world_open_group(&world,0,descriptor.groups[0].records)||
    !ssx3_grid_world_open_group(&world,1,descriptor.groups[1].records)||
    !ssx3_grid_world_open_group(&world,2,descriptor.groups[2].records)||
    !ssx3_grid_world_load(&world,&load,0,0,1,material,material_size,0)||
    !ssx3_grid_world_load(&world,&load,1,2,1,model,model_size,0)||
    !ssx3_grid_world_load(&world,&load,2,3,1,object,object_size,0)||
    !ssx3_grid_world_load(&world,&load,2,8,1,path,path_size,0)||
    !ssx3_grid_world_load(&world,&load,1,12,1,record12,record12_size,0)){error=EIO;goto done;}
 /* Real subtype-3 record 1128, including its actual selector-keyed RLE
  * cache. Query both actors with a real far sphere and a broad hit sphere. */
 stage="subtype3 collision record publication";
 if(!ssx3_grid_world_open_group(&world,4,descriptor.groups[4].records)||
    !ssx3_grid_world_load(&world,&load,4,12,1537,record12_3,record12_3_size,0)){error=EIO;goto done;}
 struct ssx3_grid_record12 *collision=world.categories[1]->slots[12][6].object;
 const struct ssx3_grid_record12_output *out=ssx3_grid_record12_output(collision);
 if(!out||out->subtype!=3||out->count!=10||!out->value.actors||collision_cache.actor_owners!=1||
    ssx3_grid_collision_cache_close(&collision_cache)!=EBUSY){error=EIO;goto done;}
 struct ssx3_grid_collision_actor *a=&out->value.actors[0],*b=&out->value.actors[1];
 if(a->tree_size<4||b->tree_size<4||!memcmp(a->tree_data,b->tree_data,4)){error=EIO;goto done;}
 stage="far sphere and exact source cache";
 struct ssx3_grid_collision_query cq={0};float pen[4]={7,7,7,7},contact[4]={9,9,9,9};int hit=-1;
 memcpy(cq.root.center,a->center,sizeof a->center);cq.root.center[0]+=100000.0f;cq.root.radius=1.0f;
 if(ssx3_grid_collision_actor_query(a,&cq,pen,contact,&hit)||hit||pen[0]!=7||contact[0]!=9){error=EIO;goto done;}
 memcpy(cq.root.center,b->center,sizeof b->center);cq.root.center[0]+=100000.0f;hit=-1;
 if(ssx3_grid_collision_actor_query(b,&cq,pen,contact,&hit)||hit||pen[0]!=7||contact[0]!=9||
    a->hint>=(a->depth<5?10u:2u)||b->hint>=(b->depth<5?10u:2u)){error=EIO;goto done;}
 const struct ssx3_grid_collision_cache_slot *slot_a=(a->depth<5?collision_cache.small:collision_cache.large)+a->hint;
 const struct ssx3_grid_collision_cache_slot *slot_b=(b->depth<5?collision_cache.small:collision_cache.large)+b->hint;
 if(slot_a==slot_b||slot_a->key!=1537||slot_b->key!=1537||slot_a->source!=a->tree_data||slot_b->source!=b->tree_data||
    slot_a->source_bytes!=a->tree_size||slot_b->source_bytes!=b->tree_size||slot_a->required!=a->required||slot_b->required!=b->required){error=EIO;goto done;}
 /* The original strict sphere comparison rejects exact tangency. Use
  * the actual transform operation at zero scale to make both squared
  * distances exactly zero without relying on rounded world coordinates. */
 stage="exact sphere tangency and transform";
 const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
 if(ssx3_grid_collision_actor_transform(a,identity,0.0f)){error=EIO;goto done;}
 memcpy(cq.root.center,a->center,sizeof a->center);cq.root.radius=0.0f;
 if(ssx3_grid_collision_actor_query(a,&cq,pen,contact,&hit)||hit||pen[0]!=7||contact[0]!=9||
    ssx3_grid_collision_actor_transform(a,identity,1.0f)){error=EIO;goto done;}
 /* Exercise each native query against the real retained RLE actor. */
 stage="box query";
 float lo[4],hi[4];for(unsigned i=0;i<3;i++){lo[i]=a->center[i]-100000.0f;hi[i]=a->center[i]+100000.0f;}lo[3]=hi[3]=1.0f;
 if(ssx3_grid_collision_actor_box(a,lo,hi,pen,contact,&hit)||!hit){error=EIO;goto done;}
 float plane[4]={1.0f,0.0f,0.0f,-a->center[0]-100000.0f};
 stage="plane query";
 if(ssx3_grid_collision_actor_plane(a,plane,pen,contact,&hit)||!hit){error=EIO;goto done;}
 stage="paired-tree query";
 if(ssx3_grid_collision_actor_pair(a,a,pen,contact,&hit)||!hit){error=EIO;goto done;}
 float p0[4]={a->center[0]-100000.0f,a->center[1]-100000.0f,a->center[2],1.0f};
 float p1[4]={a->center[0]+100000.0f,a->center[1]-100000.0f,a->center[2],1.0f};
 float p2[4]={a->center[0],a->center[1]+100000.0f,a->center[2],1.0f};
 float normal[4]={0.0f,0.0f,1.0f,0.0f};
 stage="triangle query";
 if(ssx3_grid_collision_actor_triangle(a,p0,p1,p2,normal,pen,contact,&hit)||!hit){error=EIO;goto done;}
 stage="two-sided triangle query";
 if(ssx3_grid_collision_actor_triangle_two_sided(a,p0,p1,p2,normal,pen,contact,&hit)||!hit){error=EIO;goto done;}
 stage="distant plane/box/triangle declines preserve outputs";
 plane[3]=-a->center[0]+100000.0f;pen[0]=7.0f;contact[0]=9.0f;
 if(ssx3_grid_collision_actor_plane(a,plane,pen,contact,&hit)||hit||pen[0]!=7.0f||contact[0]!=9.0f){error=EIO;goto done;}
 for(unsigned i=0;i<3;i++){lo[i]=a->center[i]+200000.0f;hi[i]=a->center[i]+300000.0f;}
 if(ssx3_grid_collision_actor_box(a,lo,hi,pen,contact,&hit)||hit||pen[0]!=7.0f||contact[0]!=9.0f){error=EIO;goto done;}
 p0[2]+=100000.0f;p1[2]+=100000.0f;p2[2]+=100000.0f;
 if(ssx3_grid_collision_actor_triangle_two_sided(a,p0,p1,p2,normal,pen,contact,&hit)||hit||pen[0]!=7.0f||contact[0]!=9.0f){error=EIO;goto done;}
 stage="actual sphere hit and collision record retirement/reload";
 memcpy(cq.root.center,a->center,sizeof a->center);cq.root.radius=10000.0f;hit=0;
 if(ssx3_grid_collision_actor_query(a,&cq,pen,contact,&hit)||!hit||
    ssx3_grid_collision_actor_sphere(a,cq.root.center,cq.root.radius,pen,contact,&hit)||!hit||
    !ssx3_grid_world_retire_group(&world,4)||collision_cache.actor_owners||
    ssx3_grid_collision_cache_close(&collision_cache)!=EBUSY){error=EIO;goto done;}
 for(unsigned i=0;i<10;i++)if(collision_cache.small[i].key!=UINT32_MAX||collision_cache.small[i].source){error=EIO;goto done;}
 for(unsigned i=0;i<2;i++)if(collision_cache.large[i].key!=UINT32_MAX||collision_cache.large[i].source){error=EIO;goto done;}
 if(!ssx3_grid_world_open_group(&world,4,descriptor.groups[4].records)||
    !ssx3_grid_world_load(&world,&load,4,12,1537,record12_3,record12_3_size,0)){error=EIO;goto done;}
 collision=world.categories[1]->slots[12][6].object;out=ssx3_grid_record12_output(collision);
 if(!out||out->subtype!=3||out->count!=10||!out->value.actors||out->value.actors[0].hint!=0){error=EIO;goto done;}
 a=&out->value.actors[0];stage="reloaded collision record source cache";
 memcpy(cq.root.center,a->center,sizeof a->center);cq.root.center[0]+=100000.0f;cq.root.radius=1.0f;pen[0]=7;contact[0]=9;hit=-1;
 if(ssx3_grid_collision_actor_query(a,&cq,pen,contact,&hit)||hit||pen[0]!=7||contact[0]!=9||a->hint>=(a->depth<5?10u:2u)){error=EIO;goto done;}
 slot_a=(a->depth<5?collision_cache.small:collision_cache.large)+a->hint;
 if(slot_a->key!=1537||slot_a->source!=a->tree_data||slot_a->source_bytes!=a->tree_size||slot_a->required!=a->required||
    !ssx3_grid_world_retire_group(&world,4)||collision_cache.actor_owners){error=EIO;goto done;}
 stage="metadata prefix and query ownership";
 ssx3_scene_light_regions_initialize(&regions,&world.spatial);regions_open=1;
 if(!regions.slots[0].query){error=ENOMEM;goto done;}
 struct ssx3_grid_object *o=world.categories[1]->slots[3][0].object;
 struct ssx3_grid_path *p=world.categories[1]->slots[8][0].object;
 struct ssx3_grid_record12 *r=world.categories[1]->slots[12][0].object;
 if(!o||!p||!p->ready||p->count!=1||!p->nodes[0].registered||
    !r||!r->ready||r->subtype!=1||r->count!=1||
    !ssx3_grid_world_load(&world,&load,0,8,1,NULL,0,0)||
    !ssx3_grid_world_load(&world,&load,0,12,1,NULL,0,0)){error=EIO;goto done;}
 /* Exercise the exact capture boundary above the old fixed 512 pointers,
  * using separately owned instances decoded from the actual BAM record. */
 extra=calloc(513,sizeof *extra);if(!extra){error=ENOMEM;goto done;}
 for(size_t i=0;i<513;i++){
  extra[i]=calloc(1,sizeof **extra);if(!extra[i]){error=ENOMEM;goto done;}
  extra_count=i+1;ssx3_grid_path_initialize_owned(extra[i]);
  if(!ssx3_grid_path_open(extra[i],path,path_size,&world.spatial)){error=EIO;goto done;}
 }
 float center[4];for(unsigned k=0;k<3;k++)center[k]=(p->nodes[0].box.minimum[k]+p->nodes[0].box.maximum[k])*0.5f;center[3]=1.0f;
 if(!ssx3_scene_light_region_rebuild(&regions.slots[0],center)||regions.slots[0].query->all_count!=514||
    p->lifetime.references<2){error=EIO;goto done;}
 for(size_t i=0;i<extra_count;i++)if(!ssx3_grid_path_close(&extra[i],&world.spatial)){error=EIO;goto done;}
 int blocked=0;if(ssx3_grid_world_close(&world,&blocked)||blocked!=EBUSY){error=EIO;goto done;}
 if(!ssx3_grid_world_open_group(&world,3,descriptor.groups[3].records)||
    !ssx3_grid_world_load(&world,&load,3,16,1,NULL,0,0)||
    !world.categories[1]->slots[16][0].empty||metadata_parent.slots[1].state!=3||
    metadata_parent.slots[1].value||maps.slots[1]||!ssx3_grid_world_retire_group(&world,3)){error=EIO;goto done;}
 if(ssx3_grid_world_load(&world,&load,2,16,1,metadata,metadata_size,0)||load.record16_error!=ENODEV){error=EIO;goto done;}
 m=metadata_parent.slots[1].value;
 if(!m||metadata_parent.slots[1].state!=2||m->object_count!=566||m->node_count!=217||m->path_count!=29||
    m->object_index!=1||!o->material||!o->material->object_references||
    o->material->kind!=1||o->material->flags!=0x00200000u||
    o->draw.lighting_subject.flags!=0x00200022u||ssx3_grid_metadata_close(m)||
    !ssx3_grid_world_load_close(&world,&load)){error=EIO;goto done;}
 if(!ssx3_grid_world_retire_group(&world,2)||!p->nodes[0].registered||
    !ssx3_grid_world_retire_group(&world,1)||!r->published||!ssx3_grid_world_retire_group(&world,0)||
    p->lifetime.references!=1||regions.slots[0].query->all[0]->kind!=1){error=EIO;goto done;}
done:
 if(regions_open){ssx3_scene_light_regions_close(&regions);regions_open=0;}
 if(extra){for(size_t i=0;i<extra_count;i++)if(extra[i]&&!ssx3_grid_path_close(&extra[i],&world.spatial)){
   fprintf(stderr,"grid metadata fixture retained path\n");abort();}free(extra);}
 if(error)fprintf(stderr,"grid metadata fixture: stage=%s error=%d native12=%d phase=%u object=%zu node=%zu path=%zu\n",stage,error,load.record12_error,m?m->phase:0,m?m->object_index:0,m?m->node_index:0,m?m->path_index:0);
 if(world.world){
  if(!ssx3_grid_world_load_close(&world,&load)){fprintf(stderr,"grid metadata fixture retained partial load\n");abort();}
  /* Dependency order: objects before models and shared materials. */
  if(error&&(!ssx3_grid_world_retire_group(&world,4)||!ssx3_grid_world_retire_group(&world,3)||!ssx3_grid_world_retire_group(&world,2)||
     !ssx3_grid_world_retire_group(&world,1)||!ssx3_grid_world_retire_group(&world,0))){fprintf(stderr,"grid metadata fixture retained group\n");abort();}
  if(!ssx3_grid_world_close(&world,&retired_error)||retired_error){fprintf(stderr,"grid metadata fixture retained world\n");abort();}
 }
 if(metadata_parent.world&&ssx3_grid_metadata_parent_close(&metadata_parent)){fprintf(stderr,"grid metadata fixture retained metadata\n");abort();}
 ssx3_world_section_maps_close(&maps);
 if(ssx3_grid_collision_cache_close(&collision_cache)){fprintf(stderr,"grid fixture retained collision cache\n");abort();}
 ssx3_grid_descriptor_close(&descriptor);return error;
}
