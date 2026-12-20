#include "physics/triggers/course_trigger_shape.h"
#include "physics/triggers/course_trigger_data.h"
#include "scene/spatial/spatial_classify.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "player/state/process.h"
#include <errno.h>
#include <math.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_course_trigger_shape_bounds(const struct ssx3_course_trigger_record_data *v,struct ssx3_scene_spatial_box *out)
{
 if(!v||!out)return EINVAL;
 if(v->shape!=0&&v->shape!=1)return ENOTSUP;
 /* The ellipsoid test squares each scaled coordinate. A reflected
  * axis therefore has the same extent. Using the signed maximum for
  * all-negative scales inverts the box when Replay publishes it.
  * Leave the authored transform and box-trigger comparisons intact. */
 float extent[3];
 for(unsigned i=0;i<3;i++)extent[i]=v->shape==0?fabsf(v->scale[i]):v->scale[i];
 /* 6D490 retains the selected operand for equal and unordered tests. */
 float radius=extent[2];
 if(ssx3_native_original_compare_f32(extent[0],extent[1])==SSX3_NUM_GREATER){
  if(ssx3_native_original_compare_f32(extent[0],extent[2])==SSX3_NUM_GREATER)radius=extent[0];
 }else if(ssx3_native_original_compare_f32(extent[1],extent[2])==SSX3_NUM_GREATER)radius=extent[1];
 for(unsigned i=0;i<3;i++){
  out->minimum[i]=ssx3_native_original_sub_f32(v->center[i],radius);
  out->maximum[i]=ssx3_native_original_add_f32(v->center[i],radius);
 }
 out->minimum[3]=out->maximum[3]=1.0f;return 0;
}
int ssx3_course_trigger_shape_contains(const struct ssx3_course_trigger_record_data *v,const struct ssx3_render_world *w,struct ssx3_player_process *process,const float position[4],int *inside)
{
 if(!v||!w||!process||!position||!inside)return EINVAL;
 if(v->shape!=0&&v->shape!=1)return ENOTSUP;
 float scale[4];
 for(int i=2;i>=0;i--)scale[i]=v->shape==0?ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),v->scale[i])):1.0f;
 scale[3]=1.0f;
 float matrix[16],rotation[16];
 if(v->shape==0)for(unsigned i=0;i<4;i++)_mm_storeu_ps(matrix+4*i,_mm_mul_ps(_mm_loadu_ps(w->identity_matrix+4*i),_mm_set1_ps(scale[i])));
 else memcpy(matrix,w->identity_matrix,sizeof matrix);
 const unsigned sphere_axis[3]={2,1,0},sphere_order[3]={0,2,1};
 const unsigned box_axis[2]={0,2},box_order[2]={1,0};
 for(unsigned i=0;i<(v->shape==0?3u:2u);i++){
  unsigned axis=v->shape==0?sphere_axis[i]:box_axis[i],order=v->shape==0?sphere_order[i]:box_order[i];
  float a=ssx3_native_original_negate_f32(v->rotation[order]);
  if(!ssx3_native_matrix_axis_angle(rotation,w->unit_axes[axis],a))return EDOM;
  ssx3_native_matrix_multiply(matrix,rotation);
 }
 float translation[4];for(unsigned i=0;i<3;i++)translation[i]=ssx3_native_original_negate_f32(v->center[i]);translation[3]=1.0f;
 ssx3_native_matrix_append_translation(matrix,translation);
 float transformed[4];ssx3_native_project_vector(transformed,position,matrix);
 if(v->shape==1){
  transformed[3]=1.0f;
  float limit[4]={v->scale[0],v->scale[1],v->scale[2],1.0f};
  float negative[4],dplus[4],dminus[4];
  for(unsigned i=0;i<3;i++)negative[i]=ssx3_native_original_negate_f32(limit[i]);negative[3]=1.0f;
  ssx3_native_sse_sub4(dplus,transformed,negative);ssx3_native_sse_sub4(dminus,transformed,limit);
  if(!(process->trigger_box_basis_flags&1u)){
   process->trigger_box_basis_flags|=1u;
   memcpy(process->trigger_box_basis,w->unit_axes,sizeof process->trigger_box_basis);
  }
  for(unsigned i=0;i<3;i++){
   float opposite[4];ssx3_native_sse_sub4(opposite,process->impact_zero_direction,process->trigger_box_basis[i]);
   __m128 a=_mm_mul_ps(_mm_loadu_ps(opposite),_mm_loadu_ps(dplus));
   a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0xb1));a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0x4e));
   if(ssx3_native_original_compare_f32(_mm_cvtss_f32(a),0.0f)==SSX3_NUM_GREATER){*inside=0;return 0;}
   a=_mm_mul_ps(_mm_loadu_ps(process->trigger_box_basis[i]),_mm_loadu_ps(dminus));
   a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0xb1));a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0x4e));
   if(ssx3_native_original_compare_f32(_mm_cvtss_f32(a),0.0f)==SSX3_NUM_GREATER){*inside=0;return 0;}
  }
  *inside=1;return 0;
 }
 double z=ssx3_native_pc24_mul_pair_extended(transformed[2],transformed[2]);
 double y=ssx3_native_pc24_mul_pair_extended(transformed[1],transformed[1]);
 double x=ssx3_native_pc24_mul_pair_extended(transformed[0],transformed[0]);
 double squared=ssx3_native_pc24_add_registers(ssx3_native_pc24_add_registers(z,y),x);
 enum ssx3_numeric_order relation=ssx3_native_pc24_compare_registers(squared,ssx3_native_pc24_load_extended(1.0f));
 *inside=relation==SSX3_NUM_LESS||relation==SSX3_NUM_EQUAL;return 0;
}
