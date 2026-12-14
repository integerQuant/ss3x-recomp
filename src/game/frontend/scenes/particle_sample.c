#include "frontend/scenes/particle_sample.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
double ssx3_menu_particle_sample(const float values[32768],uint32_t *cursor)
{
 uint32_t index=(*cursor+1u)&0x7fffu;
 *cursor=index;
 /* 1C8990 loads the cursor bits as F32 before the caller discards that
  * result; the load can affect sticky FP exceptions even though it is unused.
  * Native exception visibility requires the shared numeric-policy qualification. */
 float discarded;memcpy(&discarded,&index,sizeof discarded);
 (void)ssx3_native_pc24_load_extended(discarded);
 return ssx3_native_pc24_load_extended(values[index]);
}
float ssx3_menu_particle_gate(const float values[32768],uint32_t *cursor,
 float multiplier,float offset)
{
 double sample=ssx3_menu_particle_sample(values,cursor);
 return ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(sample,multiplier),offset);
}
void ssx3_menu_particle_skip(uint32_t *cursor,uint32_t words)
{*cursor=(*cursor+words)&0x7fffu;}
