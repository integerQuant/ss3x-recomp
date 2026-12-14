#include "scene/particles/attachment.h"
#include "frontend/scenes/particles.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>

static float random_value(uint32_t *state)
{
 *state=(*state*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff);
 *state|=UINT32_C(0x3f800000);
 float value;memcpy(&value,state,sizeof value);return value;
}
int ssx3_menu_particle_attachment_vector(struct ssx3_menu_particle_collection *list,
 const struct ssx3_menu_particle_effect *effect,uint32_t *rng,float out[4])
{
 if(!list||!effect||!effect->preset||!rng||!out)return 0;
 memcpy(out,effect->preset->attachment_offset,3*sizeof(float));out[3]=1.0f;
 if(effect->attachment_identifier==25) {
  list->special_attachment_active=1;
  float first=random_value(rng);
  double fraction=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(first),1.0f);
  float second=random_value(rng);
  double x=ssx3_native_pc24_mul_extended(fraction,170.0f);
  x=ssx3_native_pc24_add_memory_extended(x,out[0]);
  out[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(x,85.0f));
  double z=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(second),1.0f);
  z=ssx3_native_pc24_mul_extended(z,28.0f);
  z=ssx3_native_pc24_add_memory_extended(z,out[2]);
  out[2]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(z,14.0f));
 } else if(effect->attachment_identifier==23)
  out[0]=ssx3_native_original_add_f32(out[0],75.0f);
 else if(effect->attachment_identifier==24)
  out[0]=ssx3_native_original_sub_f32(out[0],75.0f);
 return 1;
}

#include "frontend/scenes/mesh_scene.h"
#include <xmmintrin.h>
/* Source adds position as the SSE destination and transformed offset as the
 * source; preserve operand order for NaN payload and exception behavior. */
static __m128 ordered_add(__m128 a,__m128 b)
{
 __asm__("addps %1,%0" : "+x"(a) : "x"(b));
 return a;
}
int ssx3_menu_particle_attachment_position(const struct ssx3_menu_particle_collection *list,
 const struct ssx3_menu_particle_effect *effect,const struct ssx3_menu_mesh_scene *scene,
 const float origin[4],float offset[4],float position[4])
{
 if(!list||!effect||!scene||!origin||!offset||!position)return 0;
 for(unsigned i=0;i<3;i++)offset[i]=ssx3_native_original_mul_f32(offset[i],scene->scale[i]);
 if(!ssx3_native_float_equal(offset[0],0.0f)||!ssx3_native_float_equal(offset[1],0.0f)||
    !ssx3_native_float_equal(offset[2],0.0f)) {
  if(!list->bones_resolved||effect->attachment_identifier<0||effect->attachment_identifier>=26)return 0;
  int32_t bone=list->bone_indices[effect->attachment_identifier];
  if(bone<0||(size_t)bone>=scene->pose_count||!scene->pose_current)return 0;
  float matrix[16],transformed[4];
  memcpy(matrix,scene->pose_current[bone],12*sizeof(float));
  memcpy(matrix+12,origin,4*sizeof(float));
  ssx3_native_project_vector(transformed,offset,matrix);
  memcpy(offset,transformed,sizeof transformed);
  _mm_storeu_ps(position,ordered_add(_mm_loadu_ps(position),_mm_loadu_ps(offset)));
 }
 return 1;
}
