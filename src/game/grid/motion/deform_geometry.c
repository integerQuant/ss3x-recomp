#include "grid/motion/deform_geometry.h"
#include "grid/objects/object_quad.h"
#include "grid/motion/deform_segments.h"
#include "rendering/renderer/owner.h"
#include "scene/spatial/spatial_query.h"
#include <xmmintrin.h>
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static float sub(float a,float b)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(a,b));}
static float mul(float a,float b)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(a),b));}
static float add(float a,float b)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(a),b));}
static float interpolate(float a,float b,float index,float step)
{return add(a,mul(mul(sub(b,a),index),step));}
/* 1E1500 color path retains the intermediates in PC24, and multiplies by
 * step before index; unlike positions/UV it spills only the final result. */
static float interpolate_color(float a,float b,float index,float step)
{
 double v=ssx3_native_pc24_sub_extended(b,a);
 v=ssx3_native_pc24_mul_extended(v,step);
 v=ssx3_native_pc24_mul_extended(v,index);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(v,a));
}
int ssx3_grid_deform_geometry_count(int32_t count)
{
 if(count<2)return EINVAL;
 if((uint32_t)count>((uint32_t)UINT16_MAX+1u)/2u)return EOVERFLOW;
 return 0;
}
static void partitions(struct ssx3_grid_deform_geometry *g)
{
 for(size_t group=0;group<g->partition_count;group++){
  size_t first=group*10,end=first+10;if(end>g->triangles)end=g->triangles;
  struct ssx3_grid_collision_partition *p=&g->partitions[group];
  const float *initial=g->vertices[g->indices[first].vertex[0]];
  memcpy(p->minimum,initial,12);memcpy(p->maximum,initial,12);
  for(size_t i=first;i<end;i++)for(unsigned j=0;j<3;j++){
   const float *v=g->vertices[g->indices[i].vertex[j]];
   for(unsigned k=0;k<3;k++){
    if(ssx3_native_original_compare_f32(v[k],p->minimum[k])==SSX3_NUM_LESS)p->minimum[k]=v[k];
    if(ssx3_native_original_compare_f32(v[k],p->maximum[k])==SSX3_NUM_GREATER)p->maximum[k]=v[k];
   }
  }
 }
}
int ssx3_grid_deform_geometry_open(struct ssx3_grid_deform_geometry *g,
 const struct ssx3_grid_object_quad *q,int32_t count)
{
 if(!g||!q||g->vertices||g->planes||g->uv||g->color||g->indices||g->partitions)return EINVAL;
 int e=ssx3_grid_deform_geometry_count(count);if(e)return e;
 size_t n=(size_t)count,vertices=n*2,triangles=(n-1)*2;
 g->points=n;g->triangles=triangles;g->partition_count=triangles>10?(triangles+9)/10:0;
 g->vertices=malloc(vertices*sizeof *g->vertices);g->planes=malloc(triangles*sizeof *g->planes);
 g->uv=malloc(vertices*sizeof *g->uv);g->color=malloc(vertices*sizeof *g->color);
 g->indices=malloc(triangles*sizeof *g->indices);g->partitions=g->partition_count?malloc(g->partition_count*sizeof *g->partitions):NULL;
 if(!g->vertices||!g->planes||!g->uv||!g->color||!g->indices||(g->partition_count&&!g->partitions))return ENOMEM;
 float step=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(
  ssx3_native_pc24_load_extended(1.0f),ssx3_native_original_i32_f32(count-1)));
 for(size_t i=0;i<n;i++){
  float index=ssx3_native_original_i32_f32((int32_t)i);
  for(unsigned side=0;side<2;side++){
   size_t j=i+side*n;unsigned a=2*side,b=a+1;
   for(unsigned k=0;k<3;k++)g->vertices[j][k]=interpolate(q->position[a][k],q->position[b][k],index,step);
   g->vertices[j][3]=1.0f;
   for(unsigned k=0;k<2;k++)g->uv[j][k]=interpolate(q->uv[a][k],q->uv[b][k],index,step);
   g->color[j][0]=1.0f;
   for(unsigned k=1;k<4;k++)g->color[j][k]=interpolate_color(q->color[a][k],q->color[b][k],index,step);
  }
 }
 for(size_t i=0;i<n-1;i++){
  g->indices[2*i].vertex[0]=(uint32_t)i;g->indices[2*i].vertex[1]=(uint32_t)(i+n);g->indices[2*i].vertex[2]=(uint32_t)(i+1);
  g->indices[2*i+1].vertex[0]=(uint32_t)(i+n);g->indices[2*i+1].vertex[1]=(uint32_t)(i+n+1);g->indices[2*i+1].vertex[2]=(uint32_t)(i+1);
 }
 partitions(g);return 0;
}
static __m128 reduce_length(__m128 v)
{
 v=_mm_mul_ps(v,v);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 return _mm_sqrt_ps(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));
}
static __m128 plane(__m128 a,__m128 b,const struct ssx3_render_world *r)
{
 __m128 x=_mm_sub_ps(_mm_mul_ps(_mm_shuffle_ps(b,b,0xc9),_mm_shuffle_ps(a,a,0xd2)),
                      _mm_mul_ps(_mm_shuffle_ps(b,b,0xd2),_mm_shuffle_ps(a,a,0xc9)));
 __m128 q=_mm_mul_ps(x,x);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
 __m128 inv=_mm_rsqrt_ps(q);
 return _mm_mul_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(r->normalization_refinement),
  _mm_mul_ps(_mm_mul_ps(q,inv),inv)),inv),_mm_loadu_ps(r->normalization_half)),x);
}
/* 1E1D60: regenerate vertices/planes and the World-space box from the
 * actor's live segment state. The owner performs the actual scene move and
 * renderer +14 publication after this operation. */
int ssx3_grid_deform_geometry_update(struct ssx3_grid_deform_geometry *g,
 const struct ssx3_grid_deform_segments *s,const float edge20[4],const float edge30[4],
 const float root[16],const struct ssx3_render_world *r,struct ssx3_scene_spatial_box *box,float *packed)
{
 if(!g||!s||!s->nodes||!g->vertices||!g->planes||!g->indices||(g->partition_count&&!g->partitions)||!root||!r||!box||!packed||s->count<2||(size_t)s->count!=g->points)return EINVAL;
 size_t n=g->points;__m128 e20=_mm_loadu_ps(edge20),e30=_mm_loadu_ps(edge30),z=_mm_loadu_ps(r->unit_axes[2]);
 __m128 h20=_mm_mul_ps(z,_mm_shuffle_ps(reduce_length(e20),reduce_length(e20),0));
 __m128 h30=_mm_mul_ps(z,_mm_shuffle_ps(reduce_length(e30),reduce_length(e30),0));
 for(size_t i=0;i<n;i++){
  float cosine,sine;if(!ssx3_native_original_sincos_f32(s->nodes[i].angle,&cosine,&sine))return EDOM;
  __m128 p=_mm_loadu_ps(s->nodes[i].position),c=_mm_set1_ps(cosine),v=_mm_set1_ps(sine);
  _mm_storeu_ps(g->vertices[i],_mm_add_ps(_mm_add_ps(p,_mm_mul_ps(e30,c)),_mm_mul_ps(h30,v)));
  _mm_storeu_ps(g->vertices[i+n],_mm_sub_ps(_mm_add_ps(p,_mm_mul_ps(e20,c)),_mm_mul_ps(h20,v)));
 }
 for(size_t i=0;i+1<n;i++){
  __m128 p=_mm_loadu_ps(g->vertices[i]);
  __m128 a=_mm_sub_ps(_mm_loadu_ps(g->vertices[i+n]),p);
  __m128 b=_mm_sub_ps(_mm_loadu_ps(g->vertices[i+n+1]),p);
  _mm_storeu_ps(g->planes[2*i],plane(a,b,r));
  a=b;b=_mm_sub_ps(_mm_loadu_ps(g->vertices[i+1]),p);
  _mm_storeu_ps(g->planes[2*i+1],plane(a,b,r));
 }
 partitions(g);
 for(unsigned k=0;k<3;k++){box->minimum[k]=1.0e10f;box->maximum[k]=-1.0e10f;}
 box->minimum[3]=box->maximum[3]=1.0f;
 for(size_t i=0;i<n*2;i++){
  const float *v=g->vertices[i];for(unsigned k=0;k<3;k++)packed[3*i+k]=v[k];
  __m128 x=_mm_mul_ps(_mm_loadu_ps(root),_mm_set1_ps(v[0]));
  __m128 y=_mm_mul_ps(_mm_loadu_ps(root+4),_mm_set1_ps(v[1]));
  __m128 z0=_mm_mul_ps(_mm_loadu_ps(root+8),_mm_set1_ps(v[2]));
  __m128 w=_mm_mul_ps(_mm_loadu_ps(root+12),_mm_set1_ps(v[3]));float world[4];
  _mm_storeu_ps(world,_mm_add_ps(w,_mm_add_ps(z0,_mm_add_ps(y,x))));
  for(unsigned k=0;k<3;k++){
   if(ssx3_native_original_compare_f32(world[k],box->minimum[k])==SSX3_NUM_LESS)box->minimum[k]=world[k];
   if(ssx3_native_original_compare_f32(world[k],box->maximum[k])==SSX3_NUM_GREATER)box->maximum[k]=world[k];
  }
 }
 return 0;
}
int ssx3_grid_deform_geometry_seed(const struct ssx3_grid_deform_geometry *g,
 struct ssx3_grid_deform_segments *s,float edge20[4],float edge30[4])
{
 if(!g||!s||!s->nodes||!g->vertices||!edge20||!edge30)return EINVAL;
 if(s->count<2||(size_t)s->count!=g->points)return EINVAL;
 __m128 half=_mm_set1_ps(0.5f);
 for(size_t i=0;i<g->points;i++){
  __m128 a=_mm_loadu_ps(g->vertices[i]),b=_mm_loadu_ps(g->vertices[i+g->points]);
  _mm_storeu_ps(s->nodes[i].position,_mm_add_ps(a,_mm_mul_ps(_mm_sub_ps(b,a),half)));
 }
 __m128 center=_mm_loadu_ps(s->nodes[0].position);
 _mm_storeu_ps(edge30,_mm_sub_ps(_mm_loadu_ps(g->vertices[0]),center));
 _mm_storeu_ps(edge20,_mm_sub_ps(_mm_loadu_ps(g->vertices[g->points]),center));
 return 0;
}
void ssx3_grid_deform_geometry_close(struct ssx3_grid_deform_geometry *g)
{if(g){free(g->vertices);free(g->planes);free(g->uv);free(g->color);free(g->indices);free(g->partitions);memset(g,0,sizeof *g);}}
