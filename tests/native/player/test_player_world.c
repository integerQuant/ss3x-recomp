#include "gameplay/world/world.h"
#include "physics/world/world_owner.h"
#include "physics/world/world_query.h"
#include "physics/world/world_patch_contact.h"
#include "physics/world/world_mesh_contact.h"
#include "grid/resources/record12.h"
#include "rendering/renderer/grid_cache.h"
#include "rendering/renderer/owner.h"
#include "physics/triggers/placement_shape.h"
#include "physics/triggers/placement_query.h"
#include "physics/world/world_sphere_triangle.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Compare physics refinement with the separate, already-connected terrain
 * renderer on the same authored patch. These are explicit component rays;
 * the unmodified flags9 patch must still decline full-world publication. */
static int check_placement(struct ssx3_gameplay_world *game,
 struct ssx3_player_world_owner *owner,struct ssx3_renderer_grid_patch *patch,
 const struct ssx3_grid_record12_entry *entry,const char **stage)
{
 *stage="authored patch renderer/placement agreement";
 struct ssx3_world_surface_entry *surface=NULL;
 int error=ssx3_world_surface_cache_get(&owner->surfaces,patch,&surface);if(error)return error;
 unsigned char vertices[8*8*36];
 ssx3_renderer_grid_evaluate_positions(game->render,vertices,patch->coefficients);
 float reference[4]={0.0f,0.0f,0.0f,1.0f};
 memcpy(reference,vertices+(3*8+3)*36,3*sizeof(float));
 const float *a=surface->vertices[4][4],*b=surface->vertices[4][3],*c=surface->vertices[3][4];
 float plane[4]={1.0e10f,0.0f,0.0f,0.0f};
 ssx3_world_surface_cell_plane(plane,a,b,c);
 float start[4],end[4];
 for(unsigned i=0;i<3;i++){start[i]=reference[i]+plane[i]*1000.0f;end[i]=reference[i]-plane[i]*1000.0f;}
 start[3]=end[3]=1.0f;
 struct ssx3_player_placement_shape shape;
 error=ssx3_player_placement_shape_init(&shape,start,end,0x1.f55556p-1f,2);if(error)return error;
 float point[4],normal[4],fraction;
 if(!ssx3_player_placement_triangle(&shape,a,b,c,plane,point,normal,&fraction))return EIO;
 float u=3.5f/9.0f,v=u;
 ssx3_player_placement_refine(&shape,patch->coefficients,&u,&v,point,normal);
 if(!isfinite(u)||!isfinite(v)||u<0.0f||u>1.0f||v<0.0f||v>1.0f||
    !isfinite(fraction)||fraction<0.0f||fraction>1.0f)return EIO;
 float norm=0.0f;
 for(unsigned i=0;i<3;i++){
  if(!isfinite(point[i])||!isfinite(normal[i])||fabsf(point[i]-reference[i])>0.05f)return EIO;
  norm+=normal[i]*normal[i];
 }
 if(fabsf(norm-1.0f)>0.001f)return EIO;
 *stage="placement authored-world decline without output";
 struct ssx3_world_contact out;unsigned char before[sizeof out];
 memset(&out,0xa5,sizeof out);memcpy(before,&out,sizeof out);float result=7.0f;
 error=ssx3_player_world_placement(owner,&shape,&out,&result);if(error)return error;
 if(result!=-1.0f||memcmp(before,&out,sizeof out))return EIO;
 *stage="actual partitioned mesh placement";
 const struct ssx3_grid_collision_triangle *triangle=&entry->mesh.triangles[0];
 a=entry->mesh.vertices[triangle->vertex[0]];b=entry->mesh.vertices[triangle->vertex[1]];
 c=entry->mesh.vertices[triangle->vertex[2]];
 const float *mesh_plane=entry->mesh.planes[0];
 for(unsigned i=0;i<3;i++){
  float middle=(a[i]+b[i]+c[i])/3.0f;
  start[i]=middle+mesh_plane[i]*100.0f;end[i]=middle-mesh_plane[i]*100.0f;
 }
 error=ssx3_player_placement_shape_init(&shape,start,end,0x1.f55556p-1f,2);if(error)return error;
 struct ssx3_world_contact contacts[64];size_t count=0;
 error=ssx3_world_mesh_placement(entry,&shape,0,game->render->zero_vector,contacts,64,&count);
 if(error)return error;
 if(!count||!isfinite(contacts[0].distance)||contacts[0].distance<0.0f||contacts[0].distance>1.0f)return EIO;
 *stage="plane candidate decline retains actual writes";
 for(unsigned i=0;i<3;i++){
  float outside=a[i]+2.0f*(b[i]-a[i])+2.0f*(c[i]-a[i]);
  start[i]=outside+mesh_plane[i]*100.0f;end[i]=outside-mesh_plane[i]*100.0f;
 }
 error=ssx3_player_placement_shape_init(&shape,start,end,0x1.f55556p-1f,2);if(error)return error;
 fraction=-7.0f;point[0]=point[1]=point[2]=point[3]=-7.0f;
 if(ssx3_player_placement_triangle(&shape,a,b,c,mesh_plane,point,normal,&fraction)||
    fraction==-7.0f||point[0]==-7.0f||memcmp(normal,mesh_plane,4*sizeof(float)))return EIO;
 return 0;
}

/* Continue under the real gameplay-world/descriptor owners. These are
 * explicit collision-component inputs, not a constructed or published Player.
 * The unmodified BAM patch has its original non-colliding flags: the full
 * traversal must decline it, while its real geometric callback is checked
 * separately. The mesh is actual record1125, including seven partitions. */
int ssx3_test_player_world(struct ssx3_gameplay_world *game,
 const void *patch_data,size_t patch_size,const void *mesh_data,size_t mesh_size)
{
 struct ssx3_grid_world *world=&game->parent.grid.world;
 const struct ssx3_grid_descriptor *desc=&game->parent.grid.descriptor;
 struct ssx3_grid_world_load load={0};
 struct ssx3_player_world_owner owner={0};
 struct ssx3_player_motion shape={0};
 int error=0,category=0,group=0;const char *stage="resource admission";
 if(world->categories[1]||world->groups[2].entries)return EBUSY;
 if(!ssx3_grid_world_open_category(world,1,desc->sections[1].resource_counts))return EIO;
 category=1;
 if(!ssx3_grid_world_open_group(world,2,desc->groups[2].records)){error=EIO;goto done;}
 group=1;
 if(!ssx3_grid_world_load(world,&load,2,1,1,patch_data,patch_size,0)||
    !ssx3_grid_world_load(world,&load,2,12,769,mesh_data,mesh_size,0)){error=EIO;goto done;}
 struct ssx3_renderer_grid_patch *patch=world->categories[1]->slots[1][0].object;
 struct ssx3_grid_record12 *record=world->categories[1]->slots[12][3].object;
 if(!patch||!record||record->subtype!=1||record->count!=1||
    record->entries[0].count!=65||record->entries[0].mesh.partition_count!=7||
    ((patch->spatial.kind>>16)&0x41u)==0x41u){error=EIO;goto done;}
 error=ssx3_player_board_collision_open(&shape);if(error)goto done;
 for(unsigned cycle=0;cycle<2;cycle++){
  stage="actual surface construction and reuse";
  error=ssx3_player_world_owner_start(&owner,game);if(error)goto done;
  struct ssx3_world_surface_entry *surface=NULL;
  error=ssx3_world_surface_cache_get(&owner.surfaces,patch,&surface);if(error)goto done;
  float pose[8];memcpy(pose,game->render->identity_transform,sizeof pose);
  for(unsigned i=0;i<3;i++)pose[i]=(surface->vertices[6][6][i]+surface->vertices[6][3][i]+surface->vertices[3][6][i])/3.0f;
  error=ssx3_player_collision_setup_board(&shape,pose,0.25f);if(error)goto done;
  struct ssx3_scene_spatial_box bounds;
  error=ssx3_player_collision_bounds(shape.board,&bounds);if(error)goto done;
  for(unsigned i=0;i<3;i++)if(!(bounds.minimum[i]<patch->geometry.maximum[i]&&
      patch->geometry.minimum[i]<bounds.maximum[i])){error=EIO;goto done;}
  float point[4],normal[4],distance,uv[2];int hit=0;
  stage="real coarse patch contact";
  error=ssx3_world_patch_board_contact(surface,shape.board,&bounds,point,normal,&distance,uv,&hit);
  if(error)goto done;
  if(!hit||!isfinite(distance)||distance<0.0f){error=EIO;goto done;}
  stage="authored world flags decline without output";
  struct ssx3_world_contact out;unsigned char before[sizeof out];
  memset(&out,0xa5,sizeof out);memcpy(before,&out,sizeof out);hit=-1;
  error=ssx3_player_world_overlap(&owner,shape.board,game->render->zero_vector,&out,&hit);
  if(error)goto done;
  if(hit||memcmp(before,&out,sizeof out)){error=EIO;goto done;}
  ssx3_player_world_owner_stop(&owner);
 }
 stage="native partitioned mesh consumer";
 const struct ssx3_grid_record12_entry *entry=&record->entries[0];
 const struct ssx3_grid_collision_triangle *t=&entry->mesh.triangles[0];
 float pose[8];memcpy(pose,game->render->identity_transform,sizeof pose);
 for(unsigned i=0;i<3;i++)pose[i]=(entry->mesh.vertices[t->vertex[0]][i]+entry->mesh.vertices[t->vertex[1]][i]+entry->mesh.vertices[t->vertex[2]][i])/3.0f;
 error=ssx3_player_collision_setup_board(&shape,pose,0.25f);if(error)goto done;
 struct ssx3_world_contact contacts[64];size_t count=0;
 error=ssx3_world_mesh_contacts(entry,shape.board,0,game->render->zero_vector,contacts,64,&count);
 if(!error&&!count)error=EIO;
 if(!error){error=ssx3_player_world_owner_start(&owner,game);
  if(!error)error=check_placement(game,&owner,patch,entry,&stage);}
done:
 if(error)fprintf(stderr,"world collision fixture: stage=%s error=%d\n",stage,error);
 ssx3_player_world_owner_stop(&owner);ssx3_player_board_collision_close(&shape);
 /* Every partial allocation remains under its real loader until retirement. */
 if(!ssx3_grid_world_load_close(world,&load)||
    (group&&!ssx3_grid_world_retire_group(world,2))||
    (category&&!ssx3_grid_world_close_category(world,1))){
  fputs("world collision fixture: real resource retirement refused\n",stderr);abort();
 }
 if(!error)puts("WORLD_COLLISION_PASS actual_BAM_coarse_patch_contact partitioned_mesh65_contact authored_world_flag_decline cache_reentry resource_retirement placement_renderer_agreement curved_refinement mesh65_placement miss_output plane_decline_writes");
 return error;
}
