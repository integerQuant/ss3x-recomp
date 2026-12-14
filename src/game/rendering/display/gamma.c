#include "rendering/display/gamma.h"
#include "rendering/startup/graphics_owner.h"
#include <string.h>
int ssx3_renderer_gamma_initialize(struct ssx3_renderer *r,const uint8_t curve[256])
{
 uint8_t channels[768];
 for(unsigned i=0;i<256;i++)channels[i]=channels[i+256]=channels[i+512]=curve[i];
 struct ssx3_graphics *g=r->graphics;unsigned same=0;
 ssx3_native_graphics_outcome result=ssx3_startup_native_graphics_gamma_runtime(
  g->producer,channels,1,&same);
 if(result.code==SSX3_NATIVE_GRAPHICS_OK)return 1;
 if(!g->failed){g->failed=1;g->first_failure=result;}
 ssx3_renderer_native_fail(r);return 0;
}
