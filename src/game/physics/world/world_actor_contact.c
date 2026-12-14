#include "physics/world/world_actor_contact.h"
#include "grid/world/collision_actor.h"
#include "physics/world/world_contact.h"
#include "physics/world/world_sphere_triangle.h"
#include "physics/world/world_surface_cache.h"
#include "physics/world/world_patch_contact.h"
#include "rendering/renderer/grid_cache.h"
#include "scene/spatial/spatial_query.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_world_actor_bounds(const struct ssx3_grid_collision_actor *a,struct ssx3_scene_spatial_box *b)
{
 if(!a||!a->levels||!b)return EINVAL;
 float radius=ssx3_native_original_mul_f32(a->levels[0].radius,a->scale);
 __m128 r=_mm_set_ps(0,radius,radius,radius),c=_mm_loadu_ps(a->center);
 _mm_storeu_ps(b->minimum,_mm_sub_ps(c,r));_mm_storeu_ps(b->maximum,_mm_add_ps(c,r));b->minimum[3]=b->maximum[3]=1.0f;return 0;
}
int ssx3_world_actor_overlaps_box(const struct ssx3_grid_collision_actor *a,const float minimum[3],const float maximum[3])
{
 struct ssx3_scene_spatial_box b;if(ssx3_world_actor_bounds(a,&b))return 0;
 for(unsigned i=0;i<3;i++){
  if(ssx3_native_original_compare_f32(b.maximum[i],minimum[i])==SSX3_NUM_LESS&&
     ssx3_native_original_compare_f32(b.minimum[i],minimum[i])==SSX3_NUM_LESS)return 0;
  if(ssx3_native_original_compare_f32(maximum[i],b.maximum[i])==SSX3_NUM_LESS&&
     ssx3_native_original_compare_f32(maximum[i],b.minimum[i])==SSX3_NUM_LESS)return 0;
 }
 return 1;
}
static void contact(struct ssx3_world_contact *out,const float correction[4],const float point[4],const float zero[4])
{
 memset(out,0,sizeof *out);memcpy(out->point,point,16);
 ssx3_world_contact_normalize(correction,out->normal,&out->distance);
 memcpy(out->auxiliary0,zero,16);memcpy(out->auxiliary1,zero,16);
 out->kind=2;out->part=-1;out->material=-1;out->triangle=-1;
}
int ssx3_world_actor_triangle(struct ssx3_grid_collision_actor *a,const float x[4],const float y[4],const float z[4],const float plane[4],int two_sided,const float zero[4],struct ssx3_world_contact *out,int *hit)
{
 if(!zero||!out||!hit)return EINVAL;float correction[4],point[4];
 int e=two_sided?ssx3_grid_collision_actor_triangle_two_sided(a,x,y,z,plane,correction,point,hit):
  ssx3_grid_collision_actor_triangle(a,x,y,z,plane,correction,point,hit);
 if(!e&&*hit)contact(out,correction,point,zero);return e;
}
int ssx3_world_actor_box(struct ssx3_grid_collision_actor *a,const float minimum[3],const float maximum[3],const float zero[4],struct ssx3_world_contact *out,int *hit)
{
 if(!minimum||!maximum||!zero||!out||!hit)return EINVAL;
 float lo[4]={minimum[0],minimum[1],minimum[2],0},hi[4]={maximum[0],maximum[1],maximum[2],0};
 float correction[4],point[4];int e=ssx3_grid_collision_actor_box(a,lo,hi,correction,point,hit);
 if(!e&&*hit)contact(out,correction,point,zero);return e;
}
int ssx3_world_actor_pair(struct ssx3_grid_collision_actor *a,struct ssx3_grid_collision_actor *b,const float zero[4],struct ssx3_world_contact *out,int *hit)
{
 if(!zero||!out||!hit)return EINVAL;float correction[4],point[4];
 int e=ssx3_grid_collision_actor_pair(a,b,correction,point,hit);
 if(!e&&*hit)contact(out,correction,point,zero);return e;
}
static void hint_set(struct ssx3_world_placement_hint *h,struct ssx3_renderer_grid_patch *patch,unsigned u,unsigned v,unsigned triangle)
{
 if(!h)return;ssx3_world_placement_hint_clear(h);h->patch=patch;h->u=u;h->v=v;h->triangle=triangle;h->kind=0;
 h->next=patch->placement_hints;h->previous=&patch->placement_hints;if(h->next)h->next->previous=&h->next;patch->placement_hints=h;
}
int ssx3_world_patch_actor_collect(struct ssx3_world_surface_cache *cache,struct ssx3_renderer_grid_patch *patch,
 struct ssx3_grid_collision_actor *a,const struct ssx3_scene_spatial_box *box,const float zero[4],struct ssx3_world_contact *out,size_t capacity,size_t *count,
 struct ssx3_world_placement_hint *hint)
{
 if(!cache||!patch||!a||!box||!zero||!out||!count||*count>capacity)return EINVAL;
 if(((patch->spatial.kind>>16)&0x41u)!=0x41u)return 0;
 __m128 lo=_mm_set_ps(0,patch->geometry.minimum[2],patch->geometry.minimum[1],patch->geometry.minimum[0]);
 __m128 hi=_mm_set_ps(0,patch->geometry.maximum[2],patch->geometry.maximum[1],patch->geometry.maximum[0]);
 if((_mm_movemask_ps(_mm_and_ps(_mm_cmplt_ps(_mm_loadu_ps(box->minimum),hi),_mm_cmplt_ps(lo,_mm_loadu_ps(box->maximum))))&7)!=7)return 0;
 struct ssx3_world_surface_entry *surface=NULL;int e=ssx3_world_surface_cache_get(cache,patch,&surface);if(e)return e;
 int cached=hint&&hint->patch==patch&&hint->kind==0;
 for(int candidate=cached?-1:0;candidate<18;candidate++){
  unsigned i,j,t;
  if(candidate<0){i=hint->u;j=hint->v;t=hint->triangle;if(i>=3||j>=3||t>1)return EINVAL;}
  else{if(candidate==0&&cached)ssx3_world_placement_hint_clear(hint);i=(unsigned)candidate/6;j=((unsigned)candidate/2)%3;t=(unsigned)candidate%2;}
  struct ssx3_world_surface_cell *cell=&surface->coarse[i][j];
  const float *v00=surface->vertices[i*3][j*3],*v01=surface->vertices[i*3][(j+1)*3];
  const float *v10=surface->vertices[(i+1)*3][j*3],*v11=surface->vertices[(i+1)*3][(j+1)*3];
  if(ssx3_native_float_equal(cell->minimum[0],1.0e10f))ssx3_world_surface_cell_bounds(cell,v00,v10,v01,v11);
  if(candidate>=0){
   __m128 l=_mm_cmplt_ps(_mm_loadu_ps(box->minimum),_mm_loadu_ps(cell->maximum));
   __m128 h=_mm_cmplt_ps(_mm_loadu_ps(cell->minimum),_mm_loadu_ps(box->maximum));
   if((_mm_movemask_ps(_mm_and_ps(l,h))&7)!=7)continue;
  }
  const float *x[2]={v11,v01},*y[2]={v10,v10},*z[2]={v01,v00};
  uint32_t bits;memcpy(&bits,cell->plane[t],4);
  if(bits==UINT32_C(0x501502f9))ssx3_world_surface_cell_plane(cell->plane[t],x[t],y[t],z[t]);
  memcpy(&bits,cell->plane[t],4);if(bits==UINT32_C(0x51ba43b7))continue;
  struct ssx3_world_contact result;int hit=0;e=ssx3_world_actor_triangle(a,x[t],y[t],z[t],cell->plane[t],0,zero,&result,&hit);
  if(e)return e;if(!hit)continue;if(*count==capacity)return ENOSPC;
  result.material=(int16_t)patch->spatial.kind;result.patch=patch;
  result.coordinates[0]=ssx3_native_original_mul_add_f32((float)i,0x1.555556p-2f,0x1.555556p-3f);
  result.coordinates[1]=ssx3_native_original_mul_add_f32((float)j,0x1.555556p-2f,0x1.555556p-3f);
  if(candidate>=0)hint_set(hint,patch,i,j,t);out[(*count)++]=result;return 0;
 }
 return 0;
}
