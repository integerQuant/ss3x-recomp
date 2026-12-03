#include "native_mesh_strip_effect_owner.h"
#include <stdlib.h>

/* 1D81A0 transfers the drawable to the process deferred list before freeing
 * the effect-owned CPU positions. The drawable's own indices and group
 * backing remain owned by the queued drawable until its real destruction. */
int ssx3_mesh_strip_effect_release(struct ssx3_mesh_strip_effect_owner *effect)
{
 if(!effect)return 0;
 if(effect->drawable && !ssx3_renderer_defer_mesh_strip(&effect->drawable))return 0;
 free(effect->positions);effect->positions=NULL;
 return 1;
}
