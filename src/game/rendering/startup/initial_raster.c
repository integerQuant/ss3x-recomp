#include "rendering/startup/initial_raster.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/renderer/owner.h"
#include <stddef.h>
/* 1C6EE0..1C7017: these fields are consumed by actual native draws. The
 * source's smooth shading is a native pipeline property. Other device state
 * must be admitted by its actual owner. */
int ssx3_renderer_initialize_sampler_fields(struct ssx3_renderer *r)
{
 for(unsigned stage=0;stage<4;stage++) {
  ssx3_native_sampler_initial_filter(&r->graphics->raster,stage);
  if(!ssx3_graphics_bind_texture(r->graphics,stage,NULL))return 0;
 }
 return 1;
}

/* The source applies its device mode between the stage initialization and
 * these raster values. Its real owner must perform that operation first. */
void ssx3_renderer_initialize_raster_fields(struct ssx3_renderer *r)
{
 struct ssx3_native_raster *s=&r->graphics->raster;
 s->cull=SSX3_CULL_NONE;
 s->blend_enabled=1;
 ssx3_native_stencil_init(s);
 ssx3_renderer_set_depth_mode(r,r->owner->world->depth_mode);
 r->globals->native_fog.enabled=1;
 r->globals->fog_dirty=1;
 s->color_write=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT;
}
