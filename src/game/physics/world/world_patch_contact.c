#include "physics/world/world_surface_cache.h"
#include "physics/world/world_sphere_triangle.h"
#include "physics/world/world_patch_contact.h"
#include "player/state/intersect_hint.h"
#include "physics/world/world_contact.h"
#include "rendering/renderer/grid_cache.h"
#include "scene/spatial/spatial_classify.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
/* The actual 49260 caller constructs 1F7010 with param2=1, so this is the
 * original mode-zero 3x3 path and its source NULL hint. */
int ssx3_world_patch_board_contact(struct ssx3_world_surface_entry *surface,
 const struct ssx3_player_collision_body *body,const struct ssx3_scene_spatial_box *query,
 float point[4],float direction[4],float *distance,float uv[2],int *hit)
{
 if(!surface||!body||!body->configured||!query||!point||!direction||!distance||!uv||!hit)return EINVAL;
 *hit=0;
 for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++){
  struct ssx3_world_surface_cell *cell=&surface->coarse[i][j];
  const float *v00=surface->vertices[i*3][j*3],*v01=surface->vertices[i*3][(j+1)*3];
  const float *v10=surface->vertices[(i+1)*3][j*3],*v11=surface->vertices[(i+1)*3][(j+1)*3];
  if(ssx3_native_float_equal(cell->minimum[0],1.0e10f))
   ssx3_world_surface_cell_bounds(cell,v00,v10,v01,v11);
  __m128 a=_mm_cmplt_ps(_mm_loadu_ps(query->minimum),_mm_loadu_ps(cell->maximum));
  __m128 b=_mm_cmplt_ps(_mm_loadu_ps(cell->minimum),_mm_loadu_ps(query->maximum));
  if((_mm_movemask_ps(_mm_and_ps(a,b))&7)!=7)continue;
  const float *first[2]={v11,v01},*second[2]={v10,v10},*third[2]={v01,v00};
  for(unsigned t=0;t<2;t++){
   float *normal=cell->plane[t];uint32_t cached;memcpy(&cached,normal,4);
   /*1FABA0 tests the exact invalidation word before calculating the plane. */
   if(cached==UINT32_C(0x501502f9))
    ssx3_world_surface_cell_plane(normal,first[t],second[t],third[t]);
   uint32_t bits;memcpy(&bits,&normal[0],4);if(bits==UINT32_C(0x51ba43b7))continue;
   if(!ssx3_world_sphere_triangle_contact(body,first[t],second[t],third[t],normal,point,direction,distance))continue;
   const float step=0x1.555556p-2f,half=0x1.555556p-3f;
   uv[0]=ssx3_native_original_mul_add_f32((float)i,step,half);
   uv[1]=ssx3_native_original_mul_add_f32((float)j,step,half);
   *hit=1;return 0;
  }
 }
 return 0;
}
/* 1EDBC0 uses the authored mask and bounds before obtaining the surface. */
int ssx3_world_patch_collect(struct ssx3_world_surface_cache *cache,
 struct ssx3_renderer_grid_patch *patch,const struct ssx3_player_collision_body *body,
 const struct ssx3_scene_spatial_box *box,const float zero[4],
 struct ssx3_world_contact *records,size_t capacity,size_t *count)
{
 if(!cache||!patch||!body||!box||!zero||!records||!count||*count>capacity)return EINVAL;
 if(((patch->spatial.kind>>16)&0x41u)!=0x41u)return 0;
 __m128 minimum=_mm_set_ps(0.0f,patch->geometry.minimum[2],patch->geometry.minimum[1],patch->geometry.minimum[0]);
 __m128 maximum=_mm_set_ps(0.0f,patch->geometry.maximum[2],patch->geometry.maximum[1],patch->geometry.maximum[0]);
 __m128 a=_mm_cmplt_ps(_mm_loadu_ps(box->minimum),maximum);
 __m128 b=_mm_cmplt_ps(minimum,_mm_loadu_ps(box->maximum));
 if((_mm_movemask_ps(a)&_mm_movemask_ps(b)&7)!=7)return 0;
 struct ssx3_world_surface_entry *surface=NULL;
 int error=ssx3_world_surface_cache_get(cache,patch,&surface);if(error)return error;
 float point[4],normal[4],distance,uv[2];int hit=0;
 error=ssx3_world_patch_board_contact(surface,body,box,point,normal,&distance,uv,&hit);
 if(error||!hit)return error;
 if(*count==capacity)return ENOSPC;
 struct ssx3_world_contact *out=&records[(*count)++];memset(out,0,sizeof *out);
 memcpy(out->point,point,sizeof point);memcpy(out->normal,normal,sizeof normal);
 memcpy(out->auxiliary0,zero,sizeof out->auxiliary0);memcpy(out->auxiliary1,zero,sizeof out->auxiliary1);
 out->distance=distance;out->kind=2;out->material=(int16_t)patch->spatial.kind;
 out->part=-1;out->triangle=-1;out->patch=patch;out->coordinates[0]=uv[0];out->coordinates[1]=uv[1];
 return 0;
}

#include "physics/triggers/placement_shape.h"
void ssx3_world_placement_hint_clear(struct ssx3_world_placement_hint *h)
{
 if(!h)return;
 if(h->patch){*h->previous=h->next;if(h->next)h->next->previous=h->previous;}
 *h=(struct ssx3_world_placement_hint){0};
}
void ssx3_world_placement_hints_clear_patch(struct ssx3_renderer_grid_patch *patch)
{while(patch->placement_hints)ssx3_world_placement_hint_clear(patch->placement_hints);
 while(patch->player_intersect_hints)ssx3_player_intersect_hint_clear(patch->player_intersect_hints);}
static void hint_set(struct ssx3_world_placement_hint *h,struct ssx3_renderer_grid_patch *patch,
 unsigned u,unsigned v,unsigned triangle,int kind)
{
 if(!h)return;ssx3_world_placement_hint_clear(h);
 h->patch=patch;h->u=u;h->v=v;h->triangle=triangle;h->kind=kind;
 h->next=patch->placement_hints;h->previous=&patch->placement_hints;
 if(h->next)h->next->previous=&h->next;patch->placement_hints=h;
}
/* 1FACB0 selects the first fine-cell triangle and refines it with 1F17B0. */
int ssx3_world_patch_placement_collect(struct ssx3_world_surface_cache *cache,
 struct ssx3_renderer_grid_patch *patch,const struct ssx3_player_placement_shape *shape,
 const struct ssx3_scene_spatial_box *box,const float zero[4],struct ssx3_world_contact *records,size_t capacity,size_t *count)
{return ssx3_world_patch_placement_collect_hint(cache,patch,shape,box,zero,records,capacity,count,NULL);}
static int placement_collect_hints(struct ssx3_world_surface_cache *cache,
 struct ssx3_renderer_grid_patch *patch,const struct ssx3_player_placement_shape *shape,
 const struct ssx3_scene_spatial_box *box,const float zero[4],struct ssx3_world_contact *records,size_t capacity,size_t *count,
 struct ssx3_world_placement_hint *hint,struct ssx3_player_intersect_hint *player_hint)
{
 if(!cache||!patch||!shape||!box||!zero||!records||!count||*count>capacity)return EINVAL;
 if(((patch->spatial.kind>>16)&0x41u)!=0x41u)return 0;
 __m128 minimum=_mm_set_ps(0.0f,patch->geometry.minimum[2],patch->geometry.minimum[1],patch->geometry.minimum[0]);
 __m128 maximum=_mm_set_ps(0.0f,patch->geometry.maximum[2],patch->geometry.maximum[1],patch->geometry.maximum[0]);
 __m128 a=_mm_cmplt_ps(_mm_loadu_ps(box->minimum),maximum),b=_mm_cmplt_ps(minimum,_mm_loadu_ps(box->maximum));
 if((_mm_movemask_ps(a)&_mm_movemask_ps(b)&7)!=7)return 0;
 struct ssx3_world_surface_entry *surface=NULL;int e=ssx3_world_surface_cache_get(cache,patch,&surface);if(e)return e;
 /* 1FACB0 uses coarse cells only for kind 0. Kinds 1 and 2 use
  * fine cells; only kind 2 invokes the curved-surface refinement. */
 if(shape->flag15)return ENOTSUP;
 unsigned side=shape->kind==0?3u:9u,stride=shape->kind==0?3u:1u;
 int cached=(hint&&hint->patch==patch&&hint->kind==shape->kind)||
  (player_hint&&player_hint->patch==patch&&player_hint->detail==shape->kind);
 /* Retry the source's cached triangle before the ordinary bounds search.
  * A failed retry clears the hint, not a callback for a different patch. */
 for(int candidate=cached?-1:0;candidate<(int)(side*side*2);candidate++){
  unsigned i,j,t;
  if(candidate<0){i=hint?hint->u:player_hint->row;j=hint?hint->v:player_hint->column;
   t=hint?hint->triangle:player_hint->valid;
   if(i>=side||j>=side||t>1)return EINVAL;}
  else {if(candidate==0&&cached){if(hint)ssx3_world_placement_hint_clear(hint);
    else ssx3_player_intersect_hint_clear(player_hint);}
   i=(unsigned)candidate/(side*2);j=((unsigned)candidate/2)%side;t=(unsigned)candidate%2;}
  struct ssx3_world_surface_cell *cell=shape->kind==0?&surface->coarse[i][j]:&surface->fine[i][j];
  const float *v00=surface->vertices[i*stride][j*stride],*v01=surface->vertices[i*stride][(j+1)*stride];
  const float *v10=surface->vertices[(i+1)*stride][j*stride],*v11=surface->vertices[(i+1)*stride][(j+1)*stride];
  ssx3_world_surface_cell_bounds(cell,v00,v10,v01,v11);
  if(candidate>=0){
   a=_mm_cmplt_ps(_mm_loadu_ps(box->minimum),_mm_loadu_ps(cell->maximum));
   b=_mm_cmplt_ps(_mm_loadu_ps(cell->minimum),_mm_loadu_ps(box->maximum));
   if((_mm_movemask_ps(_mm_and_ps(a,b))&7)!=7)continue;
  }
  const float *first[2]={v11,v01},*second[2]={v10,v10},*third[2]={v01,v00};
  {
   float *normal=cell->plane[t];ssx3_world_surface_cell_plane(normal,first[t],second[t],third[t]);
   uint32_t bits;memcpy(&bits,&normal[0],4);if(bits==UINT32_C(0x51ba43b7))continue;
   float point[4],direction[4],fraction;
   if(!ssx3_player_placement_triangle(shape,first[t],second[t],third[t],normal,point,direction,&fraction))continue;
   if(*count==capacity)return ENOSPC;
   const float step=shape->kind==0?0x1.555556p-2f:0x1.c71c72p-4f;
   const float half=shape->kind==0?0x1.555556p-3f:0x1.c71c72p-5f;
   float u=ssx3_native_original_mul_add_f32((float)i,step,half);
   float v=ssx3_native_original_mul_add_f32((float)j,step,half);
   if(shape->kind==2)ssx3_player_placement_refine(shape,patch->coefficients,&u,&v,point,direction);
   struct ssx3_world_contact *out=&records[(*count)++];memset(out,0,sizeof *out);
   memcpy(out->point,point,sizeof point);memcpy(out->normal,direction,sizeof direction);
   memcpy(out->auxiliary0,zero,sizeof out->auxiliary0);memcpy(out->auxiliary1,zero,sizeof out->auxiliary1);
   out->distance=fraction;out->kind=2;out->material=(int16_t)patch->spatial.kind;
   out->part=-1;out->triangle=-1;out->patch=patch;out->coordinates[0]=u;out->coordinates[1]=v;
    if(candidate>=0){hint_set(hint,patch,i,j,t,shape->kind);
     if(player_hint)ssx3_player_intersect_hint_set(player_hint,patch,(uint16_t)i,(uint16_t)j,(uint8_t)t,shape->kind);}
    return 0;
  }
 }
 return 0;
}

int ssx3_world_patch_placement_collect_hint(struct ssx3_world_surface_cache *cache,
 struct ssx3_renderer_grid_patch *patch,const struct ssx3_player_placement_shape *shape,
 const struct ssx3_scene_spatial_box *box,const float zero[4],struct ssx3_world_contact *records,size_t capacity,size_t *count,
 struct ssx3_world_placement_hint *hint)
{return placement_collect_hints(cache,patch,shape,box,zero,records,capacity,count,hint,NULL);}
int ssx3_world_patch_placement_collect_player_hint(struct ssx3_world_surface_cache *cache,
 struct ssx3_renderer_grid_patch *patch,const struct ssx3_player_placement_shape *shape,
 const struct ssx3_scene_spatial_box *box,const float zero[4],struct ssx3_world_contact *records,size_t capacity,size_t *count,
 struct ssx3_player_intersect_hint *hint)
{return placement_collect_hints(cache,patch,shape,box,zero,records,capacity,count,NULL,hint);}

/* 1F3F40 -> 1FACB0 for an actual retained patch and 1F7010 sphere.
 * Unlike 1F0320's established coarse-only case, the Human Board query
 * selects fine cells and maintains the Player's own hint. */
int ssx3_world_patch_collect_sphere(struct ssx3_world_surface_cache *cache,
 struct ssx3_renderer_grid_patch *patch,const struct ssx3_player_collision_body *body,
 const struct ssx3_scene_spatial_box *box,const float zero[4],int fine,
 const float *gate,struct ssx3_player_intersect_hint *hint,
 struct ssx3_world_contact *records,size_t capacity,size_t *count)
{
 if(!cache||!patch||!body||!body->configured||!box||!zero||!records||!count||*count>capacity)return EINVAL;
 if(((patch->spatial.kind>>16)&0x41u)!=0x41u)return 0;
 __m128 lo=_mm_set_ps(0.0f,patch->geometry.minimum[2],patch->geometry.minimum[1],patch->geometry.minimum[0]);
 __m128 hi=_mm_set_ps(0.0f,patch->geometry.maximum[2],patch->geometry.maximum[1],patch->geometry.maximum[0]);
 __m128 a=_mm_cmplt_ps(_mm_loadu_ps(box->minimum),hi),b=_mm_cmplt_ps(lo,_mm_loadu_ps(box->maximum));
 if((_mm_movemask_ps(_mm_and_ps(a,b))&7)!=7)return 0;
 struct ssx3_world_surface_entry *surface=NULL;int e=ssx3_world_surface_cache_get(cache,patch,&surface);if(e)return e;
 unsigned side=fine?9u:3u,stride=fine?1u:3u;
 int cached=hint&&hint->patch==patch&&hint->detail==fine;
 for(int candidate=cached?-1:0;candidate<(int)(side*side*2);candidate++){
  unsigned i,j,t;
  if(candidate<0){i=hint->row;j=hint->column;t=hint->valid;
   if(i>=side||j>=side||t>1)return EINVAL;
  }else{
   if(candidate==0&&cached)ssx3_player_intersect_hint_clear(hint);
   i=(unsigned)candidate/(side*2);j=((unsigned)candidate/2)%side;t=(unsigned)candidate%2;
  }
  struct ssx3_world_surface_cell *cell=fine?&surface->fine[i][j]:&surface->coarse[i][j];
  const float *v00=surface->vertices[i*stride][j*stride],*v01=surface->vertices[i*stride][(j+1)*stride];
  const float *v10=surface->vertices[(i+1)*stride][j*stride],*v11=surface->vertices[(i+1)*stride][(j+1)*stride];
  if(candidate>=0){
   ssx3_world_surface_cell_bounds(cell,v00,v10,v01,v11);
   a=_mm_cmplt_ps(_mm_loadu_ps(box->minimum),_mm_loadu_ps(cell->maximum));
   b=_mm_cmplt_ps(_mm_loadu_ps(cell->minimum),_mm_loadu_ps(box->maximum));
   if((_mm_movemask_ps(_mm_and_ps(a,b))&7)!=7)continue;
  }
  const float *first[2]={v11,v01},*second[2]={v10,v10},*third[2]={v01,v00};
  float *normal=cell->plane[t];uint32_t bits;memcpy(&bits,normal,4);
  if(bits==UINT32_C(0x501502f9))ssx3_world_surface_cell_plane(normal,first[t],second[t],third[t]);
  memcpy(&bits,normal,4);if(bits==UINT32_C(0x51ba43b7))continue;
  if(gate){
   __m128 x=_mm_mul_ps(_mm_loadu_ps(normal),_mm_loadu_ps(gate));
   x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(_mm_cvtss_f32(x),0x1.99999ap-1f);
   if(order==SSX3_NUM_GREATER||order==SSX3_NUM_UNORDERED)continue;
  }
  float point[4],direction[4],distance;
  if(!ssx3_world_sphere_triangle_contact(body,first[t],second[t],third[t],normal,point,direction,&distance))continue;
  if(*count==capacity)return ENOSPC;
  const float step=fine?0x1.c71c72p-4f:0x1.555556p-2f,half=fine?0x1.c71c72p-5f:0x1.555556p-3f;
  struct ssx3_world_contact *out=&records[(*count)++];memset(out,0,sizeof *out);
  memcpy(out->point,point,16);memcpy(out->normal,direction,16);
  memcpy(out->auxiliary0,zero,16);memcpy(out->auxiliary1,zero,16);
  out->distance=distance;out->kind=2;out->material=(int16_t)patch->spatial.kind;
  out->part=-1;out->triangle=-1;out->patch=patch;
  out->coordinates[0]=ssx3_native_original_mul_add_f32((float)i,step,half);
  out->coordinates[1]=ssx3_native_original_mul_add_f32((float)j,step,half);
  if(hint&&candidate>=0)ssx3_player_intersect_hint_set(hint,patch,(uint16_t)i,(uint16_t)j,(uint8_t)t,fine);
  return 0;
 }
 return 0;
}
