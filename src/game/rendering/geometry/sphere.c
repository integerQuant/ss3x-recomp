#include "rendering/geometry/sphere.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>

static void sphere_vertex(struct ssx3_native_sphere *s,struct ssx3_vk_sphere_vertex *mapping,
 float latitude,float longitude,float u,float v)
{
 struct ssx3_vk_sphere_vertex *out=&mapping[s->count];
 float z=ssx3_native_original_cos_f32(latitude);
 float square=ssx3_native_original_one_minus_square(z);
 out->position[2]=z;
 float radius=ssx3_native_original_sqrt_f32(square);
 float cosine=ssx3_native_original_cos_f32(longitude);
 out->position[0]=ssx3_native_original_mul_f32(cosine,radius);
 radius=ssx3_native_original_sqrt_f32(square);
 float sine=ssx3_native_original_sin_f32(longitude);
 out->position[1]=ssx3_native_original_mul_f32(sine,radius);
 out->uv[1]=v;out->uv[0]=u;
 ++s->count;
}
int ssx3_renderer_sphere_initialize(struct ssx3_renderer *r)
{
 struct ssx3_native_sphere *s=&r->owner->world->sphere;
 if(s->count)return 1;
 if(s->vertices){ssx3_renderer_native_fail(r);return 0;}
 /* 1D3C20 emits four vertices for each of eight by eight cells. The source
  * declaration skips its unused color DWORD; native geometry stores only the
  * actual position and UV fields consumed by the authored sphere pipeline. */
 s->vertices=malloc(256u*sizeof *s->vertices);
 if(!s->vertices){ssx3_renderer_native_fail(r);return 0;}
 if(!ssx3_renderer_frame_lock(r)){ssx3_renderer_native_fail(r);return 0;}
 struct ssx3_vk_sphere_vertex *mapping=s->vertices;
 if(!ssx3_renderer_frame_unlock(r)){ssx3_renderer_native_fail(r);return 0;}
 /* The fresh CPU mapping is exclusively owned through this operation. */
 const float pi=0x1.921fb6p+1f,two_pi=0x1.921fb6p+2f;
 for(int32_t row=0;row<8;row++){
  float row_f=ssx3_native_original_i32_f32(row);
  float latitude=ssx3_native_original_mul_div_f32(row_f,pi,8);
  float v=ssx3_native_original_div_f32(ssx3_native_original_add_f32(row_f,0),8);
  float next_f=ssx3_native_original_i32_f32(row+1);
  float next_latitude=ssx3_native_original_mul_div_f32(next_f,pi,8);
  float next_v=ssx3_native_original_div_f32(ssx3_native_original_add_f32(row_f,1),8);
  for(int32_t column=0;column<8;column++){
   float col_f=ssx3_native_original_i32_f32(column);
   float longitude=ssx3_native_original_mul_div_f32(col_f,two_pi,8);
   float u=ssx3_native_original_div_f32(ssx3_native_original_add_f32(col_f,0),8);
   float next_col_f=ssx3_native_original_i32_f32(column+1);
   float next_longitude=ssx3_native_original_mul_div_f32(next_col_f,two_pi,8);
   float next_u=ssx3_native_original_div_f32(ssx3_native_original_add_f32(col_f,1),8);
   sphere_vertex(s,mapping,latitude,longitude,u,v);
   sphere_vertex(s,mapping,latitude,next_longitude,next_u,v);
   sphere_vertex(s,mapping,next_latitude,next_longitude,next_u,next_v);
   sphere_vertex(s,mapping,next_latitude,longitude,u,next_v);
  }
 }
 if(!ssx3_renderer_frame_lock(r)){ssx3_renderer_native_fail(r);return 0;}
 /* 1C2820 itself is a return. Ending this native CPU write operation needs
  * no invented GPU completion; draw admission later copies the real data. */
 if(!ssx3_renderer_frame_unlock(r)){ssx3_renderer_native_fail(r);return 0;}
 return 1;
}
void ssx3_native_sphere_close(struct ssx3_native_sphere *s)
{
 free(s->vertices);s->vertices=NULL;s->count=0;
}
