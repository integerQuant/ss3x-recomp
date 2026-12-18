#include "rendering/display/graphics_display.h"
#include "rendering/startup/graphics_wait.h"
#include "rendering/renderer/owner.h"
#include "rendering/buffers/targets.h"
#include "rendering/startup/graphics_owner.h"

/* The game and native graphics worker share Vulkan image configuration.
 * Reset uses the normal resource retire/create operation; the old staged
 * reset_loan and its packed expected-value contract are not involved. */
static int request_for_mode(const struct ssx3_native_display_mode *mode,
 struct ssx3_host_graphics_configuration *request)
{
 if(!mode || !mode->width || !mode->height ||
    mode->color_format!=VK_FORMAT_R8G8B8A8_UNORM ||
    mode->depth_format!=VK_FORMAT_D32_SFLOAT_S8_UINT)return 0;
 struct ssx3_host_graphics_configuration q={mode->width,mode->height,mode->color_format,mode->depth_format,VK_SAMPLE_COUNT_1_BIT};
 struct ssx3_host_graphics_plan plan;
 if(ssx3_host_graphics_factory_plan(&q,&plan).code)return 0;
 *request=q;return 1;
}
int ssx3_graphics_display_mode_supported(const struct ssx3_native_display_mode *mode)
{struct ssx3_host_graphics_configuration request;return request_for_mode(mode,&request);}
/* This initial native actor has no prior draw/clear, pending image cleanup
 * or live binding owner. Check once before target teardown; never clean up
 * another operation or perform the source's later sampler unbinds early. */
int ssx3_graphics_display_reset_admit(const struct ssx3_graphics *g)
{
 if(!g || !g->producer || g->failed || g->display_reset_active ||
    g->draw_active || g->clear_active || g->color_target || g->depth_target ||
    g->pending_color || g->pending_depth || g->retired_color || g->retired_depth ||
    g->pending_texture || g->retired_texture ||
    g->draw_color_hold || g->draw_depth_hold)return 0;
 for(unsigned i=0;i<4;i++)if(g->bound_texture[i])return 0;
 if(g->tex_cache_count||g->shadow_target_count||g->saved_color||g->saved_depth)return 0;
 for(unsigned i=0;i<3;i++)if(g->draw_texture_hold[i])return 0;
 return ssx3_startup_native_graphics_operation_pending(g->producer)==0;
}
static void failure(struct ssx3_graphics *g,ssx3_native_graphics_outcome outcome)
{
 if(!g->failed){g->failed=1;g->first_failure=outcome;}
}
int ssx3_graphics_reset_display(struct ssx3_graphics *g,const struct ssx3_native_display_mode *mode)
{
 if(!ssx3_graphics_display_reset_admit(g))return 0;
 struct ssx3_host_graphics_configuration request;
 if(!request_for_mode(mode,&request))return 0;
 if(!ssx3_startup_native_graphics_surface_extent(g->producer,&request.width,&request.height))return 0;
 /* This actor exclusively owns the producer endpoint. Do not appropriate
  * another outstanding native operation as a display-reset continuation. */
 if(ssx3_startup_native_graphics_operation_pending(g->producer)!=0)return 0;
 ssx3_native_graphics_receipt receipt={0};
 ssx3_native_graphics_outcome outcome=ssx3_graphics_join_operation(g->producer,
  ssx3_startup_native_graphics_reset_runtime(g->producer,&request,&receipt),&receipt);
 g->display_reset_active=ssx3_startup_native_graphics_operation_pending(g->producer)>0;
 if(outcome.code || !receipt.complete) {
  if(!outcome.code)outcome.code=SSX3_NATIVE_GRAPHICS_STATE;
  failure(g,outcome);return 0;
 }
 return 1;
}
int ssx3_graphics_settle_display_reset(struct ssx3_graphics *g)
{
 if(!g || !g->producer)return 0;
 if(!g->display_reset_active)return 1;
 ssx3_native_graphics_receipt receipt={0};
 ssx3_native_graphics_outcome outcome=ssx3_graphics_join_operation(g->producer,
  ssx3_startup_native_graphics_resume(g->producer,&receipt),&receipt);
 g->display_reset_active=ssx3_startup_native_graphics_operation_pending(g->producer)>0;
 if(outcome.code){failure(g,outcome);return 0;}
 return !g->display_reset_active;
}
int ssx3_renderer_reset_initial_display(struct ssx3_renderer_owner *owner)
{
 if(!owner)return 0;
 struct ssx3_renderer *r=&owner->renderer;
 struct ssx3_native_display_mode *mode=&owner->world->display_mode;
 if(!ssx3_graphics_display_mode_supported(mode))return 0;
 /* 1BD050 commits the selected game mode before releasing/replacing targets.
  * Mode zero is the title's sole 1B9AE0 mode. The constructor/init caller
  * supplies current_display_mode=-1 at its original source point. */
 if(owner->current_display_mode==0 && !r->graphics->failed &&
    r->default_color_target && r->default_depth_target && r->capture_source)return 1;
 owner->current_display_mode=0;owner->display_mode=mode;
 if(!ssx3_graphics_display_reset_admit(r->graphics))return 0;
 /* Native default wrappers hold actual parent references. Release the
  * renderer's private front handle too: it has no queued readers at this
  * admitted reset point and is overwritten by the source's front reacquire.
  * Other real aliases still prevent lower resource retirement; no guard is
  * weakened to force replacement. */
 if(!ssx3_renderer_default_targets_close(r))return 0;
 if(!ssx3_graphics_reset_display(r->graphics,mode))return 0;
 if(!ssx3_renderer_default_targets_open(r))return 0;
 /* Device reset binds its new implicit back/depth targets. These retained
  * native surfaces implement that actual binding, with real failure cleanup. */
 if(!ssx3_renderer_set_targets(r,r->default_color_target,r->default_depth_target))return 0;
 /* Modern native presentation starts with defined backing. Perform a real
  * GPU clear before the first present/readback; this is resource initialization,
  * with no movie decode, game-frame advancement or fabricated GPU completion. */
 const uint8_t initial_rgba[4]={0,0,0,255};
 return ssx3_renderer_clear(r,initial_rgba,1.0f,0);
}
