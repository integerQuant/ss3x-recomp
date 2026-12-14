#include "rendering/frames/drain.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/frame.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/startup/process_lights.h"
#include <stdatomic.h>
#include <stdio.h>

int ssx3_renderer_frame_ready(struct ssx3_renderer_owner *owner,
 unsigned char *ready)
{
 if(!owner||!ready)return 0;
 struct ssx3_renderer *r=&owner->renderer;
 int lights=ssx3_renderer_process_lights_reset_world(owner->world);
 if(lights!=SSX3_PROCESS_LIGHTS_OK){
  fprintf(stderr,"RENDERER_READY_FAILURE phase=lights status=%d native=%d frame=%d\n",lights,r->native_error,r->frame_number);
  ssx3_renderer_native_fail(r);return 0;
 }
 /* The concrete +1E4 method is the authenticated 1BB5B0→1B2DB0 return. */
 int32_t index=r->frame_number%2;
 if(index<0||!owner->commands.bank[index].records){fprintf(stderr,"RENDERER_READY_FAILURE phase=bank index=%d native=%d frame=%d\n",index,r->native_error,r->frame_number);ssx3_renderer_native_fail(r);return 0;}
 *ready=owner->commands.bank[index].used==0;
 return 1;
}

int ssx3_renderer_drain(struct ssx3_renderer_owner *owner)
{
 if(!owner)return 0;
 if(owner->fatal_quiesced)return 1;
 struct ssx3_renderer *r=&owner->renderer;
 ssx3_native_renderer_frame(r,&owner->commands);
 if(ssx3_renderer_has_error(r)){fprintf(stderr,"RENDERER_DRAIN_FAILURE phase=frame native=%d frame=%d\n",r->native_error,r->frame_number);return 0;}

 /* The native grid binding is the one live Source-side stream selection.
  * Submitted Vulkan draws own their copied buffers through their real fences;
  * removing this CPU selection neither waits for nor completes those draws. */
 if(!ssx3_renderer_grid_unbind(r)){fprintf(stderr,"RENDERER_DRAIN_FAILURE phase=grid_unbind native=%d frame=%d\n",r->native_error,r->frame_number);ssx3_renderer_native_fail(r);return 0;}
 for(unsigned stage=0;stage<4;stage++)
  if(!ssx3_renderer_bind_texture_selector(r,stage,-1)) {
   fprintf(stderr,"RENDERER_DRAIN_FAILURE phase=texture_unbind stage=%u native=%d frame=%d\n",stage,r->native_error,r->frame_number);ssx3_renderer_native_fail(r);return 0;
  }

 for(;;) {
  unsigned char ready=0;
  if(!ssx3_renderer_frame_ready(owner,&ready))return 0;
  if(ready)return 1;
  atomic_signal_fence(memory_order_seq_cst);
 }
}
