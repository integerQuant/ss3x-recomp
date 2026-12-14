#include "physics/world/world_surface_cache.h"
#include "rendering/renderer/grid_cache.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
#define SURFACES 40u
#define HASHES 93u
static float from_bits(uint32_t bits){float f;memcpy(&f,&bits,4);return f;}
static void promote(struct ssx3_world_surface_cache *c,struct ssx3_world_surface_entry *e)
{
 if(c->oldest==e){c->oldest=e->next;return;}
 if(c->oldest->previous==e)return;
 e->previous->next=e->next;e->next->previous=e->previous;
 e->previous=c->oldest->previous;e->next=c->oldest;
 e->previous->next=e;c->oldest->previous=e;
}
static void unhash(struct ssx3_world_surface_cache *c,struct ssx3_world_surface_entry *e)
{
 if(e->key==UINT32_MAX)return;
 struct ssx3_world_surface_entry **p=&c->hash[e->key%HASHES];
 while(*p&&(*p)->key<e->key)p=&(*p)->hash_next;
 if(*p&&(*p)->key==e->key)*p=(*p)->hash_next;
}
static void hash(struct ssx3_world_surface_cache *c,struct ssx3_world_surface_entry *e)
{
 struct ssx3_world_surface_entry **p=&c->hash[e->key%HASHES];
 while(*p&&(*p)->key<=e->key)p=&(*p)->hash_next;
 e->hash_next=*p;*p=e;
}
int ssx3_world_surface_cache_open(struct ssx3_world_surface_cache *c)
{
 if(!c||c->entries||c->hash)return EINVAL;
 c->entries=malloc(SURFACES*sizeof *c->entries);if(!c->entries)return ENOMEM;
 c->hash=calloc(HASHES,sizeof *c->hash);if(!c->hash)return ENOMEM;
 for(unsigned i=0;i<SURFACES;i++){
  struct ssx3_world_surface_entry *e=&c->entries[i];e->key=UINT32_MAX;e->hash_next=NULL;
  e->next=&c->entries[(i+1)%SURFACES];e->previous=&c->entries[(i+SURFACES-1)%SURFACES];
 }
 c->oldest=c->entries;return 0;
}
void ssx3_world_surface_cache_close(struct ssx3_world_surface_cache *c)
{if(c){free(c->hash);free(c->entries);memset(c,0,sizeof *c);}}
static float dot(const float a[4],const float b[4])
{
 __m128 v=_mm_mul_ps(_mm_loadu_ps(a),_mm_loadu_ps(b));
 v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
 return _mm_cvtss_f32(v);
}
static void construct_surface(struct ssx3_world_surface_entry *e,const struct ssx3_renderer_grid_patch *patch)
{
 static const uint32_t basis_bits[10][4]={
  {0,0,0,0x3f800000},{0x3ab3cc07,0x3c4a4588,0x3de38e39,0x3f800000},
  {0x3c33cc07,0x3d4a4588,0x3e638e39,0x3f800000},{0x3d17b427,0x3de38e3a,0x3eaaaaab,0x3f800000},
  {0x3db3cc07,0x3e4a4588,0x3ee38e39,0x3f800000},{0x3e2f9540,0x3e9e0653,0x3f0e38e4,0x3f800000},
  {0x3e97b427,0x3ee38e3a,0x3f2aaaab,0x3f800000},{0x3ef0e65e,0x3f1add3c,0x3f471c72,0x3f800000},
  {0x3f33cc07,0x3f4a4588,0x3f638e39,0x3f800000},{0x3f800000,0x3f800000,0x3f800000,0x3f800000}};
 float basis[10][4];for(unsigned i=0;i<10;i++)for(unsigned j=0;j<4;j++)basis[i][j]=from_bits(basis_bits[i][j]);
 for(unsigned i=0;i<10;i++){
  float projected[4][4];
  for(unsigned k=0;k<4;k++)ssx3_native_project_vector(projected[k],basis[i],&patch->coefficients[k][0][0]);
  for(unsigned j=0;j<10;j++){
   for(unsigned k=0;k<3;k++){
    float column[4]={projected[0][k],projected[1][k],projected[2][k],projected[3][k]};
    e->vertices[i][j][k]=dot(column,basis[j]);
   }
   e->vertices[i][j][3]=1.0f;
  }
 }
 /* 1FBE70 invalidates three lazily calculated values for each real cell. */
 for(unsigned i=0;i<9;i++)for(unsigned j=0;j<9;j++){
  e->fine[i][j].plane[0][0]=1.0e10f;e->fine[i][j].plane[1][0]=1.0e10f;e->fine[i][j].minimum[0]=1.0e10f;
 }
 for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++){
  e->coarse[i][j].plane[0][0]=1.0e10f;e->coarse[i][j].plane[1][0]=1.0e10f;e->coarse[i][j].minimum[0]=1.0e10f;
 }
}
int ssx3_world_surface_cache_get(struct ssx3_world_surface_cache *c,const struct ssx3_renderer_grid_patch *patch,struct ssx3_world_surface_entry **out)
{
 if(!c||!c->entries||!c->hash||!c->oldest||!patch||!out)return EINVAL;*out=NULL;
 uint32_t key=patch->resource_key;struct ssx3_world_surface_entry *e=c->hash[key%HASHES];
 while(e&&e->key<key)e=e->hash_next;
 if(e&&e->key==key){promote(c,e);*out=e;return 0;}
 e=c->oldest;unhash(c,e);e->key=key;hash(c,e);c->oldest=e->next;
 construct_surface(e,patch);*out=e;return 0;
}
/* 1FAC60/1FABA0: cache the source cell's real quad bounds and requested
 * triangle plane. The untouched words remain untouched until first use. */
void ssx3_world_surface_cell_bounds(struct ssx3_world_surface_cell *c,const float a[4],const float b[4],const float d[4],const float e[4])
{
 uint32_t bits;memcpy(&bits,&c->minimum[0],4);if(bits!=UINT32_C(0x501502f9))return;
 __m128 x=_mm_loadu_ps(a),y=_mm_loadu_ps(b),z=_mm_loadu_ps(d),w=_mm_loadu_ps(e);
 __m128 lo=_mm_min_ps(x,y),hi=_mm_max_ps(x,y);
 lo=_mm_min_ps(lo,z);hi=_mm_max_ps(hi,z);lo=_mm_min_ps(lo,w);hi=_mm_max_ps(hi,w);
 _mm_storeu_ps(c->minimum,lo);_mm_storeu_ps(c->maximum,hi);
}
void ssx3_world_surface_cell_plane(float plane[4],const float a[4],const float b[4],const float c[4])
{
 uint32_t bits;memcpy(&bits,&plane[0],4);if(bits!=UINT32_C(0x501502f9))return;
 __m128 x=_mm_sub_ps(_mm_loadu_ps(a),_mm_loadu_ps(b));
 __m128 y=_mm_sub_ps(_mm_loadu_ps(b),_mm_loadu_ps(c));
 __m128 ys=_mm_shuffle_ps(y,y,0xc9);
 __m128 product=_mm_mul_ps(x,ys);
 __m128 other=_mm_mul_ps(ys,_mm_shuffle_ps(x,x,0xd2));
 __m128 cross=_mm_sub_ps(_mm_shuffle_ps(product,product,0xc9),other);
 __m128 v=_mm_mul_ps(cross,cross);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));v=_mm_sqrt_ps(v);
 float len=_mm_cvtss_f32(v);
 if(ssx3_native_original_compare_f32(len,0.1f)==SSX3_NUM_LESS){bits=UINT32_C(0x51ba43b7);memcpy(&plane[0],&bits,4);return;}
 v=_mm_set1_ps(len);__m128 r=_mm_rcp_ps(v);
 __m128 correction=_mm_mul_ps(_mm_mul_ps(v,r),r);
 _mm_storeu_ps(plane,_mm_mul_ps(cross,_mm_sub_ps(_mm_add_ps(r,r),correction)));
}
