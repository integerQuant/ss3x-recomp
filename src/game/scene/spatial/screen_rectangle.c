#include "scene/spatial/screen_rectangle.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>

static int32_t component(float value)
{
 uint32_t bits=ssx3_native_original_color_component(value);int32_t result;
 memcpy(&result,&bits,sizeof result);return result;
}
void ssx3_native_produce_screen_rectangle(struct ssx3_renderer *renderer,
 struct ssx3_command_banks *banks,const float lower[2],const float upper[2],
 const float color_argb[4],float depth)
{
 /* Original conversion order is red,green,blue,alpha (source color starts
  * with alpha).212958 is applied after each retained-PC24 multiply. */
 int32_t red=component(color_argb[1]),green=component(color_argb[2]);
 int32_t blue=component(color_argb[3]),alpha=component(color_argb[0]);
 struct ssx3_native_strip_vertex vertices[4];
 for(unsigned i=0;i<4;i++){
  vertices[i].red=red;vertices[i].green=green;vertices[i].blue=blue;vertices[i].alpha=alpha;
  memcpy(&vertices[i].position[0],lower,sizeof(float)*2);
  memcpy(&vertices[i].position[2],&depth,sizeof depth);
 }
 /* The three original48-byte copies precede these corner/UV changes.
  * Only the fields actually consumed by1CFBA0 exist in the native input. */
 memcpy(&vertices[3].position[0],&upper[0],sizeof(float));
 memcpy(&vertices[1].position[0],&upper[0],sizeof(float));
 memcpy(&vertices[3].position[1],&upper[1],sizeof(float));
 memcpy(&vertices[2].position[1],&upper[1],sizeof(float));
 vertices[0].u=0;vertices[0].v=0;
 vertices[1].u=1;vertices[1].v=0;
 vertices[2].u=0;vertices[2].v=1;
 vertices[3].u=1;vertices[3].v=1;
 ssx3_native_produce_strip(renderer,banks,4,vertices);
}
