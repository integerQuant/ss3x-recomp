#include "physics/contacts/collision.h"
#include "scene/spatial/spatial_classify.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
/* 1F2AC0: the caller has already admitted the real Player sphere backing. */
int ssx3_player_collision_bounds(const struct ssx3_player_collision_body *b,
 struct ssx3_scene_spatial_box *out)
{
 if(!b||!out||!b->configured)return EINVAL;
 float lo[4]={1.0e10f,1.0e10f,1.0e10f,1.0f};
 float hi[4]={-1.0e10f,-1.0e10f,-1.0e10f,1.0f};
 uint32_t mask=b->selection_mask;
 if(!mask){
  __m128 v=_mm_loadu_ps(b->root.center);
  __m128 r=_mm_set_ps(0,b->root.radius,b->root.radius,b->root.radius);
  _mm_storeu_ps(lo,_mm_sub_ps(v,r));_mm_storeu_ps(hi,_mm_add_ps(v,r));
 }else for(int32_t i=0;i<b->count;i++)if(mask&(UINT32_C(1)<<((uint32_t)i&31u))){
  const struct ssx3_grid_collision_sphere *s=&b->parts[i];float a[4],z[4];
  __m128 v=_mm_loadu_ps(s->center),r=_mm_set_ps(1.0f,s->radius,s->radius,s->radius);
  _mm_storeu_ps(a,_mm_sub_ps(v,r));
  for(unsigned j=0;j<3;j++)if(ssx3_native_original_compare_f32(a[j],lo[j])==SSX3_NUM_LESS)lo[j]=a[j];
  _mm_storeu_ps(z,_mm_add_ps(v,r));
  for(unsigned j=0;j<3;j++)if(ssx3_native_original_compare_f32(z[j],hi[j])==SSX3_NUM_GREATER)hi[j]=z[j];
 }
 memcpy(out->minimum,lo,sizeof lo);memcpy(out->maximum,hi,sizeof hi);return 0;
}
