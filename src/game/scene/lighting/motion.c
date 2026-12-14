#include "scene/lighting/motion.h"
#include "services/numeric/renderer_numeric.h"
/* Original packed SSE instruction/operand order is significant for NaNs,
 * exception flags and non-associative addition. Thread policy is fixed. */
void ssx3_scene_light_motion(const float current[4],const float previous[4],
 int *moved_ten,int *moved_five_hundred)
{
 float lanes[4];
 __asm__ volatile(
  "movups (%1), %%xmm0\n\t"
  "movups (%2), %%xmm1\n\t"
  "subps %%xmm1, %%xmm0\n\t"
  "mulps %%xmm0, %%xmm0\n\t"
  "movaps %%xmm0, %%xmm1\n\t"
  "shufps $0xb1, %%xmm0, %%xmm1\n\t"
  "addps %%xmm1, %%xmm0\n\t"
  "movaps %%xmm0, %%xmm1\n\t"
  "shufps $0x4e, %%xmm0, %%xmm1\n\t"
  "addps %%xmm1, %%xmm0\n\t"
  "sqrtps %%xmm0, %%xmm0\n\t"
  "movups %%xmm0, (%0)"
  : : "r"(lanes),"r"(current),"r"(previous) : "xmm0","xmm1","memory");
 *moved_ten=ssx3_native_original_compare_f32(lanes[0],10.0f)==SSX3_NUM_GREATER;
 *moved_five_hundred=ssx3_native_original_compare_f32(lanes[0],500.0f)==SSX3_NUM_GREATER;
}
