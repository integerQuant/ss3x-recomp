#include "rendering/startup/initial_raster.h"
#include "rendering/startup/graphics_owner.h"

/* 1C6EE0..1C702B. Each stage is initialized and unbound before the next
 * stage; actual texture-release failures stop the native operation. The
 * original 22D430(0x11) selects SDK deferred packet emission. Native draws
 * instead snapshot the actual raster/material fields into the Vulkan draw
 * owner, and present is a real native operation; no SDK packet cache or
 * synthetic completion is retained here. This candidate may be activated
 * only after the remaining direct and queued game draw consumers have been
 * converted to those native owners. Smooth interpolation is supplied by the
 * authored Vulkan pipelines. */
int ssx3_renderer_initialize_device_services(struct ssx3_renderer *r)
{
 if (!r || !r->graphics || !r->owner || !r->globals || r->native_error)
  return 0;
 if (!ssx3_renderer_initialize_sampler_fields(r)) return 0;
 ssx3_renderer_initialize_raster_fields(r);
 return 1;
}
