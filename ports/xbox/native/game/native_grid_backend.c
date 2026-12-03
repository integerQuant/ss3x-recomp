#include "native_grid_backend.h"
#include <string.h>
void ssx3_grid_backend_context_initialize(struct ssx3_grid_backend_context *c)
{
 memset(c,0,sizeof *c);c->flags=0x30000;c->first=c->second=-1;
 for(unsigned i=0;i<24;i++){c->ranges[i].distance=1000.0f;c->ranges[i].weight=0.5f;c->ranges[i].index=-1;}
}
