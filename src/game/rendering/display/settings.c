#include "rendering/display/settings.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
void ssx3_native_renderer_set_viewport_offset(struct ssx3_renderer_owner *owner,int32_t x,int32_t y)
{
 owner->viewport_offset[0]=ssx3_native_original_i32_f32(x);
 owner->viewport_offset[1]=ssx3_native_original_i32_f32(y);
}
