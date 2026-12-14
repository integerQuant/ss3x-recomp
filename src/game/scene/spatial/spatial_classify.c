#include "scene/spatial/spatial_classify.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
static int32_t plus_one(int32_t value)
{
 uint32_t bits;memcpy(&bits,&value,sizeof bits);++bits;
 int32_t result;memcpy(&result,&bits,sizeof result);return result;
}
/* Original 1F7740. Do not fold comparisons: FCOMP short-circuits and the
 * original final containment check reads Y twice. */
enum ssx3_scene_spatial_relation ssx3_scene_spatial_classify(
 const struct ssx3_scene_spatial_cell *cell,const struct ssx3_scene_spatial_box *box)
{
 uint32_t scale_bits=((uint32_t)cell->level+127u)<<23;
 float scale;memcpy(&scale,&scale_bits,sizeof scale);
 const float overlap=0x1.99999ap-3f;
 float low=ssx3_native_original_sub_mul_f32(ssx3_native_original_i32_f32(cell->x),overlap,scale);
 if(ssx3_native_original_compare_f32(box->maximum[0],low)==SSX3_NUM_LESS)return SSX3_SCENE_SPATIAL_OUTSIDE;
 low=ssx3_native_original_sub_mul_f32(ssx3_native_original_i32_f32(cell->y),overlap,scale);
 if(ssx3_native_original_compare_f32(box->maximum[1],low)==SSX3_NUM_LESS)return SSX3_SCENE_SPATIAL_OUTSIDE;
 low=ssx3_native_original_sub_mul_f32(ssx3_native_original_i32_f32(cell->z),overlap,scale);
 if(ssx3_native_original_compare_f32(box->maximum[2],low)==SSX3_NUM_LESS)return SSX3_SCENE_SPATIAL_OUTSIDE;
 float high_x=ssx3_native_original_add_mul_f32(ssx3_native_original_i32_f32(plus_one(cell->x)),overlap,scale);
 if(ssx3_native_original_compare_f32(box->minimum[0],high_x)==SSX3_NUM_GREATER)return SSX3_SCENE_SPATIAL_OUTSIDE;
 float high_y=ssx3_native_original_add_mul_f32(ssx3_native_original_i32_f32(plus_one(cell->y)),overlap,scale);
 if(ssx3_native_original_compare_f32(box->minimum[1],high_y)==SSX3_NUM_GREATER)return SSX3_SCENE_SPATIAL_OUTSIDE;
 float high_z=ssx3_native_original_add_mul_f32(ssx3_native_original_i32_f32(plus_one(cell->z)),overlap,scale);
 if(ssx3_native_original_compare_f32(box->minimum[2],high_z)==SSX3_NUM_GREATER)return SSX3_SCENE_SPATIAL_OUTSIDE;
 if(ssx3_native_original_compare_f32(box->maximum[0],high_x)==SSX3_NUM_GREATER)return SSX3_SCENE_SPATIAL_PARTIAL;
 if(ssx3_native_original_compare_f32(box->maximum[1],high_y)==SSX3_NUM_GREATER)return SSX3_SCENE_SPATIAL_PARTIAL;
 if(ssx3_native_original_compare_f32(box->maximum[2],high_z)==SSX3_NUM_GREATER)return SSX3_SCENE_SPATIAL_PARTIAL;
 if(ssx3_native_original_compare_f32(box->minimum[0],high_x)==SSX3_NUM_LESS)return SSX3_SCENE_SPATIAL_PARTIAL;
 if(ssx3_native_original_compare_f32(box->minimum[1],high_y)==SSX3_NUM_LESS)return SSX3_SCENE_SPATIAL_PARTIAL;
 if(ssx3_native_original_compare_f32(box->minimum[1],high_y)==SSX3_NUM_LESS)return SSX3_SCENE_SPATIAL_PARTIAL;
 return SSX3_SCENE_SPATIAL_INSIDE;
}
