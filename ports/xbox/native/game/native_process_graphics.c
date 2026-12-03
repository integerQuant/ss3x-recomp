#include "native_process_graphics.h"

static int completed(struct ssx3_graphics *g,ssx3_native_graphics_outcome result,
 const ssx3_native_graphics_receipt *receipt)
{
 if(!result.code && receipt->complete)return 1;
 if(!result.code)result.code=SSX3_NATIVE_GRAPHICS_STATE;
 if(!g->failed){g->failed=1;g->first_failure=result;}
 return 0;
}
int ssx3_native_process_graphics_initialize(struct ssx3_native_process_graphics *p,
 ssx3_startup_native_graphics *core)
{
 if(!p || !core || p->graphics.producer || p->initialized || p->graphics.failed)return 0;
 struct ssx3_graphics *g=&p->graphics;
 ssx3_native_graphics_outcome result=ssx3_startup_native_graphics_producer_open(core,&g->producer);
 if(result.code){g->failed=1;g->first_failure=result;return 0;}
 /* 205F90 creates this title's actual 640x480 color/depth bundle. The
  * original 23A660 returns the literal 1, and 1D16F0 returns zero without
  * effects. Neither SDK sentinel is a native object or an operation here.
  * 23A590 configures only SDK push-buffer storage; real Vulkan command
  * storage/allocation/failures belong to the native queue implementation. */
 const struct ssx3_host_graphics_configuration configuration={640,480,
  VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_D32_SFLOAT_S8_UINT,VK_SAMPLE_COUNT_1_BIT};
 ssx3_native_graphics_receipt receipt={0};
 result=ssx3_startup_native_graphics_device_create(g->producer,&configuration,&receipt);
 if(!completed(g,result,&receipt))return 0;
 /* Preserve the original three clears and two presentations in source
  * order. These produce actual cleared images and acknowledged WSI work;
  * no startup/visibility/frame completion is synthesized by this caller.
  * 22D430's SDK deferred-emission mode has no native command-state analogue. */
 const ssx3_native_graphics_clear clear={
  .aspects=SSX3_CLEAR_COLOR|SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL,
  .rgba={0,0,0,0},.depth=1.0,.stencil=0};
 result=ssx3_startup_native_graphics_clear(g->producer,&clear,&receipt);
 if(!completed(g,result,&receipt))return 0;
 result=ssx3_startup_native_graphics_present(g->producer,0,&receipt);
 if(!completed(g,result,&receipt))return 0;
 result=ssx3_startup_native_graphics_clear(g->producer,&clear,&receipt);
 if(!completed(g,result,&receipt))return 0;
 result=ssx3_startup_native_graphics_present(g->producer,0,&receipt);
 if(!completed(g,result,&receipt))return 0;
 result=ssx3_startup_native_graphics_clear(g->producer,&clear,&receipt);
 if(!completed(g,result,&receipt))return 0;
 p->initialized=1;return 1;
}
int ssx3_native_process_graphics_close(struct ssx3_native_process_graphics *p)
{
 if(!p)return 0;
 struct ssx3_graphics *g=&p->graphics;
 if(!g->producer)return 1;
 /* This actor exclusively owns the endpoint. Settle its actual admitted
  * request before releasing resources, retaining ownership on any failure.
  * A failure here cannot call another statement in the game initializer. */
 int pending=ssx3_startup_native_graphics_operation_pending(g->producer);
 if(pending<0)return 0;
 if(pending && !g->display_reset_active){
  ssx3_native_graphics_receipt receipt={0};
  ssx3_native_graphics_outcome result=ssx3_startup_native_graphics_resume(g->producer,&receipt);
  if(result.code || ssx3_startup_native_graphics_operation_pending(g->producer)!=0)return 0;
 }
 if(!ssx3_graphics_retry_cleanup(g))return 0;
 uint64_t factory=0,resource=0;uint32_t color=0,phase=0;
 if(!ssx3_startup_native_graphics_producer_resources(g->producer,&factory,&resource,&color,&phase))return 0;
 if(factory || resource){
  ssx3_native_graphics_receipt receipt={0};
  ssx3_native_graphics_outcome result=ssx3_startup_native_graphics_device_destroy(g->producer,&receipt);
  if(!completed(g,result,&receipt))return 0;
 }
 ssx3_native_graphics_outcome result=ssx3_startup_native_graphics_producer_close(&g->producer);
 if(!g->producer)p->initialized=0;
 if(result.code && !g->failed){g->failed=1;g->first_failure=result;}
 return !result.code && !g->producer;
}
