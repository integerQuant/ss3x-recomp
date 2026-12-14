#include "physics/world/world_mesh_contact.h"
#include "physics/world/world_actor_contact.h"
#include "grid/resources/record12.h"
#include "physics/world/world_contact.h"
#include "physics/world/world_sphere_triangle.h"
#include "physics/world/world_query.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
static int view_valid(const struct ssx3_world_mesh_view *mesh)
{
 if(!mesh)return EINVAL;if(mesh->count>INT32_MAX)return EOVERFLOW;
 if(!mesh->count)return 0;
 if(!mesh->vertices||!mesh->planes||(!mesh->triangles&&!mesh->generated)||
    (mesh->triangles&&mesh->generated)||!mesh->vertex_count)return EINVAL;
 if(mesh->count>10&&(!mesh->partitions||mesh->partition_count<(mesh->count+9)/10))return ENODATA;
 return 0;
}
static int triangle(const struct ssx3_world_mesh_view *mesh,size_t i,uint32_t indices[3])
{
 for(unsigned k=0;k<3;k++){
  indices[k]=mesh->generated?mesh->generated[i].vertex[k]:mesh->triangles[i].vertex[k];
  if(indices[k]>=mesh->vertex_count)return ERANGE;
 }
 return 0;
}
static struct ssx3_world_mesh_view entry_view(const struct ssx3_grid_record12_entry *entry)
{
 return (struct ssx3_world_mesh_view){.count=entry->count,.vertex_count=entry->mesh.vertex_count,
  .partition_count=entry->mesh.partition_count,.triangles=entry->mesh.triangles,
  .vertices=entry->mesh.vertices,.planes=entry->mesh.planes,.partitions=entry->mesh.partitions};
}
int ssx3_world_mesh_view_contacts(const struct ssx3_world_mesh_view *mesh,
 const struct ssx3_player_collision_body *body,int two_sided,const float zero[4],const float *gate,
 struct ssx3_world_contact *out,size_t capacity,size_t *count)
{
 if(!body||!zero||!out||!count||*count>capacity)return EINVAL;
 int e=view_valid(mesh);if(e)return e;
 for(size_t i=0;i<mesh->count;i++){
  if(mesh->count>10&&i%10==0){
   const struct ssx3_grid_collision_partition *p=&mesh->partitions[i/10];
   if(!ssx3_player_world_body_overlaps_box(body,p->minimum,p->maximum)){
    size_t remaining=(size_t)mesh->count-i;i+=(remaining<10?remaining:10)-1;continue;
   }
  }
  uint32_t indices[3];e=triangle(mesh,i,indices);if(e)return e;
  const float *a=mesh->vertices[indices[0]],*b=mesh->vertices[indices[1]],*c=mesh->vertices[indices[2]],*normal=mesh->planes[i];
  if(gate){
   __m128 v=_mm_mul_ps(_mm_loadu_ps(normal),_mm_loadu_ps(gate));
   v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
   /* Mesh TEST 41 / JE skips ordered greater; unordered continues. */
   if(ssx3_native_original_compare_f32(_mm_cvtss_f32(v),0x1.99999ap-1f)==SSX3_NUM_GREATER)continue;
  }
  float point[4],direction[4],distance;
  int hit=two_sided?ssx3_world_sphere_triangle_two_sided(body,a,b,c,normal,zero,point,direction,&distance):
   ssx3_world_sphere_triangle_contact(body,a,b,c,normal,point,direction,&distance);
  if(!hit)continue;if(*count==capacity)return ENOSPC;
  struct ssx3_world_contact *r=&out[(*count)++];memset(r,0,sizeof *r);
  memcpy(r->point,point,sizeof point);memcpy(r->normal,direction,sizeof direction);
  memcpy(r->auxiliary0,zero,sizeof r->auxiliary0);memcpy(r->auxiliary1,zero,sizeof r->auxiliary1);
  r->distance=distance;r->kind=2;r->material=-1;r->part=-1;r->triangle=(int32_t)i;
 }
 return 0;
}

int ssx3_world_mesh_contacts(const struct ssx3_grid_record12_entry *entry,
 const struct ssx3_player_collision_body *body,int two_sided,const float zero[4],
 struct ssx3_world_contact *out,size_t capacity,size_t *count)
{return ssx3_world_mesh_contacts_gated(entry,body,two_sided,zero,NULL,out,capacity,count);}

#include "physics/triggers/placement_shape.h"
int ssx3_world_mesh_view_placement(const struct ssx3_world_mesh_view *mesh,
 const struct ssx3_player_placement_shape *shape,int two_sided,const float zero[4],
 struct ssx3_world_contact *out,size_t capacity,size_t *count)
{
 if(!shape||!zero||!out||!count||*count>capacity)return EINVAL;
 int e=view_valid(mesh);if(e)return e;
 for(size_t i=0;i<mesh->count;i++){
  if(mesh->count>10&&i%10==0){
   const struct ssx3_grid_collision_partition *part=&mesh->partitions[i/10];
   if(!ssx3_player_placement_overlaps_box(shape,part->minimum,part->maximum)){
    size_t remaining=(size_t)mesh->count-i;i+=(remaining<10?remaining:10)-1;continue;
   }
  }
  uint32_t indices[3];e=triangle(mesh,i,indices);if(e)return e;
  const float *a=mesh->vertices[indices[0]],*b=mesh->vertices[indices[1]],*c=mesh->vertices[indices[2]],*plane=mesh->planes[i];
  float point[4],normal[4],fraction;
  int hit=two_sided?ssx3_player_placement_triangle_two_sided(shape,a,b,c,plane,zero,point,normal,&fraction):
   ssx3_player_placement_triangle(shape,a,b,c,plane,point,normal,&fraction);
  if(!hit)continue;if(*count==capacity)return ENOSPC;
  struct ssx3_world_contact *r=&out[(*count)++];memset(r,0,sizeof *r);
  memcpy(r->point,point,sizeof point);memcpy(r->normal,normal,sizeof normal);
  memcpy(r->auxiliary0,zero,sizeof r->auxiliary0);memcpy(r->auxiliary1,zero,sizeof r->auxiliary1);
  r->distance=fraction;r->kind=2;r->material=-1;r->part=-1;r->triangle=(int32_t)i;
 }
 return 0;
}

int ssx3_world_mesh_contacts_gated(const struct ssx3_grid_record12_entry *entry,
 const struct ssx3_player_collision_body *body,int two_sided,const float zero[4],const float *gate,
 struct ssx3_world_contact *out,size_t capacity,size_t *count)
{
 if(!entry)return EINVAL;struct ssx3_world_mesh_view view=entry_view(entry);
 return ssx3_world_mesh_view_contacts(&view,body,two_sided,zero,gate,out,capacity,count);
}
int ssx3_world_mesh_placement(const struct ssx3_grid_record12_entry *entry,
 const struct ssx3_player_placement_shape *shape,int two_sided,const float zero[4],
 struct ssx3_world_contact *out,size_t capacity,size_t *count)
{
 if(!entry)return EINVAL;struct ssx3_world_mesh_view view=entry_view(entry);
 return ssx3_world_mesh_view_placement(&view,shape,two_sided,zero,out,capacity,count);
}

int ssx3_world_mesh_view_actor(const struct ssx3_world_mesh_view *mesh,struct ssx3_grid_collision_actor *actor,int two_sided,const float zero[4],struct ssx3_world_contact *out,size_t capacity,size_t *count)
{
 if(!actor||!zero||!out||!count||*count>capacity)return EINVAL;int e=view_valid(mesh);if(e)return e;
 for(size_t i=0;i<mesh->count;i++){
  if(mesh->count>10&&i%10==0){const struct ssx3_grid_collision_partition *p=&mesh->partitions[i/10];
   if(!ssx3_world_actor_overlaps_box(actor,p->minimum,p->maximum)){size_t n=mesh->count-i;i+=(n<10?n:10)-1;continue;}}
  uint32_t indices[3];e=triangle(mesh,i,indices);if(e)return e;struct ssx3_world_contact result;int hit=0;
  e=ssx3_world_actor_triangle(actor,mesh->vertices[indices[0]],mesh->vertices[indices[1]],mesh->vertices[indices[2]],mesh->planes[i],two_sided,zero,&result,&hit);
  if(e)return e;if(!hit)continue;if(*count==capacity)return ENOSPC;
  result.triangle=(int32_t)i;out[(*count)++]=result;
 }
 return 0;
}
int ssx3_world_mesh_actor(const struct ssx3_grid_record12_entry *entry,struct ssx3_grid_collision_actor *actor,int two_sided,const float zero[4],struct ssx3_world_contact *out,size_t capacity,size_t *count)
{
 if(!entry)return EINVAL;struct ssx3_world_mesh_view view=entry_view(entry);
 return ssx3_world_mesh_view_actor(&view,actor,two_sided,zero,out,capacity,count);
}
