#include "grid/motion/controller_path.h"
#include "grid/motion/path.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <string.h>
#include <xmmintrin.h>
static __m128 transform(const float m[16],float x,float y,float z,float w)
{
 __m128 v=_mm_mul_ps(_mm_loadu_ps(m),_mm_set1_ps(x));
 v=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(m+4),_mm_set1_ps(y)),v);
 v=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(m+8),_mm_set1_ps(z)),v);
 return _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(m+12),_mm_set1_ps(w)),v);
}
int ssx3_grid_controller_path_node_sample(const struct ssx3_grid_path_node *n,float distance,
 float point[4],float velocity[4],float acceleration[4])
{
 if(!n||!point||!velocity||!acceleration)return EINVAL;
 float t=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(distance,n->distance_start));
 const float *c=n->parameter_coefficients;
 double v=ssx3_native_pc24_mul_pair_extended(c[0],t);
 v=ssx3_native_pc24_add_memory_extended(v,c[1]);v=ssx3_native_pc24_mul_extended(v,t);
 v=ssx3_native_pc24_add_memory_extended(v,c[2]);v=ssx3_native_pc24_mul_extended(v,t);
 float u=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(v,c[3]));
 float u2=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(u,u));
 float u3=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(u2,u));
 double d=ssx3_native_pc24_mul_pair_extended(c[0],t);d=ssx3_native_pc24_mul_extended(d,3.0f);
 double twice=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(c[1]),ssx3_native_pc24_load_extended(c[1]));
 d=ssx3_native_pc24_add_registers(d,twice);d=ssx3_native_pc24_mul_extended(d,t);
 float du=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(d,c[2]));
 float six_u=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(u,6.0f));
 float triple_u2=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(u2,3.0f));
 float two_u=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(u),ssx3_native_pc24_load_extended(u)));
 __m128 tangent=transform(n->coefficients,triple_u2,two_u,1.0f,0.0f);
 __m128 acc=_mm_mul_ps(transform(n->coefficients,six_u,2.0f,0.0f,0.0f),_mm_set1_ps(du));
 _mm_storeu_ps(point,transform(n->coefficients,u3,u2,u,1.0f));
 _mm_storeu_ps(velocity,tangent);
 _mm_storeu_ps(acceleration,acc);return 0;
}

int ssx3_grid_controller_path_open(struct ssx3_grid_controller_path *p,struct ssx3_grid_path *path)
{
 if(!p||p->path||!path||!path->ready||!path->count||!path->nodes)return EINVAL;
 if(path->dynamic_borrowers==SIZE_MAX)return EOVERFLOW;
 if(!ssx3_scene_spatial_lifetime_retain(&path->lifetime))return EBUSY;
 struct ssx3_grid_path_node *last=path->nodes;
 for(size_t i=1;i<path->count;i++){if(!last->next){ssx3_scene_spatial_lifetime_release(&path->lifetime);return ENODATA;}last=last->next;}
 ++path->dynamic_borrowers;p->path=path;p->current=path->nodes;p->index=0;
 p->total=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(last->distance_length),last->distance_start);
 return 0;
}
void ssx3_grid_controller_path_close(struct ssx3_grid_controller_path *p)
{
 if(!p||!p->path)return;struct ssx3_grid_path *path=p->path;
 memset(p,0,sizeof *p);--path->dynamic_borrowers;ssx3_scene_spatial_lifetime_release(&path->lifetime);
}
int ssx3_grid_controller_path_sample(struct ssx3_grid_controller_path *p,float distance,
 float point[4],float velocity[4],float acceleration[4])
{
 if(!p||!p->path||!p->current||!point||!velocity||!acceleration)return EINVAL;
 float ratio=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(distance),p->total);
 float turns=floorf(ratio);
 double product=ssx3_native_pc24_mul_pair_extended(turns,p->total);
 float wrapped=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(product,distance));
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(wrapped,p->current->distance_start);
 while(order==SSX3_NUM_LESS&&p->current->previous){p->current=p->current->previous;--p->index;
  order=ssx3_native_original_compare_f32(wrapped,p->current->distance_start);}
 while(p->current->next){order=ssx3_native_original_compare_f32(wrapped,p->current->next->distance_start);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)break;
  p->current=p->current->next;++p->index;}
 return ssx3_grid_controller_path_node_sample(p->current,wrapped,point,velocity,acceleration);
}
