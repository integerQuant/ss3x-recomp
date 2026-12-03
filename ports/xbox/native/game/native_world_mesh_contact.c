#include "native_world_mesh_contact.h"
#include "native_grid_record12.h"
#include "native_world_contact.h"
#include "native_world_sphere_triangle.h"
#include "native_player_world_query.h"
#include "native_renderer_numeric.h"
#include <xmmintrin.h>
#include <errno.h>
#include <string.h>
int ssx3_world_mesh_contacts_gated(const struct ssx3_grid_record12_entry *entry,
 const struct ssx3_player_collision_body *body,int two_sided,const float zero[4],const float *gate,
 struct ssx3_world_contact *out,size_t capacity,size_t *count)
{
 if(!entry||!body||!zero||!out||!count||*count>capacity)return EINVAL;
 const struct ssx3_grid_collision_mesh *mesh=&entry->mesh;
 for(size_t i=0;i<entry->count;i++){
  if(entry->count>10&&i%10==0){
   const struct ssx3_grid_collision_partition *p=&mesh->partitions[i/10];
   if(!ssx3_player_world_body_overlaps_box(body,p->minimum,p->maximum)){
    size_t remaining=(size_t)entry->count-i;i+=(remaining<10?remaining:10)-1;continue;
   }
  }
  const struct ssx3_grid_collision_triangle *t=&mesh->triangles[i];
  const float *a=mesh->vertices[t->vertex[0]],*b=mesh->vertices[t->vertex[1]],*c=mesh->vertices[t->vertex[2]],*normal=mesh->planes[i];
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

#include "native_player_placement_shape.h"
int ssx3_world_mesh_placement(const struct ssx3_grid_record12_entry *entry,
 const struct ssx3_player_placement_shape *shape,int two_sided,const float zero[4],
 struct ssx3_world_contact *out,size_t capacity,size_t *count)
{
 if(!entry||!shape||!zero||!out||!count||*count>capacity)return EINVAL;
 const struct ssx3_grid_collision_mesh *mesh=&entry->mesh;
 for(size_t i=0;i<entry->count;i++){
  if(entry->count>10&&i%10==0){
   const struct ssx3_grid_collision_partition *part=&mesh->partitions[i/10];
   if(!ssx3_player_placement_overlaps_box(shape,part->minimum,part->maximum)){
    size_t remaining=(size_t)entry->count-i;i+=(remaining<10?remaining:10)-1;continue;
   }
  }
  const struct ssx3_grid_collision_triangle *t=&mesh->triangles[i];
  const float *a=mesh->vertices[t->vertex[0]],*b=mesh->vertices[t->vertex[1]],*c=mesh->vertices[t->vertex[2]],*plane=mesh->planes[i];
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
