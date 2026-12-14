#include "player/physics/bounds.h"
#include "physics/contacts/collision.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
#include <xmmintrin.h>
static void include(float lo[4],float hi[4],__m128 value)
{
 float v[4];_mm_storeu_ps(v,value);
 for(unsigned i=0;i<3;i++)
  if(ssx3_native_original_compare_f32(lo[i],v[i])==SSX3_NUM_GREATER)lo[i]=v[i];
 for(unsigned i=0;i<3;i++)
  if(ssx3_native_original_compare_f32(hi[i],v[i])==SSX3_NUM_LESS)hi[i]=v[i];
}
void ssx3_player_update_bounds(struct ssx3_player_motion *motion,float center[4],
 const float axis210[4],const float axis220[4],const float axis230[4],const float *override)
{
 const float *position=override?override:motion->position;
 /* 20E80 snapshots all three live axes before touching the Player's bounds. */
 __m128 v210=_mm_loadu_ps(axis210),v220=_mm_loadu_ps(axis220),v230=_mm_loadu_ps(axis230);
 __m128 large=_mm_mul_ps(v230,_mm_set1_ps(ssx3_native_original_load_store_f32(250.0f)));
 __m128 a=_mm_mul_ps(v210,_mm_set1_ps(ssx3_native_original_load_store_f32(100.0f)));
 __m128 b=_mm_mul_ps(v220,_mm_set1_ps(ssx3_native_original_load_store_f32(150.0f)));
 memcpy(motion->pose_470,position,4*sizeof(float));memcpy(motion->pose_460,position,4*sizeof(float));
 __m128 p=_mm_loadu_ps(position),v;
 v=_mm_add_ps(_mm_add_ps(_mm_add_ps(p,b),a),large);include(motion->pose_460,motion->pose_470,v);
 __m128 small=_mm_mul_ps(v230,_mm_set1_ps(ssx3_native_original_load_store_f32(50.0f)));
 v=_mm_sub_ps(_mm_add_ps(_mm_add_ps(p,b),a),small);include(motion->pose_460,motion->pose_470,v);
 v=_mm_add_ps(_mm_sub_ps(_mm_add_ps(p,b),a),large);include(motion->pose_460,motion->pose_470,v);
 v=_mm_sub_ps(_mm_sub_ps(_mm_add_ps(p,b),a),small);include(motion->pose_460,motion->pose_470,v);
 v=_mm_add_ps(_mm_add_ps(_mm_sub_ps(p,b),a),large);include(motion->pose_460,motion->pose_470,v);
 v=_mm_sub_ps(_mm_add_ps(_mm_sub_ps(p,b),a),small);include(motion->pose_460,motion->pose_470,v);
 v=_mm_add_ps(_mm_sub_ps(_mm_sub_ps(p,b),a),large);include(motion->pose_460,motion->pose_470,v);
 v=_mm_sub_ps(_mm_sub_ps(_mm_sub_ps(p,b),a),small);include(motion->pose_460,motion->pose_470,v);
 memcpy(center,position,4*sizeof(float));center[3]=250.0f;
}
