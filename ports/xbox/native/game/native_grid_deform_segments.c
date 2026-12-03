#include "native_grid_deform_segments.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
_Static_assert(sizeof(struct ssx3_grid_deform_segment)==0x50,"Source segment width");
int ssx3_grid_deform_segments_open(struct ssx3_grid_deform_segments *s,
 const struct ssx3_grid_deform_parameters *p,float length,const float zero[4])
{
 if(!s||!p||!zero||s->nodes)return EINVAL;
 /* The complete owner samples a strip with n-1 intervals; other sizes have no
  * admitted mesh owner and remain guarded at construction. */
 if(p->count<2||(size_t)p->count>SIZE_MAX/sizeof *s->nodes)return ENOTSUP;
 s->count=p->count;
 for(unsigned i=0;i<7;i++)s->value[i]=p->value[i];
 s->value[5]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_load_extended(p->value[5]),0x1.0c6f7ap-20f));
 float divisor=ssx3_native_original_i32_f32(p->count-1);
 s->spacing=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(
  ssx3_native_pc24_load_extended(length),divisor));
 s->nodes=malloc((size_t)p->count*sizeof *s->nodes);if(!s->nodes)return ENOMEM;
 for(int32_t i=0;i<p->count;i++){
  struct ssx3_grid_deform_segment *n=&s->nodes[i];
  memcpy(n->position,zero,16);memcpy(n->velocity,zero,16);memcpy(n->force,zero,16);
  n->angle=0.0f;n->angular_velocity=0.0f;n->value_40=0.0f;
 }
 return 0;
}
void ssx3_grid_deform_segments_close(struct ssx3_grid_deform_segments *s)
{if(s){free(s->nodes);memset(s,0,sizeof *s);}}
