#include "player/physics/transform.h"
#include "player/animation/pose_math.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
#include <xmmintrin.h>
void ssx3_player_transform_inverse(float out[8],const float input[8],
 const float origin[4],const float zero[4])
{
 float inverse[4],shifted[4],rotated[4];
 for(unsigned i=0;i<3;i++)inverse[i]=ssx3_native_original_negate_f32(input[4+i]);
 inverse[3]=input[7];
 _mm_storeu_ps(shifted,_mm_sub_ps(_mm_loadu_ps(input),_mm_loadu_ps(origin)));
 ssx3_animation_rotate_vector(rotated,inverse,shifted);
 _mm_storeu_ps(out,_mm_add_ps(_mm_sub_ps(_mm_loadu_ps(zero),_mm_loadu_ps(rotated)),_mm_loadu_ps(origin)));
 memcpy(out+4,inverse,sizeof inverse);
}
void ssx3_player_transform_multiply(float out[8],const float left[8],
 const float right[8],const float origin[4])
{
 float quaternion[4],shifted[4],rotated[4];
 ssx3_animation_quaternion_product(quaternion,left+4,right+4);
 _mm_storeu_ps(shifted,_mm_sub_ps(_mm_loadu_ps(right),_mm_loadu_ps(origin)));
 ssx3_animation_rotate_vector(rotated,left+4,shifted);
 _mm_storeu_ps(out,_mm_add_ps(_mm_loadu_ps(rotated),_mm_loadu_ps(left)));
 memcpy(out+4,quaternion,sizeof quaternion);
}
