#include "host_video_driver.h"
#include "host_frame_present.h"
#include "host_frame_profile.h"
#include "host_video_capabilities.h"
#include "host_video_settings.h"
#include "host_video_limits.h"
#include "host_render_limits.h"
#include "host_video_resolve.h"
#include "gpu_vulkan_antialias.h"
#include <SDL.h>
#include <SDL_vulkan.h>
#include "gpu_vulkan_present.h"
#include "native_render_frame_version.h"
#include "native_render_frame_replay.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
struct device {SDL_Window *window;ssx3_vk_present *vulkan;uint32_t id;uint64_t diagnostic_epoch;};
struct frame {
    struct ssx3_native_render_frame_version *render_version;
    ssx3_gpu_gl_surface *source;
    ssx3_host_graphics_service *service;
    ssx3_graphics_job_ticket job_ticket;
    struct ssx3_graphics_service_readback job;
    struct ssx3_gpu_present_loan *image;
    unsigned char *job_rgba;size_t job_bytes;unsigned job_copied;
    struct ssx3_gpu_gl_view transfer;
    struct ssx3_gpu_gl_draw_view draw;
    struct ssx3_gpu_gl_sequence_view sequence;
    struct ssx3_gpu_gl_draw_record records[8];
    ssx3_frame_clock_frame clock,display_clock;
    struct ssx3_frame_present_receipt receipt,*slot;
    unsigned char *rgba,*staged,*gamma_rgba;size_t staged_bytes,gamma_bytes;
    unsigned acknowledged,abandoned,present_accepted,source_scale;
};
struct video_snapshot {struct ssx3_host_video_preferences value;SDL_DisplayMode explicit_mode;Uint32 flags;uint32_t drawable_width,drawable_height,desktop_refresh;};
struct reader {struct ssx3_frame_present_view *slot;struct ssx3_frame_present_view exact;};
struct ssx3_host_frame_present {
    ssx3_host_frame_present **owner;
    pthread_mutex_t lock;pthread_t thread;
    struct ssx3_frame_present_options options;
    struct ssx3_frame_present_error resize_error;
    struct video_snapshot video_committed,video_before;
    struct ssx3_host_video_preferences video_request,video_target,windowed;
    unsigned video_valid,video_fallback,video_mode_issued,video_force_fallback;
    enum ssx3_host_video_presentation presentation;
    struct ssx3_host_video_quality quality;
    uint32_t physics_hz,frame_limit;
    unsigned source_scale,source_samples;
    uint32_t resize_width,resize_height;
    uint64_t resize_started;
    unsigned resize_reverting,resize_reverted,resize_observed,initial_recovered;
    struct device *device,*next_device;
    struct ssx3_vk_context shared;
    ssx3_host_frame_clock *clock,*display_clock;
    ssx3_frame_clock_frame display_receipt;
    struct ssx3_native_render_frame_replay *display_replay;
    struct ssx3_vk_runtime_pipeline_cache *display_pipeline_cache;
    struct ssx3_vk_image *display_image;
    unsigned display_phase,gamma_pending,gamma_applied,gamma_committed,gamma_stopped;
    enum ssx3_frame_present_code gamma_stop_code;struct ssx3_frame_present_error gamma_stop_error;
    unsigned char pending_gamma[768];
    unsigned char *gamma_pending_rgba,*gamma_pending_readback;size_t gamma_pending_bytes;
    struct frame *current,*candidate;
    struct ssx3_native_render_frame_version *retired_version;
    struct reader readers[16];
    struct ssx3_frame_present_error error;
    struct ssx3_vk_present_terminal terminal;
    uint64_t generation,publication,next_lease,discarded;
    unsigned video,paused,closing,resize_stage;
    unsigned char gamma_bytes768[768];
    unsigned char gamma_effective[768];
    struct ssx3_frame_gamma_receipt gamma_exact,*gamma_slot;
    uint64_t gamma_generation,gamma_lease;uint32_t gamma_window_id;unsigned gamma_runtime_active;
};
static atomic_uint_fast64_t generations=1;
static void compose_gamma(unsigned char out[768],const unsigned char *authored,uint32_t brightness)
{
 if(brightness==100){if(authored)memcpy(out,authored,768);else for(unsigned i=0;i<768;i++)out[i]=(unsigned char)i;return;}
 double exponent=100.0/(double)brightness;
 for(unsigned i=0;i<768;i++){
  unsigned value=authored?authored[i]:(unsigned char)i;
  double adjusted=pow((double)value/255.0,exponent)*255.0;
  out[i]=(unsigned char)(adjusted<=0.0?0:adjusted>=255.0?255:(unsigned)(adjusted+0.5));
 }
}
static void rebuild_gamma(ssx3_host_frame_present *p)
{compose_gamma(p->gamma_effective,p->gamma_window_id?p->gamma_bytes768:NULL,p->quality.brightness);}
static const unsigned char *output_gamma(const ssx3_host_frame_present *p)
{return p->gamma_window_id||p->quality.brightness!=100?p->gamma_effective:NULL;}
static void quality_limits(const ssx3_host_frame_present *p,uint32_t *anisotropy,uint32_t *bias)
{
 const VkPhysicalDeviceLimits *limits=&p->shared.properties.limits;
 *anisotropy=0;*bias=0;
 if(p->shared.enabled_features.samplerAnisotropy&&limits->maxSamplerAnisotropy>=2.0f){
  *anisotropy=limits->maxSamplerAnisotropy>=16.0f?16:limits->maxSamplerAnisotropy>=8.0f?8:limits->maxSamplerAnisotropy>=4.0f?4:2;}
 if(limits->maxSamplerLodBias>0.0f)*bias=limits->maxSamplerLodBias>=2.0f?8:(uint32_t)(limits->maxSamplerLodBias*4.0f);
}
static int render_limits(const ssx3_host_frame_present *p,uint32_t *width,uint32_t *height)
{
 const VkPhysicalDeviceLimits *l=&p->shared.properties.limits;
 uint32_t w=l->maxImageDimension2D,h=w;
 if(w>l->maxFramebufferWidth)w=l->maxFramebufferWidth;if(h>l->maxFramebufferHeight)h=l->maxFramebufferHeight;
 if(w>l->maxViewportDimensions[0])w=l->maxViewportDimensions[0];if(h>l->maxViewportDimensions[1])h=l->maxViewportDimensions[1];
 if(w>SSX3_HOST_RENDER_MAX_AXIS)w=SSX3_HOST_RENDER_MAX_AXIS;if(h>SSX3_HOST_RENDER_MAX_AXIS)h=SSX3_HOST_RENDER_MAX_AXIS;
 const VkFormat formats[2]={VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_D32_SFLOAT_S8_UINT};
 const VkImageUsageFlags usage[2]={VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,
  VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT};
 for(unsigned i=0;i<2;i++){
  VkImageFormatProperties properties;
  VkResult result=vkGetPhysicalDeviceImageFormatProperties(p->shared.physical,formats[i],VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,usage[i],0,&properties);
  if(result!=VK_SUCCESS||!(properties.sampleCounts&VK_SAMPLE_COUNT_1_BIT))return ENOTSUP;
  if(w>properties.maxExtent.width)w=properties.maxExtent.width;if(h>properties.maxExtent.height)h=properties.maxExtent.height;
 }
 *width=w;*height=h;return w&&h?0:ENOTSUP;
}
static int antialias_limits(ssx3_host_frame_present *p,uint32_t *out)
{
 uint32_t mask=0;enum ssx3_vk_status s=ssx3_vk_antialias_capabilities(&p->shared,&mask);
 if(s==SSX3_VK_BUSY||s==SSX3_VK_TIMEOUT||s==SSX3_VK_NOT_READY)return EAGAIN;
 if(s)return EIO;
 *out=(UINT32_C(1)<<SSX3_HOST_AA_OFF)|(UINT32_C(1)<<SSX3_HOST_AA_SSAA_2X);
 if(mask&(UINT32_C(1)<<SSX3_VK_AA_FXAA))*out|=UINT32_C(1)<<SSX3_HOST_AA_FXAA;
 if(mask&(UINT32_C(1)<<SSX3_VK_AA_SMAA))*out|=UINT32_C(1)<<SSX3_HOST_AA_SMAA;
 s=ssx3_vk_msaa_capabilities(&p->shared,&mask);if(s==SSX3_VK_BUSY||s==SSX3_VK_TIMEOUT||s==SSX3_VK_NOT_READY)return EAGAIN;if(s)return EIO;
 if(mask&(UINT32_C(1)<<2))*out|=UINT32_C(1)<<SSX3_HOST_AA_MSAA_2X;
 if(mask&(UINT32_C(1)<<4))*out|=UINT32_C(1)<<SSX3_HOST_AA_MSAA_4X;
 return 0;
}
static enum ssx3_host_antialiasing observed_antialiasing(enum ssx3_host_antialiasing stored,unsigned scale,unsigned samples)
{return samples==4?SSX3_HOST_AA_MSAA_4X:samples==2?SSX3_HOST_AA_MSAA_2X:scale==2?SSX3_HOST_AA_SSAA_2X:(stored==SSX3_HOST_AA_SSAA_2X||stored==SSX3_HOST_AA_MSAA_2X||stored==SSX3_HOST_AA_MSAA_4X)?SSX3_HOST_AA_OFF:stored;}
static enum ssx3_frame_present_code fail(ssx3_host_frame_present *p,enum ssx3_frame_present_code code,enum ssx3_frame_present_stage stage){
    struct ssx3_vk_error first=p->error.native_error;
    memset(&p->error,0,sizeof p->error);p->error.code=code;p->error.stage=stage;
    p->error.native_error=first;
    p->error.terminal=p->terminal;
    if(code==SSX3_FRAME_PRESENT_SDL)SDL_strlcpy(p->error.sdk_error,SDL_GetError(),sizeof p->error.sdk_error);
    return code;
}
static enum ssx3_frame_present_code enter(ssx3_host_frame_present *p){
    if(!p)return SSX3_FRAME_PRESENT_ARGUMENT;
    if(!pthread_equal(pthread_self(),p->thread))return SSX3_FRAME_PRESENT_THREAD;
    return pthread_mutex_trylock(&p->lock)?SSX3_FRAME_PRESENT_BUSY:SSX3_FRAME_PRESENT_OK;
}
static enum ssx3_frame_present_code leave(ssx3_host_frame_present *p,enum ssx3_frame_present_code c){pthread_mutex_unlock(&p->lock);return c;}
static unsigned readers(ssx3_host_frame_present *p){unsigned n=0;for(unsigned i=0;i<16;i++)n+=p->readers[i].slot!=NULL;return n;}
static int overlap(const void *a,size_t n,const void *b,size_t m){return m&&(uintptr_t)a<(uintptr_t)b+m&&(uintptr_t)b<(uintptr_t)a+n;}
static int frame_destination(const struct frame *f,const void *out,size_t n){
    if(!f)return 1;
    return !overlap(out,n,f->gamma_rgba,f->gamma_bytes)&&!overlap(out,n,f->job_rgba,f->job_bytes)&&!overlap(out,n,f->staged,f->staged_bytes)&&!overlap(out,n,f,sizeof *f)&&!overlap(out,n,f->slot,f->slot?sizeof *f->slot:0)&&
        !overlap(out,n,f->rgba,(size_t)f->receipt.width*f->receipt.height*4)&&
        !overlap(out,n,f->transfer.rgba,f->transfer.bytes)&&!overlap(out,n,f->draw.rgba,f->draw.rgba_bytes)&&
        !overlap(out,n,f->draw.depth,f->draw.depth_bytes)&&
        !overlap(out,n,f->sequence.rgba,f->sequence.rgba_bytes)&&!overlap(out,n,f->sequence.depth,f->sequence.depth_bytes)&&
        !overlap(out,n,f->sequence.records,(size_t)f->sequence.draw_count*sizeof *f->sequence.records);
}
static int destination(ssx3_host_frame_present *p,const void *out,size_t n){
    if(!out||n>UINTPTR_MAX-(uintptr_t)out||overlap(out,n,p,sizeof *p)||overlap(out,n,p->owner,sizeof *p->owner)||
        overlap(out,n,p->device,p->device?sizeof *p->device:0)||overlap(out,n,p->next_device,p->next_device?sizeof *p->next_device:0)||
        !frame_destination(p->current,out,n)||!frame_destination(p->candidate,out,n)||
        (p->gamma_slot&&overlap(out,n,p->gamma_slot,sizeof *p->gamma_slot)))return 0;
    for(unsigned i=0;i<16;i++)if(p->readers[i].slot&&overlap(out,n,p->readers[i].slot,sizeof *p->readers[i].slot))return 0;
    return 1;
}
/* Explicit native fit grid, not a claim about console/SDL filter rules.
 * A zero minor
 * viewport is unsupported; never silently stretch/clamp a missing axis. */
static unsigned fit_filter(const struct ssx3_frame_present_options *o)
{
 return (o->flags&SSX3_FRAME_PRESENT_FIT_LINEAR_OPAQUE)?2u:(o->flags&SSX3_FRAME_PRESENT_FIT_MASK)!=0;
}
static unsigned fit_policy(const struct ssx3_frame_present_options *o,unsigned scale)
{
 return (o->flags&SSX3_FRAME_PRESENT_FIT_LINEAR_OPAQUE)?2u+scale:scale;
}
static int fit_viewport(const struct ssx3_frame_present_options *o,uint32_t w,uint32_t h,
 uint32_t *x,uint32_t *y,uint32_t *vw,uint32_t *vh){
    if(!o->source_width||!o->source_height||o->source_width>SSX3_HOST_RENDER_MAX_AXIS||o->source_height>SSX3_HOST_RENDER_MAX_AXIS)return 0;
    if((uint64_t)w*o->source_height<=(uint64_t)h*o->source_width){
        *vw=w;*vh=(uint32_t)((uint64_t)w*o->source_height/o->source_width);
    }else{*vh=h;*vw=(uint32_t)((uint64_t)h*o->source_width/o->source_height);}
    if(!*vw||!*vh)return 0;
    *x=(w-*vw)/2;*y=(h-*vh)/2;return 1;
}
static int size_ok(const struct ssx3_frame_present_options *o,uint32_t w,uint32_t h){
    if(!(w&&h&&w<=SSX3_HOST_VIDEO_OUTPUT_MAX_AXIS&&h<=SSX3_HOST_VIDEO_OUTPUT_MAX_AXIS&&
         (uint64_t)w*h*4<=SIZE_MAX&&(uint64_t)w*h*4<=o->maximum_readback_bytes))return 0;
    if(o->flags&SSX3_FRAME_PRESENT_FIT_MASK){
        uint32_t x,y,vw,vh;
        if((size_t)w*h*4>o->maximum_staging_bytes||!fit_viewport(o,w,h,&x,&y,&vw,&vh))return 0;
    }
    return 1;
}
static int live(const struct device *d){return d&&d->window&&d->vulkan&&SDL_GetWindowFromID(d->id)==d->window;}
static enum ssx3_frame_present_stage vk_stage(enum ssx3_vk_present_stage stage){
 switch(stage){case SSX3_VK_PRESENT_OPEN:case SSX3_VK_PRESENT_ACQUIRE:return SSX3_FRAME_PRESENT_CREATE;
 case SSX3_VK_PRESENT_UPLOAD:return SSX3_FRAME_PRESENT_UPLOAD;case SSX3_VK_PRESENT_READBACK:return SSX3_FRAME_PRESENT_READBACK;
 case SSX3_VK_PRESENT_RELEASE:case SSX3_VK_PRESENT_RETIRE:return SSX3_FRAME_PRESENT_RELEASE;default:return SSX3_FRAME_PRESENT_COPY;}}
static void sync_terminal(ssx3_host_frame_present *p,struct device *d){
 if(!d||!d->vulkan)return;
 const struct ssx3_vk_present_terminal *t=ssx3_vk_present_terminal(d->vulkan);
 if(t&&t->kind!=SSX3_VK_PRESENT_TERMINAL_NONE){
  if(p->terminal.kind==SSX3_VK_PRESENT_TERMINAL_NONE||
   (p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST&&t->kind==SSX3_VK_PRESENT_TERMINAL_DEVICE_LOST))p->terminal=*t;
  p->closing=1;
 }
 const struct ssx3_vk_error *e=ssx3_vk_present_error(d->vulkan);
 if(e&&e->status&&!p->error.native_error.status)p->error.native_error=*e;
 const struct ssx3_vk_error *cleanup=ssx3_vk_present_cleanup_error(d->vulkan);
 p->error.has_cleanup_error=cleanup!=NULL;memset(&p->error.cleanup_error,0,sizeof p->error.cleanup_error);
 if(cleanup)p->error.cleanup_error=*cleanup;
 p->error.terminal=p->terminal;
}
static enum ssx3_frame_present_code vk_error(ssx3_host_frame_present *p,struct device *d,enum ssx3_vk_status s,enum ssx3_frame_present_stage stage){
 enum ssx3_frame_present_code c=s==SSX3_VK_PIXELS?SSX3_FRAME_PRESENT_PIXELS:SSX3_FRAME_PRESENT_VULKAN;
 fail(p,c,stage);const struct ssx3_vk_error *e=d?ssx3_vk_present_error(d->vulkan):NULL;
 if(e&&!p->error.native_error.status)p->error.native_error=*e;
 else if(!e&&!p->error.native_error.status)p->error.native_error.status=s;
 const struct ssx3_vk_error *cleanup=d?ssx3_vk_present_cleanup_error(d->vulkan):NULL;
 if(p->resize_reverting){
  if(e&&e->status&&memcmp(e,&p->resize_error.native_error,sizeof *e))p->error.native_error=*e;
  else{memset(&p->error.native_error,0,sizeof p->error.native_error);p->error.native_error.status=s;}
 }
 if(cleanup){p->error.cleanup_error=*cleanup;p->error.has_cleanup_error=1;}
 sync_terminal(p,d);return c;}
static void recovery_error(ssx3_host_frame_present *p,const struct ssx3_frame_present_error *original,enum ssx3_frame_present_code code)
{
 struct ssx3_frame_present_error recovery=p->error;p->error=*original;
 p->error.resize_recovery_code=code;p->error.resize_recovery_stage=recovery.stage;
 p->error.resize_recovery_native_error=recovery.has_cleanup_error?recovery.cleanup_error:recovery.native_error;
 memcpy(p->error.resize_recovery_sdk_error,recovery.sdk_error,sizeof recovery.sdk_error);
 p->error.terminal=p->terminal;
 if(recovery.has_cleanup_error){p->error.cleanup_error=recovery.cleanup_error;p->error.has_cleanup_error=1;}
}
static enum ssx3_frame_present_code dispose_device(ssx3_host_frame_present *p,struct device *d){
 if(!d||!d->vulkan)return SSX3_FRAME_PRESENT_OK;
 enum ssx3_vk_present_disposal_kind kind=SSX3_VK_PRESENT_DISPOSAL_NONE;
 enum ssx3_vk_status v=ssx3_vk_present_dispose(d->vulkan,&kind);
 sync_terminal(p,d);
 if(v==SSX3_VK_BUSY||v==SSX3_VK_TIMEOUT)return SSX3_FRAME_PRESENT_BUSY;
 if(v)return vk_error(p,d,v,SSX3_FRAME_PRESENT_RELEASE);
 if(kind==SSX3_VK_PRESENT_DISPOSAL_NONE)return fail(p,SSX3_FRAME_PRESENT_STATE,SSX3_FRAME_PRESENT_RELEASE);
 return SSX3_FRAME_PRESENT_OK;
}
static enum ssx3_frame_present_code drop(ssx3_host_frame_present *p,struct device **slot){
 struct device *d=*slot;if(!d)return SSX3_FRAME_PRESENT_OK;
 if(d->vulkan){
  enum ssx3_frame_present_code c=dispose_device(p,d);if(c)return c;
  /* Snapshot terminal before positive helper close can free it. Qualified
   * disposal leaves no native-result work in the idempotent close prefix. */
  enum ssx3_vk_status v=ssx3_vk_present_close(&d->vulkan);if(v==SSX3_VK_BUSY||v==SSX3_VK_TIMEOUT)return SSX3_FRAME_PRESENT_BUSY;if(v)return vk_error(p,d,v,SSX3_FRAME_PRESENT_RELEASE);
 }
 if(d->window&&(!d->id||SDL_GetWindowFromID(d->id)==d->window))SDL_DestroyWindow(d->window);
 free(d);*slot=NULL;return SSX3_FRAME_PRESENT_OK;
}
static int video_capture(ssx3_host_frame_present *p,struct video_snapshot *out)
{
 if(!p->device||!p->device->window)return EINVAL;
 SDL_Window *window=p->device->window;struct video_snapshot next={0};
 int index=SDL_GetWindowDisplayIndex(window);if(index<0)return ENODEV;
 SDL_Rect bounds;SDL_DisplayMode desktop,current;
 const char *name=SDL_GetDisplayName(index);
 if(!name||SDL_GetDisplayBounds(index,&bounds)||SDL_GetDesktopDisplayMode(index,&desktop)||
    SDL_GetCurrentDisplayMode(index,&current)||SDL_GetWindowDisplayMode(window,&next.explicit_mode))return EIO;
 int w=0,h=0,x=0,y=0,dw=0,dh=0;SDL_GetWindowSize(window,&w,&h);SDL_GetWindowPosition(window,&x,&y);
 SDL_Vulkan_GetDrawableSize(window,&dw,&dh);if(w<=0||h<=0)return EAGAIN;
 next.flags=SDL_GetWindowFlags(window);ssx3_host_video_preferences_defaults_geometry(&next.value,(uint32_t)w,(uint32_t)h);
 next.value.presentation=p->presentation;
 next.value.quality=p->quality;
 next.value.physics_hz=p->physics_hz;next.value.frame_limit=p->frame_limit;
 if(p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK){next.value.render_width=p->options.source_width/p->source_scale;next.value.render_height=p->options.source_height/p->source_scale;next.value.aspect=ssx3_host_video_aspect_extent(next.value.render_width,next.value.render_height);next.value.quality.antialiasing=observed_antialiasing(p->quality.antialiasing,p->source_scale,p->source_samples);}
 if((next.flags&SDL_WINDOW_FULLSCREEN_DESKTOP)==SDL_WINDOW_FULLSCREEN_DESKTOP){
  if(desktop.w<=0||desktop.h<=0)return EIO;
  next.value.mode=SSX3_HOST_VIDEO_BORDERLESS;next.value.width=(uint32_t)desktop.w;next.value.height=(uint32_t)desktop.h;
 }else if(next.flags&SDL_WINDOW_FULLSCREEN){
  if(current.w<=0||current.h<=0)return EIO;
  next.value.mode=SSX3_HOST_VIDEO_FULLSCREEN;next.value.width=(uint32_t)current.w;next.value.height=(uint32_t)current.h;
  next.value.format=current.format;next.value.refresh=current.refresh_rate>0?(uint32_t)current.refresh_rate:0;
 }
 if(next.value.mode==SSX3_HOST_VIDEO_WINDOWED&&!(next.flags&(SDL_WINDOW_MAXIMIZED|SDL_WINDOW_MINIMIZED))){
  next.value.window_width=(uint32_t)w;next.value.window_height=(uint32_t)h;
  next.value.window_x=x;next.value.window_y=y;next.value.window_positioned=1;
  if(!p->resize_stage)p->windowed=next.value;
 }
 if((next.value.mode!=SSX3_HOST_VIDEO_WINDOWED||(next.flags&(SDL_WINDOW_MAXIMIZED|SDL_WINDOW_MINIMIZED)))&&p->windowed.window_width&&p->windowed.window_height){
  next.value.window_width=p->windowed.window_width;next.value.window_height=p->windowed.window_height;
  next.value.window_x=p->windowed.window_x;next.value.window_y=p->windowed.window_y;next.value.window_positioned=p->windowed.window_positioned;
 }else if(!next.value.window_positioned){next.value.window_x=x;next.value.window_y=y;next.value.window_positioned=1;}
 struct ssx3_host_video_display display={.name=(char *)name,.bounds={bounds.x,bounds.y,bounds.w,bounds.h}};
 struct ssx3_host_video_capabilities caps={.displays=&display,.display_count=1};
 int e=ssx3_host_video_capabilities_bind_display(&next.value,&caps,0);if(e)return e;next.value.display.ordinal=(uint32_t)index;
 next.drawable_width=dw>0?(uint32_t)dw:0;next.drawable_height=dh>0?(uint32_t)dh:0;
 next.desktop_refresh=desktop.refresh_rate>0?(uint32_t)desktop.refresh_rate:0;
 *out=next;return 0;
}
static int video_controls_equal(const struct ssx3_host_video_preferences *a,const struct ssx3_host_video_preferences *b)
{
 return ssx3_host_video_quality_equal(&a->quality,&b->quality)&&a->aspect==b->aspect&&a->render_width==b->render_width&&a->render_height==b->render_height&&a->mode==b->mode&&a->presentation==b->presentation&&a->width==b->width&&a->height==b->height&&a->refresh==b->refresh&&a->format==b->format&&
  a->display.name_hash==b->display.name_hash&&!strncmp(a->display.name,b->display.name,sizeof a->display.name)&&a->display.ordinal==b->display.ordinal;
}
static int video_request_equal(const struct ssx3_host_video_preferences *a,const struct ssx3_host_video_preferences *b)
{
 return ssx3_host_video_preferences_equal(a,b)&&a->window_width==b->window_width&&a->window_height==b->window_height&&
  a->window_x==b->window_x&&a->window_y==b->window_y&&a->window_positioned==b->window_positioned;
}
static enum ssx3_frame_present_code video_error(ssx3_host_frame_present *p,int error)
{
 return fail(p,error==ENOMEM?SSX3_FRAME_PRESENT_RESOURCES:error==ERANGE?SSX3_FRAME_PRESENT_LIMIT:
  error==EIO?SSX3_FRAME_PRESENT_SDL:SSX3_FRAME_PRESENT_DISPLAY,SSX3_FRAME_PRESENT_CREATE);
}
static int video_plan(ssx3_host_frame_present *p,int reverting,size_t *index)
{
 struct ssx3_host_video_capabilities caps={0};int e=ssx3_host_video_capabilities_query(&caps);if(e)return e;
 quality_limits(p,&caps.max_anisotropy,&caps.max_mip_bias_quarters);
 e=render_limits(p,&caps.render_max_width,&caps.render_max_height);if(e){ssx3_host_video_capabilities_clear(&caps);return e;}
 e=antialias_limits(p,&caps.antialiasing_mask);if(e){ssx3_host_video_capabilities_clear(&caps);return e;}
 struct ssx3_host_video_preferences next=reverting?p->video_before.value:p->video_target;
 uint32_t anisotropy,bias;quality_limits(p,&anisotropy,&bias);
 if(!ssx3_host_video_quality_valid(&next.quality)||next.quality.anisotropy>anisotropy||
    (unsigned)(next.quality.mip_bias_quarters<0?-next.quality.mip_bias_quarters:next.quality.mip_bias_quarters)>bias){ssx3_host_video_capabilities_clear(&caps);return ERANGE;}
 uint32_t normal_w=next.window_width,normal_h=next.window_height;
 e=reverting&&p->video_force_fallback?ENOTSUP:ssx3_host_video_capabilities_validate_request(&caps,&next);
 if(e&&reverting){
  if(!caps.display_count){ssx3_host_video_capabilities_clear(&caps);return ENODEV;}
  ssx3_host_video_preferences_defaults_geometry(&next,640,480);next.physics_hz=p->video_before.value.physics_hz;next.frame_limit=p->video_before.value.frame_limit;next.quality=p->video_before.value.quality;next.quality.antialiasing=observed_antialiasing(p->quality.antialiasing,p->source_scale,p->source_samples);next.window_positioned=0;next.render_width=p->options.source_width/p->source_scale;next.render_height=p->options.source_height/p->source_scale;next.aspect=ssx3_host_video_aspect_extent(next.render_width,next.render_height);
  const struct ssx3_host_video_display *d=&caps.displays[0];
  if(d->usable.width>0&&(uint32_t)d->usable.width<next.width)next.width=next.window_width=(uint32_t)d->usable.width;
  if(d->usable.height>0&&(uint32_t)d->usable.height<next.height)next.height=next.window_height=(uint32_t)d->usable.height;
  e=ssx3_host_video_capabilities_bind_display(&next,&caps,0);
  if(!e)e=ssx3_host_video_capabilities_validate_request(&caps,&next);
  if(!e)p->video_fallback=1;
 }
 if(!e)e=ssx3_host_video_capabilities_resolve_display(&caps,&next.display,index);
 if(!e&&reverting&&!p->video_fallback&&(p->video_before.flags&SDL_WINDOW_MAXIMIZED)){
  next.window_width=normal_w;next.window_height=normal_h;
 }
 if(!e)p->video_target=next;
 ssx3_host_video_capabilities_clear(&caps);return e;
}
static int video_issue(ssx3_host_frame_present *p,size_t index)
{
 SDL_Window *w=p->device->window;const struct ssx3_host_video_preferences *q=&p->video_target;
 if(index>INT_MAX)return ERANGE;
 if(SDL_GetWindowFlags(w)&SDL_WINDOW_FULLSCREEN){if(SDL_SetWindowFullscreen(w,0))return EIO;}
 SDL_RestoreWindow(w);SDL_SetWindowBordered(w,SDL_TRUE);
 SDL_DisplayMode mode={.format=q->format,.w=(int)q->width,.h=(int)q->height,.refresh_rate=(int)q->refresh};
 if(SDL_SetWindowDisplayMode(w,q->mode==SSX3_HOST_VIDEO_FULLSCREEN?&mode:NULL))return EIO;
 int x=SDL_WINDOWPOS_CENTERED_DISPLAY((int)index),y=x;
 int positioned=q->window_positioned;
 if(positioned&&!(p->resize_reverting&&!p->video_fallback)){
  int64_t cx=(int64_t)q->window_x+q->window_width/2u,cy=(int64_t)q->window_y+q->window_height/2u;
  positioned=cx>=q->display.x&&cy>=q->display.y&&cx<(int64_t)q->display.x+q->display.width&&cy<(int64_t)q->display.y+q->display.height;
 }
 if(q->mode==SSX3_HOST_VIDEO_WINDOWED){
  uint32_t width=q->width,height=q->height;
  if(p->resize_reverting&&!p->video_fallback&&(p->video_before.flags&SDL_WINDOW_MAXIMIZED)){width=q->window_width;height=q->window_height;}
  SDL_SetWindowSize(w,(int)width,(int)height);
  if(positioned){x=q->window_x;y=q->window_y;}SDL_SetWindowPosition(w,x,y);
  if(p->resize_reverting&&!p->video_fallback&&(p->video_before.flags&SDL_WINDOW_MAXIMIZED))SDL_MaximizeWindow(w);
  if(p->resize_reverting&&!p->video_fallback&&SDL_SetWindowDisplayMode(w,&p->video_before.explicit_mode))return EIO;
 }else {
  SDL_SetWindowPosition(w,x,y);
  Uint32 flags=q->mode==SSX3_HOST_VIDEO_BORDERLESS?SDL_WINDOW_FULLSCREEN_DESKTOP:SDL_WINDOW_FULLSCREEN;
  if(SDL_SetWindowFullscreen(w,flags))return EIO;
 }
 return 0;
}
static enum ssx3_frame_present_code make_device(ssx3_host_frame_present *p,uint32_t w,uint32_t h,struct device **slot){
 if(*slot)return fail(p,SSX3_FRAME_PRESENT_BUSY,SSX3_FRAME_PRESENT_CREATE);
 struct device *d=calloc(1,sizeof *d);if(!d)return fail(p,SSX3_FRAME_PRESENT_RESOURCES,SSX3_FRAME_PRESENT_CREATE);*slot=d;
 const char *driver=SDL_GetCurrentVideoDriver();
 if(!ssx3_host_video_driver_supported(driver))return fail(p,SSX3_FRAME_PRESENT_DISPLAY,SSX3_FRAME_PRESENT_CREATE);
 memset(&p->error.native_error,0,sizeof p->error.native_error);
 d->window=SDL_CreateWindow("Native Vulkan paced output",SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,(int)w,(int)h,
  SDL_WINDOW_VULKAN|(p->options.flags&SSX3_FRAME_PRESENT_WINDOWED?SDL_WINDOW_SHOWN|SDL_WINDOW_RESIZABLE:SDL_WINDOW_HIDDEN));
 if(!d->window)return fail(p,SSX3_FRAME_PRESENT_SDL,SSX3_FRAME_PRESENT_CREATE);
 d->id=SDL_GetWindowID(d->window);int x=0,y=0;SDL_GetWindowSize(d->window,&x,&y);
 if(!d->id||x!=(int)w||y!=(int)h)return fail(p,SSX3_FRAME_PRESENT_DISPLAY,SSX3_FRAME_PRESENT_CREATE);
 if(p->options.flags&SSX3_FRAME_PRESENT_WINDOWED){Uint32 f=SDL_GetWindowFlags(d->window);
  if(!(f&SDL_WINDOW_SHOWN)||(f&SDL_WINDOW_HIDDEN)||!(f&SDL_WINDOW_RESIZABLE))return fail(p,SSX3_FRAME_PRESENT_DISPLAY,SSX3_FRAME_PRESENT_CREATE);}
 int dw=0,dh=0;SDL_Vulkan_GetDrawableSize(d->window,&dw,&dh);
 if(dw<=0||dh<=0||!size_ok(&p->options,(uint32_t)dw,(uint32_t)dh))return fail(p,SSX3_FRAME_PRESENT_LIMIT,SSX3_FRAME_PRESENT_CREATE);
 enum ssx3_vk_status s=ssx3_vk_present_open(&d->vulkan,&p->shared,d->window,(uint32_t)dw,(uint32_t)dh);
 sync_terminal(p,d);
 if(!s){p->options.width=(uint32_t)dw;p->options.height=(uint32_t)dh;
  ssx3_host_video_preferences_defaults_geometry(&p->windowed,w,h);
  int e=video_capture(p,&p->video_committed);if(e)return video_error(p,e);p->video_valid=1;}
 return s?vk_error(p,d,s,SSX3_FRAME_PRESENT_CREATE):SSX3_FRAME_PRESENT_OK;
}
static enum ssx3_frame_present_code source_error(ssx3_host_frame_present *p,enum ssx3_gpu_gl_status status,enum ssx3_frame_present_stage stage){
    fail(p,SSX3_FRAME_PRESENT_SOURCE,stage);p->error.source=status;return p->error.code;
}
static enum ssx3_frame_present_code job_error(ssx3_host_frame_present *p,
 struct ssx3_graphics_service_outcome status,enum ssx3_frame_present_stage stage){
    fail(p,SSX3_FRAME_PRESENT_SOURCE,stage);p->error.job=status;return p->error.code;
}
static enum ssx3_frame_present_code clock_error(ssx3_host_frame_present *p,ssx3_frame_clock_outcome status,enum ssx3_frame_present_stage stage){
    fail(p,status.code==SSX3_FRAME_CLOCK_BUSY?SSX3_FRAME_PRESENT_BUSY:SSX3_FRAME_PRESENT_CLOCK,stage);p->error.clock=status;return p->error.code;
}
static enum ssx3_frame_present_code release_source(ssx3_host_frame_present *p,struct frame *f){
    if(f->image){struct ssx3_graphics_service_outcome j=ssx3_host_graphics_service_present_release(f->service,&f->job_ticket);if(j.code)return job_error(p,j,SSX3_FRAME_PRESENT_RELEASE);f->image=NULL;f->service=NULL;}
    if(f->job.lease_generation){
        struct ssx3_graphics_service_outcome j=ssx3_host_graphics_service_readback_release(f->service,&f->job);
        if(j.code)return job_error(p,j,SSX3_FRAME_PRESENT_RELEASE);
        f->service=NULL;
    }
    enum ssx3_gpu_gl_status s=SSX3_GPU_GL_OK;
    if(f->sequence.lease_id)s=ssx3_gpu_gl_surface_release_sequence(f->source,&f->sequence);
    else if(f->draw.lease_id)s=ssx3_gpu_gl_surface_release_vertices(f->source,&f->draw);
    else if(f->transfer.lease_id)s=ssx3_gpu_gl_surface_release(f->source,&f->transfer);
    if(s)return source_error(p,s,SSX3_FRAME_PRESENT_RELEASE);
    f->source=NULL;return SSX3_FRAME_PRESENT_OK;
}
/* Each positive lower release clears only its own exact slot. A refusal leaves
 * this heap frame reachable and retryable, including a remaining clock ticket. */
static enum ssx3_frame_present_code settle(ssx3_host_frame_present *p,struct frame *f,unsigned abandoning){
    enum ssx3_frame_present_code c;
    if(abandoning){c=dispose_device(p,p->device);if(c)return c;}
    else {
        if(p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE)return fail(p,SSX3_FRAME_PRESENT_VULKAN,SSX3_FRAME_PRESENT_ACK);
        if(p->device&&p->device->vulkan){enum ssx3_vk_status v=ssx3_vk_present_settle(p->device->vulkan);
            sync_terminal(p,p->device);if(v==SSX3_VK_TIMEOUT)return SSX3_FRAME_PRESENT_BUSY;if(v)return vk_error(p,p->device,v,SSX3_FRAME_PRESENT_RELEASE);}
    }
    c=release_source(p,f);if(c)return c;
    if(f->display_clock.receipt_id){ssx3_frame_clock_outcome v=ssx3_host_frame_clock_acknowledge(p->display_clock,&f->display_clock);
        if(v.code)return clock_error(p,v,SSX3_FRAME_PRESENT_ACK);}
    /* Same real pacing-ticket consumption; abandoning is not a frame ACK.
     * Lower successes clear only their own slots, so retry releases once. */
    if(f->clock.receipt_id){ssx3_frame_clock_outcome v=ssx3_host_frame_clock_acknowledge(p->clock,&f->clock);
        if(v.code)return clock_error(p,v,SSX3_FRAME_PRESENT_ACK);}
    return SSX3_FRAME_PRESENT_OK;
}
static void free_frame(struct frame **slot){if(*slot){if((*slot)->gamma_rgba)free((*slot)->gamma_rgba);if((*slot)->staged)free((*slot)->staged);free((*slot)->job_rgba);free((*slot)->rgba);free(*slot);*slot=NULL;}}
static enum ssx3_frame_present_code replay_error(ssx3_host_frame_present *p,enum ssx3_vk_status v,enum ssx3_frame_present_stage stage){
 if(v==SSX3_VK_BUSY||v==SSX3_VK_TIMEOUT)return SSX3_FRAME_PRESENT_BUSY;
 enum ssx3_frame_present_code c=fail(p,SSX3_FRAME_PRESENT_VULKAN,stage);
 if(!p->error.native_error.status){if(p->shared.error.status)p->error.native_error=p->shared.error;else p->error.native_error.status=v;}
 return c;
}
static enum ssx3_frame_present_code replay_execution_error(ssx3_host_frame_present *p,enum ssx3_vk_status v){
 if(v==SSX3_VK_BUSY&&ssx3_native_render_frame_replay_failed(p->display_replay)){
  enum ssx3_frame_present_code c=fail(p,SSX3_FRAME_PRESENT_VULKAN,SSX3_FRAME_PRESENT_COPY);
  if(!p->error.native_error.status){if(p->shared.error.status)p->error.native_error=p->shared.error;else p->error.native_error.status=v;}
  return c;
 }
 return replay_error(p,v,SSX3_FRAME_PRESENT_COPY);
}
static enum ssx3_frame_present_code retire_display(ssx3_host_frame_present *p,unsigned final){
 if(p->display_phase&&!final)return SSX3_FRAME_PRESENT_BUSY;
 if((p->display_phase==3||p->display_phase==5)&&p->device&&p->device->vulkan){
  enum ssx3_vk_status v=ssx3_vk_present_settle(p->device->vulkan);
  if(v){sync_terminal(p,p->device);if(p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE){enum ssx3_frame_present_code c=dispose_device(p,p->device);if(c)return c;}
   else return (v==SSX3_VK_BUSY||v==SSX3_VK_TIMEOUT)?SSX3_FRAME_PRESENT_BUSY:vk_error(p,p->device,v,SSX3_FRAME_PRESENT_RELEASE); }
 }
 free(p->gamma_pending_rgba);free(p->gamma_pending_readback);p->gamma_pending_rgba=p->gamma_pending_readback=NULL;p->gamma_pending_bytes=0;
 if(p->display_image){ssx3_native_render_frame_replay_output_release(p->display_replay,p->display_image);p->display_image=NULL;}
 if(p->display_replay){enum ssx3_vk_status v=ssx3_native_render_frame_replay_close(&p->display_replay);if(v)return replay_error(p,v,SSX3_FRAME_PRESENT_RELEASE);}
 if(p->display_receipt.receipt_id){ssx3_frame_clock_outcome t=ssx3_host_frame_clock_acknowledge(p->display_clock,&p->display_receipt);if(t.code)return clock_error(p,t,SSX3_FRAME_PRESENT_ACK);}
 p->display_phase=0;return SSX3_FRAME_PRESENT_OK;
}
static enum ssx3_frame_present_code retire_version(ssx3_host_frame_present *p,struct ssx3_native_render_frame_version **slot){
 if(!*slot)return SSX3_FRAME_PRESENT_OK;enum ssx3_vk_status s=ssx3_native_render_frame_version_close(slot);
 return s?replay_error(p,s,SSX3_FRAME_PRESENT_RELEASE):SSX3_FRAME_PRESENT_OK;
}
enum ssx3_frame_present_code ssx3_host_frame_present_create(ssx3_host_frame_present **out,
 const struct ssx3_frame_present_options *o,struct ssx3_frame_present_error *error){
    if(!out||*out||!o)return SSX3_FRAME_PRESENT_ARGUMENT;
    if(o->version!=SSX3_FRAME_PRESENT_VULKAN_V1||(o->flags&~(SSX3_FRAME_PRESENT_WINDOWED|SSX3_FRAME_PRESENT_FIT_MASK))||
        (o->flags&SSX3_FRAME_PRESENT_FIT_MASK)==SSX3_FRAME_PRESENT_FIT_MASK||
        ((o->flags&SSX3_FRAME_PRESENT_FIT_MASK)&&!(o->flags&SSX3_FRAME_PRESENT_WINDOWED)))return SSX3_FRAME_PRESENT_PROFILE;
    if(o->flags&SSX3_FRAME_PRESENT_FIT_MASK){
        if(!o->source_width||!o->source_height||o->source_width>SSX3_HOST_RENDER_MAX_AXIS||o->source_height>SSX3_HOST_RENDER_MAX_AXIS||
            !o->maximum_source_bytes||o->maximum_source_bytes>SSX3_HOST_RENDER_MAX_BYTES||
            (size_t)o->source_width*o->source_height*4>o->maximum_source_bytes||
            !o->maximum_staging_bytes||o->maximum_staging_bytes>SSX3_HOST_VIDEO_OUTPUT_MAX_BYTES)return SSX3_FRAME_PRESENT_LIMIT;
    }else if(o->source_width||o->source_height||o->maximum_source_bytes||o->maximum_staging_bytes)return SSX3_FRAME_PRESENT_PROFILE;
    if((!o->startup_fallback_width)!=(!o->startup_fallback_height)||
        (o->startup_fallback_width&&(!(o->flags&SSX3_FRAME_PRESENT_WINDOWED)||!size_ok(o,o->startup_fallback_width,o->startup_fallback_height))))return SSX3_FRAME_PRESENT_LIMIT;
    if(!o->maximum_readback_bytes||o->maximum_readback_bytes>SSX3_HOST_VIDEO_OUTPUT_MAX_BYTES)return SSX3_FRAME_PRESENT_LIMIT;
    struct ssx3_frame_present_options selected=*o;unsigned preflight_recovered=0;
    if(!size_ok(o,o->width,o->height)){
     if(!o->startup_fallback_width)return SSX3_FRAME_PRESENT_LIMIT;
     selected.width=o->startup_fallback_width;selected.height=o->startup_fallback_height;preflight_recovered=1;
    }
    o=&selected;
    ssx3_host_frame_present *p=calloc(1,sizeof *p);if(!p)return SSX3_FRAME_PRESENT_RESOURCES;
    p->physics_hz=60;
    p->frame_limit=o->pacing.mode==SSX3_FRAME_CLOCK_RATE&&o->pacing.rate_denominator==1&&
     ssx3_host_video_frame_limit_valid(o->pacing.rate_numerator)?o->pacing.rate_numerator:60;
    p->source_scale=p->source_samples=1;p->quality=ssx3_host_video_quality_defaults();rebuild_gamma(p);
    uint_fast64_t gen=atomic_load(&generations);
    do{if(gen==UINT64_MAX){free(p);return SSX3_FRAME_PRESENT_LIMIT;}}while(!atomic_compare_exchange_weak(&generations,&gen,gen+1));
    if(pthread_mutex_init(&p->lock,NULL)){free(p);return SSX3_FRAME_PRESENT_RESOURCES;}
    p->owner=out;p->thread=pthread_self();p->options=*o;p->generation=gen;p->next_lease=1;*out=p;
    ssx3_frame_clock_outcome clock=ssx3_host_frame_clock_create(&p->clock,&o->pacing);
    enum ssx3_frame_present_code c=SSX3_FRAME_PRESENT_OK;
    if(clock.code)c=clock_error(p,clock,SSX3_FRAME_PRESENT_CREATE);
    else if(SDL_InitSubSystem(SDL_INIT_VIDEO))c=fail(p,SSX3_FRAME_PRESENT_SDL,SSX3_FRAME_PRESENT_CREATE);
    else{p->video=1;c=make_device(p,o->width,o->height,&p->device);
     if(c&&!preflight_recovered&&o->startup_fallback_width&&p->terminal.kind==SSX3_VK_PRESENT_TERMINAL_NONE){
      struct ssx3_frame_present_error original=p->error;memset(&p->error,0,sizeof p->error);
      c=drop(p,&p->device);
      if(!c&&(p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE||p->closing))c=fail(p,SSX3_FRAME_PRESENT_VULKAN,SSX3_FRAME_PRESENT_RELEASE);
      if(!c){enum ssx3_vk_status v=ssx3_vk_device_close(&p->shared);if(v)c=replay_error(p,v,SSX3_FRAME_PRESENT_RELEASE);}
      if(!c){enum ssx3_vk_status v=ssx3_vk_instance_close(&p->shared);if(v)c=replay_error(p,v,SSX3_FRAME_PRESENT_RELEASE);}
      if(!c){
       p->options.width=o->startup_fallback_width;p->options.height=o->startup_fallback_height;
       c=make_device(p,p->options.width,p->options.height,&p->device);
      }
      if(!c){p->initial_recovered=1;p->error=original;}
      else recovery_error(p,&original,c);
     }else if(preflight_recovered){
      struct ssx3_frame_present_error original={.code=SSX3_FRAME_PRESENT_LIMIT,.stage=SSX3_FRAME_PRESENT_CREATE};
      if(!c){p->initial_recovered=1;p->error=original;}else recovery_error(p,&original,c);
     }
    }
    if(c)p->closing=1;
    if(error)*error=p->error;
    return c;
}
static enum ssx3_frame_present_code stage_fit(ssx3_host_frame_present *p,struct frame *f,const unsigned char *source){
    if(f->staged)return SSX3_FRAME_PRESENT_OK;
    const struct ssx3_frame_present_options *o=&p->options;uint32_t x,y,vw,vh;
    if(!fit_viewport(o,o->width,o->height,&x,&y,&vw,&vh))return fail(p,SSX3_FRAME_PRESENT_LIMIT,SSX3_FRAME_PRESENT_UPLOAD);
    size_t bytes=(size_t)o->width*o->height*4;
    if(bytes>o->maximum_staging_bytes)return fail(p,SSX3_FRAME_PRESENT_LIMIT,SSX3_FRAME_PRESENT_UPLOAD);
    f->staged=malloc(bytes);if(!f->staged)return fail(p,SSX3_FRAME_PRESENT_RESOURCES,SSX3_FRAME_PRESENT_UPLOAD);
    f->staged_bytes=bytes;
    const uint32_t viewport[4]={x,y,vw,vh};
    int resolved=(o->flags&SSX3_FRAME_PRESENT_FIT_LINEAR_OPAQUE?ssx3_host_video_resolve_linear_rgba:ssx3_host_video_resolve_rgba)(source,(size_t)o->source_width*o->source_height*4,o->source_width,o->source_height,f->source_scale,
     f->staged,bytes,o->width,o->height,viewport);
    if(resolved){free(f->staged);f->staged=NULL;f->staged_bytes=0;return fail(p,SSX3_FRAME_PRESENT_ARGUMENT,SSX3_FRAME_PRESENT_UPLOAD);}
    f->receipt.output_policy=fit_policy(&p->options,f->source_scale);f->receipt.alpha_policy=1;f->receipt.source_width=o->source_width;f->receipt.source_height=o->source_height;
    f->receipt.viewport_x=x;f->receipt.viewport_y=y;f->receipt.viewport_width=vw;f->receipt.viewport_height=vh;
    return SSX3_FRAME_PRESENT_OK;
}
/* Shared exact CPU operation, applied only to bounded private output stage. */
static void gamma_transform(const unsigned char table[768],const unsigned char *source,
 unsigned char *output,size_t bytes){
    for(size_t i=0;i<bytes;i+=4){
        output[i]=table[source[i]];
        output[i+1]=table[256u+source[i+1]];
        output[i+2]=table[512u+source[i+2]];
        output[i+3]=source[i+3];
    }
}
static enum ssx3_frame_present_code image_progress(ssx3_host_frame_present *p,struct frame *f,const uint32_t vp[4],unsigned submit,struct ssx3_vk_present_effect *effect){
 unsigned opaque=fit_filter(&p->options);
 enum ssx3_vk_status native=submit?
  ssx3_vk_present_submit_image_scaled(p->device->vulkan,f->image,vp,opaque,output_gamma(p),f->source_scale,effect):
  ssx3_vk_present_execute_image_scaled(p->device->vulkan,f->image,vp,opaque,output_gamma(p),f->source_scale,effect);
 if(effect->present_accepted)f->present_accepted=1;
 if(effect->diagnostic_epoch>p->device->diagnostic_epoch){p->device->diagnostic_epoch=effect->diagnostic_epoch;memset(&p->error.native_error,0,sizeof p->error.native_error);}
 sync_terminal(p,p->device);if(native==SSX3_VK_TIMEOUT)return SSX3_FRAME_PRESENT_BUSY;if(native)return vk_error(p,p->device,native,vk_stage(effect->stage));
 return SSX3_FRAME_PRESENT_OK;
}
static enum ssx3_frame_present_code attempt_image(ssx3_host_frame_present *p){
 unsigned profiling=ssx3_frame_profile_enabled();
 uint64_t start=profiling?ssx3_frame_profile_clock(CLOCK_MONOTONIC):0;
 struct frame *f=p->candidate;
 if(f->receipt.attempts==UINT32_MAX)return fail(p,SSX3_FRAME_PRESENT_LIMIT,SSX3_FRAME_PRESENT_NONE);
 f->receipt.attempts++;
 if(!f->image){struct ssx3_graphics_service_outcome j=ssx3_host_graphics_service_present_image(f->service,&f->job_ticket,&f->image);if(j.code)return job_error(p,j,SSX3_FRAME_PRESENT_RETAIN);}
 if(!f->image)return source_error(p,SSX3_GPU_GL_STALE,SSX3_FRAME_PRESENT_RETAIN);
 uint32_t x=0,y=0,w=p->options.width,h=p->options.height;
 if(p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK){
  if(f->image->width!=p->options.source_width||f->image->height!=p->options.source_height||!fit_viewport(&p->options,w,h,&x,&y,&w,&h))return source_error(p,SSX3_GPU_GL_PROFILE,SSX3_FRAME_PRESENT_RETAIN);
 }else if(f->image->width!=w||f->image->height!=h)return source_error(p,SSX3_GPU_GL_PROFILE,SSX3_FRAME_PRESENT_RETAIN);
 if(!live(p->device))return fail(p,SSX3_FRAME_PRESENT_SDL,SSX3_FRAME_PRESENT_CREATE);
 if(p->gamma_window_id&&p->gamma_window_id!=p->device->id)return fail(p,SSX3_FRAME_PRESENT_STALE,SSX3_FRAME_PRESENT_UPLOAD);
 const uint32_t vp[4]={x,y,w,h};struct ssx3_vk_present_effect effect={0};
 unsigned early=0;
 if(p->frame_limit>60&&!p->display_clock&&!p->display_phase&&!p->paused&&!f->clock.receipt_id){
  ssx3_frame_clock_state state={0};
  ssx3_frame_clock_outcome status=ssx3_host_frame_clock_get_state(p->clock,&state);
  if(status.code)return clock_error(p,status,SSX3_FRAME_PRESENT_WAIT);
  if(!state.pending&&!state.paused&&state.prepared.mode==SSX3_FRAME_CLOCK_RATE){
   enum ssx3_frame_present_code c=image_progress(p,f,vp,1,&effect);if(c)return c;
   early=1;
  }
 }
 uint64_t prepared=profiling?ssx3_frame_profile_clock(CLOCK_MONOTONIC):0;
 if(!f->clock.receipt_id){ssx3_frame_clock_outcome c=p->display_clock?ssx3_host_frame_clock_poll(p->clock,&f->clock):ssx3_host_frame_clock_wait(p->clock,&f->clock);if(c.code==SSX3_FRAME_CLOCK_BUSY)return SSX3_FRAME_PRESENT_BUSY;if(c.code)return clock_error(p,c,SSX3_FRAME_PRESENT_WAIT);}
 {enum ssx3_frame_present_code c=retire_display(p,0);if(c)return c;}
 if(p->display_clock&&!f->display_clock.receipt_id){ssx3_frame_clock_outcome t=ssx3_host_frame_clock_poll(p->display_clock,&f->display_clock);if(t.code==SSX3_FRAME_CLOCK_BUSY)return SSX3_FRAME_PRESENT_BUSY;if(t.code)return clock_error(p,t,SSX3_FRAME_PRESENT_WAIT);}
 uint64_t ready=profiling?ssx3_frame_profile_clock(CLOCK_MONOTONIC):0;
 {enum ssx3_frame_present_code c=image_progress(p,f,vp,0,&effect);if(c)return c;}
 if(profiling){
  uint64_t end=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
  ssx3_frame_profile_log("NATIVE_FRAME_PACING monotonic_ns=%llu limit=%u early=%u attempts=%u width=%u height=%u scale=%u prepare_ns=%llu wait_ns=%llu late_ns=%llu missed=%llu finish_ns=%llu\n",
   (unsigned long long)end,p->frame_limit,early,f->receipt.attempts,f->image->width,f->image->height,f->source_scale,
   (unsigned long long)ssx3_frame_profile_delta(start,prepared),
   (unsigned long long)f->clock.wait_duration_ns,(unsigned long long)f->clock.lateness_ns,
   (unsigned long long)f->clock.missed_deadlines,(unsigned long long)ssx3_frame_profile_delta(ready,end));
 }
 f->receipt.present_content_policy=effect.content_defined?SSX3_LOADING_DEFINED_CONTENT:SSX3_LOADING_FIRST_UNDEFINED_CONTENT;
 f->receipt.pixel_defined=effect.content_defined;f->receipt.vulkan_acquired=effect.acquired;f->receipt.vulkan_submitted=effect.submitted;
 f->receipt.vulkan_transfer_completed=effect.transfer_completed;f->receipt.vulkan_present_accepted=effect.present_accepted;f->receipt.vulkan_present_retired=effect.present_retired;f->receipt.vulkan_suboptimal=effect.suboptimal;
 f->receipt.owner_generation=p->generation;f->receipt.publication_id=++p->publication;f->receipt.width=p->options.width;f->receipt.height=p->options.height;
 f->receipt.window_id=p->device->id;f->receipt.present_invoked=effect.present_invoked;f->receipt.job_source.ticket=f->job_ticket;
 if(p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK){f->receipt.output_policy=fit_policy(&p->options,f->source_scale);f->receipt.alpha_policy=1;}
 f->receipt.viewport_x=x;f->receipt.viewport_y=y;f->receipt.viewport_width=w;f->receipt.viewport_height=h;f->receipt.source_width=f->image->width;f->receipt.source_height=f->image->height;
 f->receipt.software_gamma_installation=p->gamma_window_id?p->gamma_generation:0;memcpy(&f->receipt.pacing,&f->clock,sizeof f->clock);
 if(p->options.flags&SSX3_FRAME_PRESENT_WINDOWED){f->receipt.observed_window_flags=SDL_GetWindowFlags(p->device->window);SDL_strlcpy(f->receipt.driver,SDL_GetCurrentVideoDriver(),sizeof f->receipt.driver);}
 if(f->image->captured_slot){ssx3_native_render_frame_version_swap(&f->render_version,f->image->captured_slot);f->image->captured_slot=NULL;}
 if(p->current&&p->current->render_version)ssx3_native_render_frame_version_swap(&p->retired_version,&p->current->render_version);
 memcpy(f->slot,&f->receipt,sizeof f->receipt);free_frame(&p->current);p->current=f;p->candidate=NULL;return fail(p,SSX3_FRAME_PRESENT_OK,SSX3_FRAME_PRESENT_NONE);
}
static enum ssx3_frame_present_code attempt(ssx3_host_frame_present *p){
    struct frame *f=p->candidate;
    if(f->receipt.source.kind==SSX3_FRAME_PRESENT_JOB_IMAGE)return attempt_image(p);
    unsigned undefined=0;
    if(f->receipt.attempts==UINT32_MAX)return fail(p,SSX3_FRAME_PRESENT_LIMIT,SSX3_FRAME_PRESENT_NONE);
    f->receipt.attempts++;
    if(f->receipt.source.kind!=SSX3_FRAME_PRESENT_JOB_READBACK&&!f->sequence.lease_id&&!f->draw.lease_id&&!f->transfer.lease_id){
        enum ssx3_gpu_gl_status s=f->receipt.source.kind==SSX3_FRAME_PRESENT_SEQUENCE?
            ssx3_gpu_gl_surface_retain_sequence(f->source,&f->sequence):f->receipt.source.kind==SSX3_FRAME_PRESENT_DRAW?
            ssx3_gpu_gl_surface_retain_vertices(f->source,&f->draw):ssx3_gpu_gl_surface_retain(f->source,&f->transfer);
        if(s)return source_error(p,s,SSX3_FRAME_PRESENT_RETAIN);
    }
    const unsigned char *data=f->draw.lease_id?f->draw.rgba:f->transfer.rgba;
    uint32_t w=f->draw.lease_id?f->draw.width:f->transfer.width,h=f->draw.lease_id?f->draw.height:f->transfer.height;
    size_t bytes=f->draw.lease_id?f->draw.rgba_bytes:f->transfer.bytes;
    size_t stride=f->draw.lease_id?f->draw.row_stride:f->transfer.row_stride;
    uint64_t owner=f->draw.lease_id?f->draw.owner_generation:f->transfer.owner_generation;
    uint64_t publication=f->draw.lease_id?f->draw.publication_id:f->transfer.publication_id;
    if(f->sequence.lease_id){
        data=f->sequence.rgba;w=f->sequence.width;h=f->sequence.height;bytes=f->sequence.rgba_bytes;stride=f->sequence.row_stride;
        owner=f->sequence.owner_generation;publication=f->sequence.publication_id;
        if(!f->sequence.records||!f->sequence.draw_count||f->sequence.draw_count>8)
            return source_error(p,SSX3_GPU_GL_PROFILE,SSX3_FRAME_PRESENT_RETAIN);
    }
    if(f->receipt.source.kind==SSX3_FRAME_PRESENT_JOB_READBACK){
        if(!f->job.lease_generation){
            struct ssx3_graphics_service_outcome j=ssx3_host_graphics_service_readback_acquire(f->service,&f->job_ticket,&f->job);
            if(j.code)return job_error(p,j,SSX3_FRAME_PRESENT_RETAIN);
        }
        const struct ssx3_graphics_service_readback *j=&f->job;
        if(!j->service_generation||!j->factory_generation||!j->resource_generation||!j->subresource_generation||
            !j->publication||j->color_index>1||!j->width||!j->height||j->width>SSX3_HOST_RENDER_MAX_AXIS||j->height>SSX3_HOST_RENDER_MAX_AXIS||
            j->row_stride!=(uint64_t)j->width*4||j->bytes!=(uint64_t)j->width*j->height*4||
            j->bytes>SSX3_HOST_RENDER_MAX_BYTES)
            return source_error(p,SSX3_GPU_GL_PROFILE,SSX3_FRAME_PRESENT_RETAIN);
        undefined=j->present_content_policy==SSX3_LOADING_FIRST_UNDEFINED_CONTENT;
        if(undefined){
            const struct ssx3_loading_content *content=&j->content;
            /* Genuine acquired original service lease, never caller request
             * fields or clear_generation0 alone, authenticates this exception. */
            if(j->source_operation!=SSX3_GRAPHICS_SERVICE_SOURCE_OPCODE_FRAME||
                j->source_opcode!=SSX3_LOADING_PRESENT_PREVIOUS||j->frame_epoch!=1||
                !j->source_bank_history_generation||j->pixel_defined||j->pixel_oracle_checked||
                j->source_transport_completed!=1||j->clear_generation||
                content->resource_generation!=j->resource_generation||
                !content->color_generation[0]||!content->color_generation[1]||!content->depth_generation||
                content->content_epoch||content->color_epoch[0]||content->color_epoch[1]||content->depth_epoch||
                content->clear_generation||content->draw_generation||content->color_initialized[0]||
                content->color_initialized[1]||content->depth_initialized||content->uncertain)
                return source_error(p,SSX3_GPU_GL_PROFILE,SSX3_FRAME_PRESENT_RETAIN);
        }else {
            if((j->present_content_policy!=SSX3_LOADING_NOT_PRESENT&&
                j->present_content_policy!=SSX3_LOADING_DEFINED_CONTENT))
                return source_error(p,SSX3_GPU_GL_PROFILE,SSX3_FRAME_PRESENT_RETAIN);
            if(j->source_operation==SSX3_GRAPHICS_SERVICE_SOURCE_OPCODE_FRAME){
                const struct ssx3_loading_content *content=&j->content;
                if(!j->clear_generation||j->source_opcode!=SSX3_LOADING_PRESENT_PREVIOUS||
                    j->present_content_policy!=SSX3_LOADING_DEFINED_CONTENT||
                    j->pixel_defined!=1||j->pixel_oracle_checked>1||
                    content->resource_generation!=j->resource_generation||!content->content_epoch||
                    !content->color_epoch[j->color_index]||!content->depth_epoch||
                    content->color_initialized[j->color_index]!=1||content->depth_initialized!=1||content->uncertain)
                    return source_error(p,SSX3_GPU_GL_PROFILE,SSX3_FRAME_PRESENT_RETAIN);
            }
        }
        w=j->width;h=j->height;bytes=(size_t)j->bytes;stride=j->row_stride;
        owner=j->service_generation;publication=j->publication;
        if(w!=((p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK)?p->options.source_width:p->options.width)||
            h!=((p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK)?p->options.source_height:p->options.height)||
            ((p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK)&&bytes>p->options.maximum_source_bytes))
            return source_error(p,SSX3_GPU_GL_LIMIT,SSX3_FRAME_PRESENT_RETAIN);
        if(!f->job_rgba){f->job_rgba=malloc(bytes);if(!f->job_rgba)return fail(p,SSX3_FRAME_PRESENT_RESOURCES,SSX3_FRAME_PRESENT_RETAIN);f->job_bytes=bytes;}
        if(!f->job_copied){
            struct ssx3_graphics_service_outcome copied=ssx3_host_graphics_service_readback_copy(f->service,&f->job,0,f->job_rgba,bytes);
            if(copied.code)return job_error(p,copied,SSX3_FRAME_PRESENT_RETAIN);
            f->job_copied=1;
        }
        data=f->job_rgba;f->receipt.source.source_owner_generation=owner;
        f->receipt.source.source_publication_id=publication;f->receipt.job_source=f->job;
    }
    if(!data||owner!=f->receipt.source.source_owner_generation||publication!=f->receipt.source.source_publication_id||
        w!=((p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK)?p->options.source_width:p->options.width)||
        h!=((p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK)?p->options.source_height:p->options.height)||bytes!=(size_t)w*h*4||stride!=(size_t)w*4)
        return source_error(p,SSX3_GPU_GL_STALE,SSX3_FRAME_PRESENT_RETAIN);
    if(p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK){
        if(bytes>p->options.maximum_source_bytes)return source_error(p,SSX3_GPU_GL_LIMIT,SSX3_FRAME_PRESENT_RETAIN);
        enum ssx3_frame_present_code c=stage_fit(p,f,data);if(c)return c;
        data=f->staged;w=p->options.width;h=p->options.height;bytes=f->staged_bytes;
    }
    if(!live(p->device))return fail(p,SSX3_FRAME_PRESENT_SDL,SSX3_FRAME_PRESENT_CREATE);
    if(output_gamma(p)){
        if(p->gamma_window_id&&p->gamma_window_id!=p->device->id)return fail(p,SSX3_FRAME_PRESENT_STALE,SSX3_FRAME_PRESENT_UPLOAD);
        if(!f->gamma_rgba){
            f->gamma_rgba=malloc(bytes);
            if(!f->gamma_rgba)return fail(p,SSX3_FRAME_PRESENT_RESOURCES,SSX3_FRAME_PRESENT_UPLOAD);
            f->gamma_bytes=bytes;
        }
        /* Operates on owned packed CPU staging only. No source mutation. */
        gamma_transform(p->gamma_effective,data,f->gamma_rgba,bytes);
        data=f->gamma_rgba;
    }
    if(!f->clock.receipt_id){ssx3_frame_clock_outcome c=p->display_clock?ssx3_host_frame_clock_poll(p->clock,&f->clock):ssx3_host_frame_clock_wait(p->clock,&f->clock);
        if(c.code==SSX3_FRAME_CLOCK_BUSY)return SSX3_FRAME_PRESENT_BUSY;
        if(c.code)return clock_error(p,c,SSX3_FRAME_PRESENT_WAIT);}
    {enum ssx3_frame_present_code c=retire_display(p,0);if(c)return c;}
    if(p->display_clock&&!f->display_clock.receipt_id){ssx3_frame_clock_outcome t=ssx3_host_frame_clock_poll(p->display_clock,&f->display_clock);if(t.code==SSX3_FRAME_CLOCK_BUSY)return SSX3_FRAME_PRESENT_BUSY;if(t.code)return clock_error(p,t,SSX3_FRAME_PRESENT_WAIT);}
    if(!undefined&&!f->rgba){f->rgba=malloc(bytes);if(!f->rgba)return fail(p,SSX3_FRAME_PRESENT_RESOURCES,SSX3_FRAME_PRESENT_READBACK);}
    struct ssx3_vk_present_effect effect={0};
    enum ssx3_vk_status native=undefined?
        ssx3_vk_present_execute_undefined(p->device->vulkan,data,bytes,&effect):
        ssx3_vk_present_execute(p->device->vulkan,data,bytes,f->rgba,&effect);
    if(effect.present_accepted)f->present_accepted=1;
    if(effect.diagnostic_epoch>p->device->diagnostic_epoch){
        p->device->diagnostic_epoch=effect.diagnostic_epoch;
        memset(&p->error.native_error,0,sizeof p->error.native_error);
    }
    sync_terminal(p,p->device);
    if(native==SSX3_VK_TIMEOUT)return SSX3_FRAME_PRESENT_BUSY;
    if(native)return vk_error(p,p->device,native,vk_stage(effect.stage));
    /* Job input and any fit/gamma buffers are privately owned under the
     * presenter lock; the Vulkan call already compared this exact pair. */
    if(!undefined&&f->receipt.source.kind!=SSX3_FRAME_PRESENT_JOB_READBACK&&memcmp(data,f->rgba,bytes))return fail(p,SSX3_FRAME_PRESENT_PIXELS,SSX3_FRAME_PRESENT_READBACK);
    f->receipt.present_content_policy=undefined?SSX3_LOADING_FIRST_UNDEFINED_CONTENT:SSX3_LOADING_DEFINED_CONTENT;
    f->receipt.pixel_defined=effect.content_defined;f->receipt.pixel_oracle_checked=effect.pixel_oracle_checked;
    f->receipt.vulkan_acquired=effect.acquired;f->receipt.vulkan_submitted=effect.submitted;
    f->receipt.vulkan_transfer_completed=effect.transfer_completed;f->receipt.vulkan_present_accepted=effect.present_accepted;
    f->receipt.vulkan_present_retired=effect.present_retired;f->receipt.vulkan_suboptimal=effect.suboptimal;
    f->receipt.owner_generation=p->generation;f->receipt.publication_id=++p->publication;
    f->receipt.software_gamma_installation=p->gamma_window_id?p->gamma_generation:0;
    memcpy(&f->receipt.pacing,&f->clock,sizeof f->clock);
    f->receipt.width=w;f->receipt.height=h;f->receipt.window_id=p->device->id;f->receipt.present_invoked=effect.present_invoked;
    if(p->options.flags&SSX3_FRAME_PRESENT_WINDOWED){
        f->receipt.observed_window_flags=SDL_GetWindowFlags(p->device->window);
        SDL_strlcpy(f->receipt.driver,SDL_GetCurrentVideoDriver(),sizeof f->receipt.driver);
    }
    if(f->sequence.lease_id){
        f->receipt.source_draw_count=f->sequence.draw_count;
        memcpy(f->records,f->sequence.records,(size_t)f->sequence.draw_count*sizeof *f->records);
    }
    if(p->current&&p->current->render_version)ssx3_native_render_frame_version_swap(&p->retired_version,&p->current->render_version);
    memcpy(f->slot,&f->receipt,sizeof f->receipt);
    free_frame(&p->current);p->current=f;p->candidate=NULL;
    return fail(p,SSX3_FRAME_PRESENT_OK,SSX3_FRAME_PRESENT_NONE);
}
enum ssx3_frame_present_code ssx3_host_frame_present_submit(ssx3_host_frame_present *p,
 ssx3_gpu_gl_surface *source,const struct ssx3_frame_present_request *request,struct ssx3_frame_present_receipt *out){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(p->closing)return leave(p,SSX3_FRAME_PRESENT_CLOSING);
    if(p->paused)return leave(p,SSX3_FRAME_PRESENT_PAUSED);
    if(p->candidate||(p->current&&!p->current->acknowledged&&!p->current->abandoned)||readers(p))return leave(p,SSX3_FRAME_PRESENT_BUSY);
    c=retire_version(p,&p->retired_version);if(c)return leave(p,c);
    if(!source||!request||!request->source_owner_generation||!request->source_publication_id||
        (request->kind!=SSX3_FRAME_PRESENT_DRAW&&request->kind!=SSX3_FRAME_PRESENT_TRANSFER&&request->kind!=SSX3_FRAME_PRESENT_SEQUENCE)||!destination(p,out,sizeof *out))
        return leave(p,fail(p,SSX3_FRAME_PRESENT_ARGUMENT,SSX3_FRAME_PRESENT_NONE));
    struct ssx3_frame_present_receipt zero;memset(&zero,0,sizeof zero);
    if(memcmp(out,&zero,sizeof zero))return leave(p,fail(p,SSX3_FRAME_PRESENT_ARGUMENT,SSX3_FRAME_PRESENT_NONE));
    if(p->publication==UINT64_MAX)return leave(p,fail(p,SSX3_FRAME_PRESENT_LIMIT,SSX3_FRAME_PRESENT_NONE));
    struct frame *f=calloc(1,sizeof *f);if(!f)return leave(p,fail(p,SSX3_FRAME_PRESENT_RESOURCES,SSX3_FRAME_PRESENT_NONE));
    f->source_scale=p->source_scale;f->receipt.source_scale=f->source_scale;
    f->source=source;f->slot=out;f->receipt.source=*request;p->candidate=f;
    return leave(p,attempt(p));
}
enum ssx3_frame_present_code ssx3_host_frame_present_submit_image(ssx3_host_frame_present *p,ssx3_host_graphics_service *service,const ssx3_graphics_job_ticket *ticket,struct ssx3_frame_present_receipt *out){
 enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
 if(p->closing)return leave(p,SSX3_FRAME_PRESENT_CLOSING);if(p->paused)return leave(p,SSX3_FRAME_PRESENT_PAUSED);
 if(p->candidate||(p->current&&!p->current->acknowledged&&!p->current->abandoned)||readers(p))return leave(p,SSX3_FRAME_PRESENT_BUSY);
 c=retire_version(p,&p->retired_version);if(c)return leave(p,c);
 if(!service||!ticket||!destination(p,out,sizeof *out))return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
 struct ssx3_frame_present_receipt zero={0};if(memcmp(out,&zero,sizeof zero))return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
 if(p->publication==UINT64_MAX)return leave(p,SSX3_FRAME_PRESENT_LIMIT);
 struct frame *f=calloc(1,sizeof *f);if(!f)return leave(p,SSX3_FRAME_PRESENT_RESOURCES);
    f->source_scale=p->source_scale;f->receipt.source_scale=f->source_scale;
 f->service=service;f->job_ticket=*ticket;f->slot=out;f->receipt.source.kind=SSX3_FRAME_PRESENT_JOB_IMAGE;p->candidate=f;
 return leave(p,attempt(p));
}
enum ssx3_frame_present_code ssx3_host_frame_present_submit_readback(ssx3_host_frame_present *p,
 ssx3_host_graphics_service *service,const ssx3_graphics_job_ticket *ticket,struct ssx3_frame_present_receipt *out){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(p->closing)return leave(p,SSX3_FRAME_PRESENT_CLOSING);
    if(p->paused)return leave(p,SSX3_FRAME_PRESENT_PAUSED);
    if(p->candidate||(p->current&&!p->current->acknowledged&&!p->current->abandoned)||readers(p))return leave(p,SSX3_FRAME_PRESENT_BUSY);
    c=retire_version(p,&p->retired_version);if(c)return leave(p,c);
    if(!service||!ticket||!destination(p,out,sizeof *out))return leave(p,fail(p,SSX3_FRAME_PRESENT_ARGUMENT,SSX3_FRAME_PRESENT_NONE));
    struct ssx3_frame_present_receipt zero;memset(&zero,0,sizeof zero);
    if(memcmp(out,&zero,sizeof zero))return leave(p,fail(p,SSX3_FRAME_PRESENT_ARGUMENT,SSX3_FRAME_PRESENT_NONE));
    if(p->publication==UINT64_MAX)return leave(p,fail(p,SSX3_FRAME_PRESENT_LIMIT,SSX3_FRAME_PRESENT_NONE));
    struct frame *f=calloc(1,sizeof *f);if(!f)return leave(p,fail(p,SSX3_FRAME_PRESENT_RESOURCES,SSX3_FRAME_PRESENT_NONE));
    f->source_scale=p->source_scale;f->receipt.source_scale=f->source_scale;
    f->service=service;f->job_ticket=*ticket;f->slot=out;f->receipt.source.kind=SSX3_FRAME_PRESENT_JOB_READBACK;p->candidate=f;
    return leave(p,attempt(p));
}
enum ssx3_frame_present_code ssx3_host_frame_present_retry(ssx3_host_frame_present *p){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(p->closing)return leave(p,SSX3_FRAME_PRESENT_CLOSING);
    if(!p->candidate)return leave(p,SSX3_FRAME_PRESENT_STATE);
    if(readers(p))return leave(p,SSX3_FRAME_PRESENT_BUSY);
    return leave(p,attempt(p));
}
enum ssx3_frame_present_code ssx3_host_frame_present_discard(ssx3_host_frame_present *p){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(readers(p))return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(p->discarded==UINT64_MAX)return leave(p,SSX3_FRAME_PRESENT_LIMIT);
    if(p->candidate){
        c=settle(p,p->candidate,1);if(!c){free_frame(&p->candidate);p->discarded++;}
        return leave(p,c);
    }
    struct frame *f=p->current;
    if(!f||f->acknowledged||f->abandoned||p->terminal.kind==SSX3_VK_PRESENT_TERMINAL_NONE)return leave(p,SSX3_FRAME_PRESENT_STATE);
    if(!f->slot||memcmp(f->slot,&f->receipt,sizeof f->receipt))return leave(p,SSX3_FRAME_PRESENT_STALE);
    struct ssx3_frame_present_receipt *original=f->slot;
    c=settle(p,f,1);
    if(!c){f->abandoned=1;f->slot=NULL;memset(original,0,sizeof *original);p->discarded++;}
    return leave(p,c);
}
enum ssx3_frame_present_code ssx3_host_frame_present_acknowledge(ssx3_host_frame_present *p,struct ssx3_frame_present_receipt *receipt){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    struct frame *f=p->current;
    if(!receipt||!f||f->acknowledged||f->abandoned||f->slot!=receipt||memcmp(receipt,&f->receipt,sizeof *receipt))return leave(p,SSX3_FRAME_PRESENT_STALE);
    if(readers(p))return leave(p,SSX3_FRAME_PRESENT_BUSY);
    c=settle(p,f,0);if(!c){f->acknowledged=1;f->slot=NULL;memset(receipt,0,sizeof *receipt);}
    return leave(p,c);
}
enum ssx3_frame_present_code ssx3_host_frame_present_retain(ssx3_host_frame_present *p,struct ssx3_frame_present_view *out){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(p->display_phase)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(p->closing)return leave(p,SSX3_FRAME_PRESENT_CLOSING);
    if(!p->current)return leave(p,SSX3_FRAME_PRESENT_STATE);
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
    struct ssx3_frame_present_view zero;memset(&zero,0,sizeof zero);
    if(memcmp(out,&zero,sizeof zero))return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
    unsigned i=0;while(i<16&&p->readers[i].slot)i++;
    if(i==16||p->next_lease==UINT64_MAX)return leave(p,SSX3_FRAME_PRESENT_LIMIT);
    struct reader *v=&p->readers[i];memset(&v->exact,0,sizeof v->exact);
    v->exact.receipt=&p->current->receipt;v->exact.pixel_defined=p->current->receipt.pixel_defined;
    if(v->exact.pixel_defined&&p->current->receipt.source.kind==SSX3_FRAME_PRESENT_JOB_IMAGE&&!p->current->rgba){
        size_t bytes=(size_t)p->options.width*p->options.height*4;p->current->rgba=malloc(bytes);if(!p->current->rgba)return leave(p,SSX3_FRAME_PRESENT_RESOURCES);
        enum ssx3_vk_status native=ssx3_vk_present_capture_image(p->device->vulkan,p->current->rgba,bytes);if(native){free(p->current->rgba);p->current->rgba=NULL;if(native==SSX3_VK_BUSY)return leave(p,SSX3_FRAME_PRESENT_BUSY);return leave(p,vk_error(p,p->device,native,SSX3_FRAME_PRESENT_READBACK));}
    }
    if(v->exact.pixel_defined){
        v->exact.rgba=p->current->rgba;
        v->exact.bytes=(size_t)p->options.width*p->options.height*4;v->exact.row_stride=(size_t)p->options.width*4;
    }
    v->exact.owner_generation=p->generation;v->exact.publication_id=p->publication;v->exact.lease_id=p->next_lease++;
    v->exact.source_draw_count=p->current->receipt.source_draw_count;
    if(v->exact.source_draw_count)v->exact.source_records=p->current->records;
    v->slot=out;memcpy(out,&v->exact,sizeof *out);return leave(p,SSX3_FRAME_PRESENT_OK);
}
enum ssx3_frame_present_code ssx3_host_frame_present_release(ssx3_host_frame_present *p,struct ssx3_frame_present_view *view){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
    if(!view)return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
    for(unsigned i=0;i<16;i++)if(p->readers[i].slot==view&&!memcmp(view,&p->readers[i].exact,sizeof *view)){
        memset(view,0,sizeof *view);memset(&p->readers[i],0,sizeof p->readers[i]);return leave(p,SSX3_FRAME_PRESENT_OK);}
    return leave(p,SSX3_FRAME_PRESENT_STALE);
}
static int pending(ssx3_host_frame_present *p){return p->candidate||(p->current&&!p->current->acknowledged&&!p->current->abandoned);}
enum ssx3_frame_present_code ssx3_host_frame_present_pause(ssx3_host_frame_present *p,unsigned paused){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;

    if(p->closing)return leave(p,SSX3_FRAME_PRESENT_CLOSING);
    if(paused>1)return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
    if(pending(p)||p->display_phase||p->gamma_pending||p->gamma_applied)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(paused==p->paused)return leave(p,SSX3_FRAME_PRESENT_OK);
    if(p->display_clock){ssx3_frame_clock_outcome d=paused?ssx3_host_frame_clock_pause(p->display_clock):ssx3_host_frame_clock_resume(p->display_clock);if(d.code)return leave(p,clock_error(p,d,SSX3_FRAME_PRESENT_WAIT));}
    ssx3_frame_clock_outcome r=paused?ssx3_host_frame_clock_pause(p->clock):ssx3_host_frame_clock_resume(p->clock);
    if(r.code){if(p->display_clock){ssx3_frame_clock_outcome undo=paused?ssx3_host_frame_clock_resume(p->display_clock):ssx3_host_frame_clock_pause(p->display_clock);if(undo.code)return leave(p,clock_error(p,undo,SSX3_FRAME_PRESENT_WAIT));}return leave(p,clock_error(p,r,SSX3_FRAME_PRESENT_WAIT));}
    p->paused=paused;return leave(p,SSX3_FRAME_PRESENT_OK);
}
static enum ssx3_frame_present_code resize_leave(ssx3_host_frame_present *p,enum ssx3_frame_present_code c)
{
 if(p->resize_reverting){p->error=p->resize_error;p->error.terminal=p->terminal;}
 return leave(p,c);
}
static enum ssx3_frame_present_code video_pacing(ssx3_host_frame_present *p)
{
 if(p->frame_limit==p->video_target.frame_limit)return SSX3_FRAME_PRESENT_OK;
 ssx3_frame_clock_prepared next={1,SSX3_FRAME_CLOCK_MONOTONIC_ABSOLUTE_V1,SSX3_FRAME_CLOCK_RATE,p->video_target.frame_limit,1};
 ssx3_frame_clock_outcome r=ssx3_host_frame_clock_set_rate(p->clock,&next);
 if(r.code)return clock_error(p,r,SSX3_FRAME_PRESENT_WAIT);
 p->options.pacing=next;return SSX3_FRAME_PRESENT_OK;
}
static enum ssx3_frame_present_code resize_begin_revert(ssx3_host_frame_present *p,enum ssx3_frame_present_code c)
{
 if(c==SSX3_FRAME_PRESENT_BUSY)return c;
 if(p->resize_reverting){
  recovery_error(p,&p->resize_error,c);p->resize_error=p->error;
  if(!p->video_fallback&&p->terminal.kind==SSX3_VK_PRESENT_TERMINAL_NONE){p->video_force_fallback=1;p->resize_stage=2;p->video_mode_issued=0;return SSX3_FRAME_PRESENT_BUSY;}
  return c;
 }
 if(p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE||p->closing)return c;
 p->resize_error=p->error;p->resize_error.code=c;
 p->resize_reverting=1;p->resize_stage=2;p->resize_started=SDL_GetTicks64();p->video_mode_issued=0;
 return SSX3_FRAME_PRESENT_BUSY;
}
static void resize_publish(ssx3_host_frame_present *p,const struct video_snapshot *actual)
{
 p->options.width=actual->drawable_width;p->options.height=actual->drawable_height;
 p->video_committed=*actual;p->video_valid=1;
 if(actual->value.mode==SSX3_HOST_VIDEO_WINDOWED&&!(actual->flags&(SDL_WINDOW_MAXIMIZED|SDL_WINDOW_MINIMIZED)))p->windowed=actual->value;
 else if(!p->resize_reverting){p->windowed=p->video_target;p->video_committed.value.window_width=p->windowed.window_width;
  p->video_committed.value.window_height=p->windowed.window_height;p->video_committed.value.window_x=p->windowed.window_x;
  p->video_committed.value.window_y=p->windowed.window_y;p->video_committed.value.window_positioned=p->windowed.window_positioned;}

 if(p->current&&p->current->render_version)ssx3_native_render_frame_version_swap(&p->retired_version,&p->current->render_version);
 free_frame(&p->current);
 if(!p->gamma_runtime_active){p->gamma_window_id=0;memset(p->gamma_bytes768,0,sizeof p->gamma_bytes768);}
 p->resize_stage=0;p->resize_width=p->resize_height=0;
}
static enum ssx3_frame_present_code video_apply_request(ssx3_host_frame_present *p,const struct ssx3_host_video_preferences *request,unsigned observed)
{
 enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(!request||(!observed&&ssx3_host_video_preferences_validate(request)))return resize_leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
 if(p->closing)return resize_leave(p,SSX3_FRAME_PRESENT_CLOSING);
 if(!p->device||!p->device->window||SDL_GetWindowFromID(p->device->id)!=p->device->window)return resize_leave(p,SSX3_FRAME_PRESENT_DISPLAY);
 if(p->terminal.kind!=SSX3_VK_PRESENT_TERMINAL_NONE)return resize_leave(p,fail(p,SSX3_FRAME_PRESENT_VULKAN,SSX3_FRAME_PRESENT_CREATE));
 if(p->resize_stage&&(p->resize_observed!=observed||(!observed&&!video_request_equal(request,&p->video_request))))return resize_leave(p,SSX3_FRAME_PRESENT_BUSY);
 struct video_snapshot actual={0};int captured=video_capture(p,&actual);
 if(!p->resize_stage){
  if(captured)return resize_leave(p,video_error(p,captured));
  if(!live(p->device)||!p->video_valid)return resize_leave(p,SSX3_FRAME_PRESENT_DISPLAY);
  if(pending(p)||readers(p)||p->gamma_slot||p->gamma_pending||p->gamma_applied)return resize_leave(p,SSX3_FRAME_PRESENT_BUSY);
  p->video_request=p->video_target=*request;p->video_fallback=p->video_force_fallback=0;
  size_t index=0;int e=video_plan(p,0,&index);
  if(e&&!observed)return resize_leave(p,video_error(p,e));
  int same=video_controls_equal(&actual.value,&p->video_target)&&actual.drawable_width==p->options.width&&actual.drawable_height==p->options.height;
  if(same&&(!request->window_positioned||request->mode!=SSX3_HOST_VIDEO_WINDOWED||
    (request->window_x==actual.value.window_x&&request->window_y==actual.value.window_y))){
   c=video_pacing(p);if(c)return resize_leave(p,c);
   p->video_committed.value.physics_hz=p->physics_hz=p->video_target.physics_hz;
   p->video_committed.value.frame_limit=p->frame_limit=p->video_target.frame_limit;
   return resize_leave(p,SSX3_FRAME_PRESENT_OK);
  }
  c=retire_display(p,0);if(c)return resize_leave(p,c);
  c=retire_version(p,&p->retired_version);if(c)return resize_leave(p,c);
  p->video_before=(observed||actual.drawable_width!=p->options.width||actual.drawable_height!=p->options.height)?p->video_committed:actual;
  p->resize_stage=2;p->resize_observed=observed;p->resize_reverting=p->resize_reverted=0;p->video_mode_issued=0;
  p->resize_started=SDL_GetTicks64();memset(&p->resize_error,0,sizeof p->resize_error);
  if(e){c=video_error(p,e);return resize_leave(p,resize_begin_revert(p,c));}
 }else if(observed&&!p->resize_reverting&&!video_request_equal(request,&p->video_request)){
  p->video_request=p->video_target=*request;p->video_mode_issued=0;
  if(p->resize_stage>=3)p->resize_stage=2;p->resize_started=SDL_GetTicks64();
 }
 if(SDL_GetWindowFlags(p->device->window)&SDL_WINDOW_MINIMIZED)return resize_leave(p,SSX3_FRAME_PRESENT_BUSY);
 if(!p->resize_reverting&&p->video_mode_issued&&(p->resize_stage==4||p->resize_stage==5)&&SDL_GetTicks64()-p->resize_started>=2000u){
  c=fail(p,SSX3_FRAME_PRESENT_DISPLAY,SSX3_FRAME_PRESENT_CREATE);return resize_leave(p,resize_begin_revert(p,c));
 }
 if(p->resize_reverting)memset(&p->error,0,sizeof p->error);
 if(p->resize_stage==2||p->resize_stage==6){
  if(p->device->vulkan){c=dispose_device(p,p->device);if(c)return resize_leave(p,resize_begin_revert(p,c));
   enum ssx3_vk_status v=ssx3_vk_present_close(&p->device->vulkan);
   if(v==SSX3_VK_BUSY||v==SSX3_VK_TIMEOUT)return resize_leave(p,SSX3_FRAME_PRESENT_BUSY);
   if(v){c=vk_error(p,p->device,v,SSX3_FRAME_PRESENT_RELEASE);return resize_leave(p,resize_begin_revert(p,c));}}
  p->resize_stage=p->video_mode_issued?5:3;
 }
 if(p->resize_stage==3){
  size_t index=0;int e=video_plan(p,p->resize_reverting,&index);
  if(!e)e=video_issue(p,index);
  if(e){c=video_error(p,e);return resize_leave(p,resize_begin_revert(p,c));}
  p->video_mode_issued=1;p->resize_started=SDL_GetTicks64();p->resize_stage=4;
 }
 if(p->resize_stage==4||p->resize_stage==5){
  int e=video_capture(p,&actual);
  unsigned geometry=1;
  if(!e&&p->resize_reverting&&!p->video_fallback&&p->video_target.mode==SSX3_HOST_VIDEO_WINDOWED){
   geometry=((actual.flags&SDL_WINDOW_MAXIMIZED)!=0)==((p->video_before.flags&SDL_WINDOW_MAXIMIZED)!=0);
   if(!(p->video_before.flags&SDL_WINDOW_MAXIMIZED)&&p->video_before.value.window_positioned)
    geometry=geometry&&actual.value.window_x==p->video_before.value.window_x&&actual.value.window_y==p->video_before.value.window_y;
  }
  struct ssx3_host_video_preferences geometry_target=p->video_target;geometry_target.presentation=p->presentation;geometry_target.quality=p->quality;
  geometry_target.quality.antialiasing=observed_antialiasing(p->quality.antialiasing,p->source_scale,p->source_samples);
  if(!e&&p->resize_reverting&&p->video_mode_issued&&geometry_target.mode==SSX3_HOST_VIDEO_WINDOWED&&
     actual.value.mode==SSX3_HOST_VIDEO_WINDOWED&&actual.drawable_width&&actual.drawable_height&&
     (!geometry||actual.value.width!=geometry_target.width||actual.value.height!=geometry_target.height)&&
     SDL_GetTicks64()-p->resize_started>=2000u){
   struct ssx3_host_video_preferences fitted=geometry_target;
   fitted.width=actual.value.width;fitted.height=actual.value.height;
   fitted.window_width=actual.value.window_width;fitted.window_height=actual.value.window_height;
   if(video_controls_equal(&actual.value,&fitted)&&!ssx3_host_video_preferences_validate(&fitted)&&
      size_ok(&p->options,actual.drawable_width,actual.drawable_height)){
    geometry_target=fitted;geometry=1;p->video_fallback=1;
   }
  }
  if(e||!geometry||!video_controls_equal(&actual.value,&geometry_target)||!actual.drawable_width||!actual.drawable_height){
   if(SDL_GetTicks64()-p->resize_started<2000u)return resize_leave(p,SSX3_FRAME_PRESENT_BUSY);
   c=video_error(p,e?e:ENOTSUP);
   if(p->resize_reverting){
    struct ssx3_host_video_capabilities caps={0};int queried=ssx3_host_video_capabilities_query(&caps);
    if(!queried)quality_limits(p,&caps.max_anisotropy,&caps.max_mip_bias_quarters);
    if(!queried)queried=render_limits(p,&caps.render_max_width,&caps.render_max_height);
    if(!queried)queried=antialias_limits(p,&caps.antialiasing_mask);
    struct ssx3_host_video_preferences target=p->video_target;
    int unavailable=queried?queried:ssx3_host_video_capabilities_validate_request(&caps,&target);ssx3_host_video_capabilities_clear(&caps);
    if(unavailable){p->resize_stage=2;p->video_mode_issued=0;}
   }
   return resize_leave(p,resize_begin_revert(p,c));
  }
  if(!size_ok(&p->options,actual.drawable_width,actual.drawable_height)){
   c=video_error(p,ERANGE);return resize_leave(p,resize_begin_revert(p,c));
  }
  p->resize_stage=5;
  enum ssx3_vk_status v=ssx3_vk_present_open_mode(&p->device->vulkan,&p->shared,p->device->window,actual.drawable_width,actual.drawable_height,p->video_target.presentation);
  sync_terminal(p,p->device);
  if(v){if(p->device->vulkan)p->resize_stage=6;
   if(v==SSX3_VK_BUSY||v==SSX3_VK_TIMEOUT||v==SSX3_VK_NOT_READY)return resize_leave(p,SSX3_FRAME_PRESENT_BUSY);
   c=vk_error(p,p->device,v,SSX3_FRAME_PRESENT_CREATE);return resize_leave(p,resize_begin_revert(p,c));}
  c=video_pacing(p);if(c){p->resize_stage=6;return resize_leave(p,resize_begin_revert(p,c));}
  p->physics_hz=actual.value.physics_hz=p->video_target.physics_hz;
  p->frame_limit=actual.value.frame_limit=p->video_target.frame_limit;
  p->presentation=actual.value.presentation=p->video_target.presentation;
  p->quality=actual.value.quality=p->video_target.quality;
  unsigned reverted=p->resize_reverting;resize_publish(p,&actual);rebuild_gamma(p);p->resize_reverting=0;p->resize_reverted=reverted;
  if(reverted){p->error=p->resize_error;return resize_leave(p,SSX3_FRAME_PRESENT_RESTORED);}
 }
 return resize_leave(p,SSX3_FRAME_PRESENT_OK);
}
static enum ssx3_frame_present_code resize_request(ssx3_host_frame_present *p,uint32_t w,uint32_t h,unsigned observed)
{
 enum ssx3_frame_present_code c=enter(p);if(c)return c;
 struct ssx3_host_video_preferences request;
 if(p->resize_stage)request=p->video_request;
 else{struct video_snapshot actual={0};int e=video_capture(p,&actual);if(e)return leave(p,video_error(p,e));request=actual.value;}
 if(!p->resize_reverting&&(!observed||request.mode==SSX3_HOST_VIDEO_WINDOWED)){request.width=w;request.height=h;
  if(request.mode==SSX3_HOST_VIDEO_WINDOWED){request.window_width=w;request.window_height=h;}}
 c=leave(p,SSX3_FRAME_PRESENT_OK);return c?c:video_apply_request(p,&request,observed);
}
enum ssx3_frame_present_code ssx3_host_frame_present_resize(ssx3_host_frame_present *p,uint32_t w,uint32_t h)
{return resize_request(p,w,h,0);}
enum ssx3_frame_present_code ssx3_host_frame_present_resize_observed(ssx3_host_frame_present *p,uint32_t w,uint32_t h)
{return resize_request(p,w,h,1);}
int ssx3_host_frame_present_video_apply(ssx3_host_frame_present *p,const struct ssx3_host_video_preferences *request,unsigned *restored)
{
 if(!restored)return EINVAL;*restored=0;enum ssx3_frame_present_code c=video_apply_request(p,request,0);
 if(c==SSX3_FRAME_PRESENT_OK)return 0;
 if(c==SSX3_FRAME_PRESENT_RESTORED){*restored=1;return 0;}
 return c==SSX3_FRAME_PRESENT_BUSY?EAGAIN:c==SSX3_FRAME_PRESENT_THREAD?EPERM:c==SSX3_FRAME_PRESENT_ARGUMENT?EINVAL:
  c==SSX3_FRAME_PRESENT_LIMIT?ERANGE:c==SSX3_FRAME_PRESENT_RESOURCES?ENOMEM:c==SSX3_FRAME_PRESENT_CLOSING?ECANCELED:EIO;
}
int ssx3_host_frame_present_video_observe(ssx3_host_frame_present *p,struct ssx3_host_video_observation *out)
{
 enum ssx3_frame_present_code c=enter(p);if(c)return c==SSX3_FRAME_PRESENT_THREAD?EPERM:c==SSX3_FRAME_PRESENT_BUSY?EAGAIN:EINVAL;
 if(!destination(p,out,sizeof *out))return leave(p,SSX3_FRAME_PRESENT_ARGUMENT),EINVAL;
 struct video_snapshot actual={0};int e=video_capture(p,&actual);
 if(!e){
  unsigned defined=p->current&&p->current->receipt.present_invoked&&p->current->receipt.vulkan_present_accepted&&p->current->receipt.pixel_defined;
  *out=(struct ssx3_host_video_observation){.current=actual.value,.drawable_width=actual.drawable_width,.drawable_height=actual.drawable_height,
   .desktop_refresh=actual.desktop_refresh,.publication=p->publication,.minimized=(actual.flags&SDL_WINDOW_MINIMIZED)!=0,
   .closing=p->closing,.resize_pending=p->resize_stage!=0,.recovered_fallback=p->video_fallback,.presented=defined&&actual.drawable_width==p->options.width&&actual.drawable_height==p->options.height};
  if(!p->resize_stage&&out->presented){p->video_committed=actual;p->video_valid=1;}
 }
 pthread_mutex_unlock(&p->lock);return e;
}
int ssx3_host_frame_present_video_capabilities(ssx3_host_frame_present *p,struct ssx3_host_video_capabilities *out)
{
 enum ssx3_frame_present_code c=enter(p);
 if(c)return c==SSX3_FRAME_PRESENT_THREAD?EPERM:c==SSX3_FRAME_PRESENT_BUSY?EBUSY:EINVAL;
 int e=0;
 if(!destination(p,out,sizeof *out))e=EINVAL;
 else if(out->displays||out->display_count||out->presentation_mask||out->render_max_width||out->render_max_height||out->max_anisotropy||out->max_mip_bias_quarters)e=EBUSY;
 else if(p->closing||!p->video||p->resize_stage||!live(p->device))e=EBUSY;
 else {
  uint32_t mask=0;enum ssx3_vk_status v=ssx3_vk_present_modes(p->device->vulkan,&mask);
  if(v){if(v==SSX3_VK_BUSY||v==SSX3_VK_NOT_READY||v==SSX3_VK_TIMEOUT)e=EAGAIN;
   else{vk_error(p,p->device,v,SSX3_FRAME_PRESENT_CREATE);e=EIO;}}
  else{e=ssx3_host_video_capabilities_query(out);if(!e){out->presentation_mask=mask;
   e=render_limits(p,&out->render_max_width,&out->render_max_height);if(!e)e=antialias_limits(p,&out->antialiasing_mask);quality_limits(p,&out->max_anisotropy,&out->max_mip_bias_quarters);
   if(e)ssx3_host_video_capabilities_clear(out);}
  }
 }
 pthread_mutex_unlock(&p->lock);return e;
}
int ssx3_host_frame_present_source_quiesce(ssx3_host_frame_present *p)
{
 enum ssx3_frame_present_code c=enter(p);if(c)return c==SSX3_FRAME_PRESENT_BUSY?EAGAIN:EINVAL;
 if(p->closing){leave(p,SSX3_FRAME_PRESENT_CLOSING);return ECANCELED;}
 if(p->resize_stage||pending(p)||readers(p)||p->gamma_slot||p->gamma_pending||p->gamma_applied){leave(p,SSX3_FRAME_PRESENT_BUSY);return EAGAIN;}
 c=retire_display(p,0);if(!c)c=retire_version(p,&p->retired_version);
 if(!c&&p->current){if(p->current->render_version)ssx3_native_render_frame_version_swap(&p->retired_version,&p->current->render_version);free_frame(&p->current);}
 if(!c)c=retire_version(p,&p->retired_version);leave(p,c);
 return !c?0:c==SSX3_FRAME_PRESENT_BUSY?EAGAIN:EIO;
}
int ssx3_host_frame_present_source_extent(ssx3_host_frame_present *p,uint32_t w,uint32_t h)
{return ssx3_host_frame_present_source_configuration(p,w,h,1,1);}
int ssx3_host_frame_present_source_configuration(ssx3_host_frame_present *p,uint32_t w,uint32_t h,unsigned scale,unsigned samples)
{
 enum ssx3_frame_present_code c=enter(p);if(c)return c==SSX3_FRAME_PRESENT_BUSY?EAGAIN:EINVAL;
 int e=0;
 if(p->closing)e=ECANCELED;
 else if(p->resize_stage||p->current||p->candidate||p->display_phase||p->retired_version||readers(p))e=EAGAIN;
 else if((samples!=1&&samples!=2&&samples!=4)||(samples>1&&scale!=1)||(scale!=1&&scale!=2)||!(p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK)||!w||!h||w%scale||h%scale||w>SSX3_HOST_RENDER_MAX_AXIS||h>SSX3_HOST_RENDER_MAX_AXIS||
  ssx3_host_video_aspect_extent(w,h)==SSX3_HOST_VIDEO_ASPECT_COUNT||
  (uint64_t)w*h*4u>p->options.maximum_source_bytes)e=ERANGE;
 else{struct ssx3_frame_present_options next=p->options;next.source_width=w;next.source_height=h;
  uint32_t x,y,vw,vh;if(!fit_viewport(&next,next.width,next.height,&x,&y,&vw,&vh))e=ERANGE;else{p->options=next;p->source_scale=scale;p->source_samples=samples;p->video_committed.value.render_width=w/scale;p->video_committed.value.render_height=h/scale;p->video_committed.value.quality.antialiasing=observed_antialiasing(p->quality.antialiasing,scale,samples);p->video_committed.value.aspect=ssx3_host_video_aspect_extent(w,h);}}
 pthread_mutex_unlock(&p->lock);return e;
}
enum ssx3_frame_present_code ssx3_host_frame_present_reset_clock(ssx3_host_frame_present *p,const ssx3_frame_clock_prepared *prepared){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(p->closing)return leave(p,SSX3_FRAME_PRESENT_CLOSING);
    if(pending(p)||p->display_phase||p->gamma_pending||p->gamma_applied)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    ssx3_frame_clock_outcome r=ssx3_host_frame_clock_reset(p->clock,prepared);
    if(r.code)return leave(p,clock_error(p,r,SSX3_FRAME_PRESENT_WAIT));
    p->options.pacing=*prepared;p->paused=0;return leave(p,SSX3_FRAME_PRESENT_OK);
}
enum ssx3_frame_present_code ssx3_host_frame_present_get_state(ssx3_host_frame_present *p,struct ssx3_frame_present_state *out){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
    struct ssx3_frame_present_state s;memset(&s,0,sizeof s);s.owner_generation=p->generation;s.publication_id=p->publication;
    s.discarded_attempts=p->discarded;s.width=p->options.width;s.height=p->options.height;s.window_id=p->device?p->device->id:0;
    s.active_gamma=p->gamma_slot!=NULL;s.active_views=readers(p);s.paused=p->paused;s.closing=p->closing;s.candidate=p->candidate!=NULL;
    s.candidate_present_accepted=p->candidate&&p->candidate->present_accepted;s.resize_pending=p->resize_stage!=0;s.resize_reverted=p->resize_reverted;s.resize_observed=p->resize_observed;s.initial_recovered=p->initial_recovered;
    s.presented_defined=p->current&&p->current->receipt.present_invoked&&p->current->receipt.vulkan_present_accepted&&p->current->receipt.pixel_defined;
    s.pending_ack=p->current&&!p->current->acknowledged&&!p->current->abandoned;
    if(p->clock){ssx3_frame_clock_state clock={0};ssx3_frame_clock_outcome r=ssx3_host_frame_clock_get_state(p->clock,&clock);
        if(r.code)return leave(p,clock_error(p,r,SSX3_FRAME_PRESENT_WAIT));
        s.active_alarms=clock.active_alarms;}
    if((p->options.flags&SSX3_FRAME_PRESENT_WINDOWED)&&p->device&&p->device->window){
        s.observed_window_flags=SDL_GetWindowFlags(p->device->window);
        const char *driver=SDL_GetCurrentVideoDriver();if(driver)SDL_strlcpy(s.driver,driver,sizeof s.driver);
    }
    if(p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK){
        s.output_policy=fit_policy(&p->options,p->source_scale);s.source_width=p->options.source_width;s.source_height=p->options.source_height;
    }
    memcpy(out,&s,sizeof s);return leave(p,SSX3_FRAME_PRESENT_OK);
}
enum ssx3_frame_present_code ssx3_host_frame_present_last_error(ssx3_host_frame_present *p,struct ssx3_frame_present_error *out){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
    memcpy(out,&p->error,sizeof *out);out->terminal=p->terminal;return leave(p,SSX3_FRAME_PRESENT_OK);
}
enum ssx3_frame_present_code ssx3_host_frame_present_destroy(ssx3_host_frame_present **owner){
    if(!owner||!*owner)return SSX3_FRAME_PRESENT_ARGUMENT;
    ssx3_host_frame_present *p=*owner;enum ssx3_frame_present_code c=enter(p);if(c)return c;
    if(p->owner!=owner)return leave(p,SSX3_FRAME_PRESENT_STALE);
    if(p->gamma_slot||readers(p)||(p->current&&!p->current->acknowledged&&!p->current->abandoned))return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(p->clock){ssx3_frame_clock_state clock={0};ssx3_frame_clock_outcome r=ssx3_host_frame_clock_get_state(p->clock,&clock);
        if(r.code)return leave(p,clock_error(p,r,SSX3_FRAME_PRESENT_ACK));
        if(clock.active_alarms)return leave(p,SSX3_FRAME_PRESENT_BUSY);}
    p->closing=1;
    if(p->candidate){c=settle(p,p->candidate,1);if(c)return leave(p,c);free_frame(&p->candidate);}
    c=retire_display(p,1);if(c)return leave(p,c);
    if(p->display_pipeline_cache){enum ssx3_vk_status v=ssx3_vk_runtime_pipeline_cache_close(&p->shared,&p->display_pipeline_cache);if(v)return leave(p,replay_error(p,v,SSX3_FRAME_PRESENT_RELEASE));}
    c=retire_version(p,&p->retired_version);if(c)return leave(p,c);
    if(p->current){c=retire_version(p,&p->current->render_version);if(c)return leave(p,c);}
    if(p->display_clock){ssx3_frame_clock_outcome r=ssx3_host_frame_clock_destroy(&p->display_clock);if(r.code)return leave(p,clock_error(p,r,SSX3_FRAME_PRESENT_ACK));}
    if(p->clock){ssx3_frame_clock_outcome r=ssx3_host_frame_clock_destroy(&p->clock);
        if(r.code)return leave(p,clock_error(p,r,SSX3_FRAME_PRESENT_ACK));}
    c=drop(p,&p->next_device);if(c)return leave(p,c);
    c=drop(p,&p->device);if(c)return leave(p,c);
    enum ssx3_vk_status vk=ssx3_vk_device_close(&p->shared);
    if(vk){if(!p->error.native_error.status)p->error.native_error=p->shared.error;return leave(p,fail(p,SSX3_FRAME_PRESENT_VULKAN,SSX3_FRAME_PRESENT_RELEASE));}
    vk=ssx3_vk_instance_close(&p->shared);
    if(vk){if(!p->error.native_error.status)p->error.native_error=p->shared.error;return leave(p,fail(p,SSX3_FRAME_PRESENT_VULKAN,SSX3_FRAME_PRESENT_RELEASE));}
    free_frame(&p->current);if(p->video)SDL_QuitSubSystem(SDL_INIT_VIDEO);
    pthread_mutex_unlock(&p->lock);pthread_mutex_destroy(&p->lock);free(p);*owner=NULL;return SSX3_FRAME_PRESENT_OK;
}

ssx3_frame_clock_outcome ssx3_host_frame_present_alarm_open(ssx3_host_frame_present *p,ssx3_host_clock_alarm **out){
 enum ssx3_frame_present_code c=enter(p);ssx3_frame_clock_outcome r={0};
 if(c){r.code=c==SSX3_FRAME_PRESENT_THREAD?SSX3_FRAME_CLOCK_THREAD:c==SSX3_FRAME_PRESENT_BUSY?SSX3_FRAME_CLOCK_BUSY:SSX3_FRAME_CLOCK_ARGUMENT;return r;}
 if(p->closing||!p->clock)r.code=SSX3_FRAME_CLOCK_STATE;
 else if(!destination(p,out,sizeof *out))r.code=SSX3_FRAME_CLOCK_ARGUMENT;
 else r=ssx3_host_frame_clock_alarm_open(p->clock,out);
 pthread_mutex_unlock(&p->lock);return r;
}

int ssx3_host_frame_present_gamma_current(const ssx3_host_frame_present *p,
 const struct ssx3_frame_gamma_receipt *r){
    return p&&r&&p->owner&&*p->owner==p&&p->gamma_slot==r&&
        !memcmp(r,&p->gamma_exact,sizeof *r)&&r->owner==p&&
        r->original_slot==r&&r->owner_generation==p->generation&&
        p->device&&r->window_native==p->device->window&&r->window_id==p->device->id&&
        p->gamma_window_id==p->device->id&&r->software_lut_committed==1&&
        r->installation_generation==p->gamma_generation&&r->lease_generation==p->gamma_lease&&
        !memcmp(r->bytes768,p->gamma_bytes768,768);
}
enum ssx3_frame_present_code ssx3_host_frame_present_gamma_install(
 ssx3_host_frame_present *p,const unsigned char bytes[768],struct ssx3_frame_gamma_receipt *out){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(!bytes||768u>UINTPTR_MAX-(uintptr_t)bytes||!destination(p,out,sizeof *out)||
        overlap(bytes,768,out,sizeof *out))return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
    const struct ssx3_frame_gamma_receipt empty={0};
    if(memcmp(out,&empty,sizeof *out))return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
    if(p->closing)return leave(p,SSX3_FRAME_PRESENT_CLOSING);
    if(p->gamma_slot||p->gamma_runtime_active||pending(p)||readers(p)||p->display_phase||p->gamma_pending||p->gamma_applied)return leave(p,SSX3_FRAME_PRESENT_BUSY);
    if(!(p->options.flags&SSX3_FRAME_PRESENT_WINDOWED)||!live(p->device)||
        !(SDL_GetWindowFlags(p->device->window)&SDL_WINDOW_SHOWN))
        return leave(p,SSX3_FRAME_PRESENT_DISPLAY);
    if(p->gamma_generation==UINT64_MAX||p->gamma_lease==UINT64_MAX)return leave(p,SSX3_FRAME_PRESENT_LIMIT);
    unsigned cached=p->gamma_window_id==p->device->id&&!memcmp(bytes,p->gamma_bytes768,768);
    if(!cached){memcpy(p->gamma_bytes768,bytes,768);p->gamma_generation++;}
    p->gamma_window_id=p->device->id;
    rebuild_gamma(p);
    memset(&p->gamma_exact,0,sizeof p->gamma_exact);
    p->gamma_exact.owner=p;p->gamma_exact.original_slot=out;
    p->gamma_exact.owner_generation=p->generation;
    p->gamma_exact.installation_generation=p->gamma_generation;p->gamma_exact.lease_generation=++p->gamma_lease;
    p->gamma_exact.window_native=p->device->window;p->gamma_exact.window_id=p->device->id;
    p->gamma_exact.software_lut_committed=1;p->gamma_exact.cache_reused=cached;
    memcpy(p->gamma_exact.bytes768,p->gamma_bytes768,768);
    p->gamma_slot=out;*out=p->gamma_exact;return leave(p,SSX3_FRAME_PRESENT_OK);
}
enum ssx3_frame_present_code ssx3_host_frame_present_gamma_release(
 ssx3_host_frame_present *p,struct ssx3_frame_gamma_receipt *r){
    enum ssx3_frame_present_code c=enter(p);if(c)return c;
    if(!ssx3_host_frame_present_gamma_current(p,r))return leave(p,SSX3_FRAME_PRESENT_STALE);
    p->gamma_slot=NULL;memset(r,0,sizeof *r);memset(&p->gamma_exact,0,sizeof p->gamma_exact);
    return leave(p,SSX3_FRAME_PRESENT_OK);
}


static enum ssx3_frame_present_code consume_stopped_gamma(ssx3_host_frame_present *p,const unsigned char bytes[768],unsigned *matches){
 if(!p->gamma_stopped)return SSX3_FRAME_PRESENT_STATE;
 if(memcmp(bytes,p->pending_gamma,768))return SSX3_FRAME_PRESENT_BUSY;
 enum ssx3_frame_present_code code=p->gamma_stop_code;
 if(code==SSX3_FRAME_PRESENT_OK)*matches=1;else p->error=p->gamma_stop_error;
 p->gamma_pending=p->gamma_applied=p->gamma_committed=p->gamma_stopped=0;
 p->gamma_stop_code=SSX3_FRAME_PRESENT_OK;memset(&p->gamma_stop_error,0,sizeof p->gamma_stop_error);memset(p->pending_gamma,0,sizeof p->pending_gamma);
 return code;
}
enum ssx3_frame_present_code ssx3_host_frame_present_gamma_finish_stopped(ssx3_host_frame_present *p,const unsigned char bytes[768],unsigned *matches){
 enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
 if(!bytes||!matches||!destination(p,matches,sizeof *matches)||(uintptr_t)bytes>UINTPTR_MAX-768u||overlap(bytes,768,matches,sizeof *matches))return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
 return leave(p,consume_stopped_gamma(p,bytes,matches));
}

/* Real per-window presentation LUT. Runtime ownership is the window itself;
 * neither a diagnostic receipt nor an epoch counter grants this operation. */
enum ssx3_frame_present_code ssx3_host_frame_present_gamma_runtime(
 ssx3_host_frame_present *p,const unsigned char bytes[768],unsigned apply,unsigned *matches){
 enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
 if(!bytes||!matches||apply>1||!destination(p,matches,sizeof *matches)||
    (uintptr_t)bytes>UINTPTR_MAX-768u||overlap(bytes,768,matches,sizeof *matches))
  return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
 if(apply&&p->gamma_stopped)return leave(p,consume_stopped_gamma(p,bytes,matches));
 if(p->closing||!live(p->device))return leave(p,SSX3_FRAME_PRESENT_DISPLAY);
 if(p->gamma_slot)return leave(p,SSX3_FRAME_PRESENT_BUSY);
 unsigned same=1;
 if(p->gamma_window_id){
  if(p->gamma_window_id!=p->device->id)return leave(p,SSX3_FRAME_PRESENT_STALE);
  same=!memcmp(bytes,p->gamma_bytes768,768);
 }else for(unsigned i=0;i<768;i++)if(bytes[i]!=(unsigned char)i){same=0;break;}
 if(apply){
  unsigned char effective[768];compose_gamma(effective,bytes,p->quality.brightness);
  if(p->display_clock&&p->current){
   if(p->gamma_applied){if(memcmp(bytes,p->pending_gamma,768))return leave(p,SSX3_FRAME_PRESENT_BUSY);p->gamma_applied=0;*matches=1;return leave(p,SSX3_FRAME_PRESENT_OK);}
   if(p->gamma_pending){if(memcmp(bytes,p->pending_gamma,768))return leave(p,SSX3_FRAME_PRESENT_BUSY);return leave(p,SSX3_FRAME_PRESENT_BUSY);}
   if(pending(p)||readers(p)||p->display_phase)return leave(p,SSX3_FRAME_PRESENT_BUSY);
   if(!p->current->acknowledged||!p->current->receipt.pixel_defined)return leave(p,SSX3_FRAME_PRESENT_STATE);
   if(p->current->receipt.source.kind!=SSX3_FRAME_PRESENT_JOB_IMAGE){size_t n=(size_t)p->options.width*p->options.height*4u;struct frame *f=p->current;
    if(!f->rgba)return leave(p,SSX3_FRAME_PRESENT_STATE);
    if(!((f->staged&&f->staged_bytes==n)||(f->job_rgba&&f->job_bytes==n)))return leave(p,SSX3_FRAME_PRESENT_STATE);}
   if(p->gamma_generation==UINT64_MAX)return leave(p,SSX3_FRAME_PRESENT_LIMIT);
   memcpy(p->pending_gamma,bytes,768);p->gamma_pending=1;return leave(p,SSX3_FRAME_PRESENT_BUSY);
  }
  if(pending(p)||readers(p)||p->display_phase)return leave(p,SSX3_FRAME_PRESENT_BUSY);
  struct frame *f=p->current;size_t n=(size_t)p->options.width*p->options.height*4u;
  if(!f){
   /* Renderer startup establishes its real per-window LUT before the first
    * game presentation. There is no retained image to repaint; the existing
    * upload path consumes this LUT when an actual frame arrives. Leave the
    * current frame, pixels, clock and presentation ownership untouched. */
   memcpy(p->gamma_bytes768,bytes,768);p->gamma_window_id=p->device->id;rebuild_gamma(p);
   p->gamma_runtime_active=1;
   if(p->gamma_generation<UINT64_MAX)++p->gamma_generation;
   *matches=1;return leave(p,SSX3_FRAME_PRESENT_OK);
  }
  if(f->receipt.source.kind==SSX3_FRAME_PRESENT_JOB_IMAGE){
   if(!f->acknowledged||f->abandoned||!f->receipt.pixel_defined)return leave(p,SSX3_FRAME_PRESENT_STATE);
   const uint32_t viewport[4]={f->receipt.viewport_x,f->receipt.viewport_y,f->receipt.viewport_width,f->receipt.viewport_height};
   struct ssx3_vk_present_effect effect={0};
   enum ssx3_vk_status v=ssx3_vk_present_repaint_gamma_scaled(p->device->vulkan,viewport,fit_filter(&p->options),effective,f->source_scale,&effect);
   sync_terminal(p,p->device);
   if(!v||effect.present_accepted){
    memcpy(p->gamma_bytes768,bytes,768);p->gamma_window_id=p->device->id;p->gamma_runtime_active=1;rebuild_gamma(p);
    if(p->gamma_generation<UINT64_MAX)++p->gamma_generation;
    f->receipt.software_gamma_installation=p->gamma_generation;free(f->rgba);f->rgba=NULL;
    f->receipt.pixel_oracle_checked=0;if(v)f->receipt.pixel_defined=0;
   }
   if(v)return leave(p,vk_error(p,p->device,v,vk_stage(effect.stage)));
   v=ssx3_vk_present_settle(p->device->vulkan);sync_terminal(p,p->device);
   if(v)return leave(p,vk_error(p,p->device,v,SSX3_FRAME_PRESENT_RELEASE));
   *matches=1;return leave(p,SSX3_FRAME_PRESENT_OK);
  }
  /* A DAC update changes the already displayed image as well. Only replay
   * an actual retained pre-LUT frame; unknown scanout is not invented. */
  const unsigned char *raw=f&&f->staged&&f->staged_bytes==n?f->staged:
   f&&f->job_rgba&&f->job_bytes==n?f->job_rgba:NULL;
  if(!f||!f->acknowledged||f->abandoned||!f->receipt.pixel_defined||!f->rgba||!raw)
   return leave(p,SSX3_FRAME_PRESENT_STATE);
  unsigned char *transformed=malloc(n),*readback=malloc(n);
  if(!transformed||!readback){free(transformed);free(readback);return leave(p,SSX3_FRAME_PRESENT_RESOURCES);}
  gamma_transform(effective,raw,transformed,n);
  struct ssx3_vk_present_effect effect={0};
  enum ssx3_vk_status v=ssx3_vk_present_execute(p->device->vulkan,transformed,n,readback,&effect);
  sync_terminal(p,p->device);
  if(!v||effect.present_accepted){
   /* If Vulkan accepted the new image, preserve that real side effect even
    * when a later native stage reports failure. */
   memcpy(p->gamma_bytes768,bytes,768);p->gamma_window_id=p->device->id;p->gamma_runtime_active=1;rebuild_gamma(p);
   if(p->gamma_generation<UINT64_MAX)++p->gamma_generation;
   f->receipt.software_gamma_installation=p->gamma_generation;
   if(!v)memcpy(f->rgba,readback,n);else{f->receipt.pixel_defined=0;f->receipt.pixel_oracle_checked=0;}
  }
  if(v){free(transformed);free(readback);return leave(p,vk_error(p,p->device,v,vk_stage(effect.stage)));}
  unsigned mismatch=memcmp(transformed,readback,n)!=0;
  free(transformed);free(readback);
  v=ssx3_vk_present_settle(p->device->vulkan);sync_terminal(p,p->device);
  if(v)return leave(p,vk_error(p,p->device,v,SSX3_FRAME_PRESENT_RELEASE));
  if(mismatch)return leave(p,fail(p,SSX3_FRAME_PRESENT_PIXELS,SSX3_FRAME_PRESENT_READBACK));
  same=1;
 }
 *matches=same;return leave(p,SSX3_FRAME_PRESENT_OK);
}

struct ssx3_vk_context *ssx3_host_frame_present_shared_context(ssx3_host_frame_present *p)
{
 if(!p||!pthread_equal(p->thread,pthread_self())||p->closing||p->resize_stage||!p->shared.device)return NULL;
 return &p->shared;
}
/* MAIN-only cooperative display cadence; does not touch Source clock or game. */
enum ssx3_frame_present_code ssx3_host_frame_present_display_enable(ssx3_host_frame_present *p){
 enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
 if(p->closing||p->paused||p->display_clock)return leave(p,SSX3_FRAME_PRESENT_STATE);
 ssx3_frame_clock_prepared rate={1,SSX3_FRAME_CLOCK_MONOTONIC_ABSOLUTE_V1,SSX3_FRAME_CLOCK_RATE,144,1};
 ssx3_frame_clock_outcome r=ssx3_host_frame_clock_create(&p->display_clock,&rate);
 return leave(p,r.code?clock_error(p,r,SSX3_FRAME_PRESENT_CREATE):SSX3_FRAME_PRESENT_OK);
}
static enum ssx3_frame_present_code display_pump(ssx3_host_frame_present *p,unsigned drain){
 enum ssx3_frame_present_code c=enter(p);if(c)return c;
 if(p->resize_stage)return leave(p,SSX3_FRAME_PRESENT_BUSY);
 if(!p->display_clock||p->closing||(p->paused&&!p->display_phase))return leave(p,SSX3_FRAME_PRESENT_OK);
 if(drain&&!p->display_phase)return leave(p,SSX3_FRAME_PRESENT_OK);
 if(readers(p)||(!p->display_phase&&p->candidate&&p->candidate->clock.receipt_id))return leave(p,SSX3_FRAME_PRESENT_BUSY);
 if(!p->display_phase&&p->gamma_pending){
  if(p->shared.submission_in_use||p->shared.command_state!=SSX3_VK_IDLE)return leave(p,SSX3_FRAME_PRESENT_BUSY);
  ssx3_frame_clock_outcome t=ssx3_host_frame_clock_poll(p->display_clock,&p->display_receipt);
  if(t.code==SSX3_FRAME_CLOCK_BUSY)return leave(p,SSX3_FRAME_PRESENT_OK);
  if(t.code)return leave(p,clock_error(p,t,SSX3_FRAME_PRESENT_WAIT));p->display_phase=5;
 }
 if(p->display_phase==5){
  struct frame *f=p->current;if(!f||(!f->receipt.pixel_defined&&!p->gamma_committed))return leave(p,fail(p,SSX3_FRAME_PRESENT_STATE,SSX3_FRAME_PRESENT_COPY));
  unsigned char effective[768];compose_gamma(effective,p->pending_gamma,p->quality.brightness);
  const uint32_t viewport[4]={f->receipt.viewport_x,f->receipt.viewport_y,f->receipt.viewport_width,f->receipt.viewport_height};struct ssx3_vk_present_effect effect={0};
  unsigned gpu=f->receipt.source.kind==SSX3_FRAME_PRESENT_JOB_IMAGE;enum ssx3_vk_status v;
  if(gpu)v=ssx3_vk_present_repaint_gamma_scaled(p->device->vulkan,viewport,fit_filter(&p->options),effective,f->source_scale,&effect);
  else {size_t n=(size_t)p->options.width*p->options.height*4u;const unsigned char *raw=f->staged&&f->staged_bytes==n?f->staged:f->job_rgba;
   if(!p->gamma_pending_rgba){p->gamma_pending_rgba=malloc(n);p->gamma_pending_readback=malloc(n);if(!p->gamma_pending_rgba||!p->gamma_pending_readback)return leave(p,fail(p,SSX3_FRAME_PRESENT_RESOURCES,SSX3_FRAME_PRESENT_COPY));p->gamma_pending_bytes=n;gamma_transform(effective,raw,p->gamma_pending_rgba,n);}
   v=ssx3_vk_present_execute(p->device->vulkan,p->gamma_pending_rgba,p->gamma_pending_bytes,p->gamma_pending_readback,&effect);}
  sync_terminal(p,p->device);
  if((!v||effect.present_accepted)&&!p->gamma_committed){p->gamma_committed=1;memcpy(p->gamma_bytes768,p->pending_gamma,768);p->gamma_window_id=p->device->id;p->gamma_runtime_active=1;rebuild_gamma(p);if(p->gamma_generation<UINT64_MAX)++p->gamma_generation;f->receipt.software_gamma_installation=p->gamma_generation;if(gpu){free(f->rgba);f->rgba=NULL;}f->receipt.pixel_oracle_checked=0;if(v)f->receipt.pixel_defined=0;}
  if(v)return leave(p,(v==SSX3_VK_BUSY||v==SSX3_VK_TIMEOUT)?SSX3_FRAME_PRESENT_BUSY:vk_error(p,p->device,v,vk_stage(effect.stage)));
  if(!gpu){memcpy(f->rgba,p->gamma_pending_readback,p->gamma_pending_bytes);free(p->gamma_pending_rgba);free(p->gamma_pending_readback);p->gamma_pending_rgba=p->gamma_pending_readback=NULL;p->gamma_pending_bytes=0;}
  f->receipt.pixel_defined=effect.content_defined;p->display_phase=6;
 }
 if(p->display_phase==6){ssx3_frame_clock_outcome t=ssx3_host_frame_clock_acknowledge(p->display_clock,&p->display_receipt);if(t.code)return leave(p,clock_error(p,t,SSX3_FRAME_PRESENT_ACK));p->gamma_pending=0;p->gamma_applied=1;p->gamma_committed=0;p->display_phase=0;return leave(p,SSX3_FRAME_PRESENT_OK);}
 if(!p->display_phase){
  if(p->shared.submission_in_use||p->shared.command_state!=SSX3_VK_IDLE)return leave(p,SSX3_FRAME_PRESENT_BUSY);
  if(!p->current||!p->current->acknowledged||!p->current->receipt.pixel_defined||!p->current->render_version)return leave(p,SSX3_FRAME_PRESENT_OK);
  if(!p->display_replay){enum ssx3_vk_status v=ssx3_native_render_frame_replay_create(&p->display_replay,&p->shared,p->current->render_version,&p->display_pipeline_cache);
   if(v==SSX3_VK_BUSY&&p->display_replay){enum ssx3_vk_status cleanup=ssx3_native_render_frame_replay_close(&p->display_replay);if(cleanup)return leave(p,replay_error(p,cleanup,SSX3_FRAME_PRESENT_RELEASE));}
   if(v)return leave(p,replay_error(p,v,SSX3_FRAME_PRESENT_CREATE));}
  if(!ssx3_native_render_frame_replay_has_draw(p->display_replay))return leave(p,SSX3_FRAME_PRESENT_OK);
  ssx3_frame_clock_outcome t=ssx3_host_frame_clock_poll(p->display_clock,&p->display_receipt);
  if(t.code==SSX3_FRAME_CLOCK_BUSY)return leave(p,SSX3_FRAME_PRESENT_OK);
  if(t.code)return leave(p,clock_error(p,t,SSX3_FRAME_PRESENT_WAIT));p->display_phase=1;
  enum ssx3_vk_status v=ssx3_native_render_frame_replay_execute(p->display_replay);
  if(v)return leave(p,replay_execution_error(p,v));p->display_phase=2;
 }
 if(p->display_phase==1){enum ssx3_vk_status v=ssx3_native_render_frame_replay_finish(p->display_replay);if(v)return leave(p,replay_execution_error(p,v));p->display_phase=2;}
 if(p->display_phase==2){enum ssx3_vk_status v=ssx3_native_render_frame_replay_output_borrow(p->display_replay,&p->display_image);if(v)return leave(p,replay_error(p,v,SSX3_FRAME_PRESENT_RETAIN));p->display_phase=3;}
 if(p->display_phase==3){uint32_t x=0,y=0,w=p->options.width,h=p->options.height;
  if((p->options.flags&SSX3_FRAME_PRESENT_FIT_MASK)&&!fit_viewport(&p->options,w,h,&x,&y,&w,&h))return leave(p,fail(p,SSX3_FRAME_PRESENT_LIMIT,SSX3_FRAME_PRESENT_COPY));
  uint32_t vp[4]={x,y,w,h};struct ssx3_vk_present_effect effect={0};
  enum ssx3_vk_status v=ssx3_vk_present_execute_native_image_scaled(p->device->vulkan,p->display_image,vp,fit_filter(&p->options),output_gamma(p),p->current->source_scale,&effect);
  sync_terminal(p,p->device);if(v)return leave(p,(v==SSX3_VK_BUSY||v==SSX3_VK_TIMEOUT)?SSX3_FRAME_PRESENT_BUSY:vk_error(p,p->device,v,vk_stage(effect.stage)));
  ssx3_native_render_frame_replay_output_release(p->display_replay,p->display_image);p->display_image=NULL;
  free(p->current->rgba);p->current->rgba=NULL;p->display_phase=4;
 }
 if(p->display_phase==4){ssx3_frame_clock_outcome t=ssx3_host_frame_clock_acknowledge(p->display_clock,&p->display_receipt);if(t.code)return leave(p,clock_error(p,t,SSX3_FRAME_PRESENT_ACK));p->display_phase=0;}
 return leave(p,SSX3_FRAME_PRESENT_OK);
}

enum ssx3_frame_present_code ssx3_host_frame_present_display_pump(ssx3_host_frame_present *p){return display_pump(p,0);}
enum ssx3_frame_present_code ssx3_host_frame_present_display_drain(ssx3_host_frame_present *p){return display_pump(p,1);}

enum ssx3_frame_present_code ssx3_host_frame_present_display_stop(ssx3_host_frame_present *p){
 enum ssx3_frame_present_code c=enter(p);if(c)return c;

 if(!p->display_clock)return leave(p,SSX3_FRAME_PRESENT_OK);
 unsigned resolving=!p->gamma_stopped&&(p->gamma_pending||p->gamma_applied);
 enum ssx3_frame_present_code prior=p->error.code;struct ssx3_frame_present_error prior_error=p->error;
 c=retire_display(p,1);if(c)return leave(p,c);
 if(resolving){p->gamma_stopped=1;p->gamma_stop_code=p->gamma_applied?SSX3_FRAME_PRESENT_OK:
   (prior&&prior!=SSX3_FRAME_PRESENT_BUSY?prior:SSX3_FRAME_PRESENT_CLOSING);
  p->gamma_stop_error=prior_error;if(p->gamma_stop_code!=SSX3_FRAME_PRESENT_OK&&p->gamma_stop_error.code!=p->gamma_stop_code)p->gamma_stop_error.code=p->gamma_stop_code;}
 if(p->display_pipeline_cache){enum ssx3_vk_status v=ssx3_vk_runtime_pipeline_cache_close(&p->shared,&p->display_pipeline_cache);if(v)return leave(p,replay_error(p,v,SSX3_FRAME_PRESENT_RELEASE));}
 ssx3_frame_clock_outcome t=ssx3_host_frame_clock_destroy(&p->display_clock);return leave(p,t.code?clock_error(p,t,SSX3_FRAME_PRESENT_RELEASE):SSX3_FRAME_PRESENT_OK);
}

enum ssx3_frame_present_code ssx3_host_frame_present_display_command_owned(ssx3_host_frame_present *p,unsigned *out){
 enum ssx3_frame_present_code c=enter(p);if(c)return c;
if(!out||!destination(p,out,sizeof *out))return leave(p,SSX3_FRAME_PRESENT_ARGUMENT);
 *out=p->display_phase==1&&(p->shared.submission_in_use||p->shared.command_state!=SSX3_VK_IDLE);return leave(p,SSX3_FRAME_PRESENT_OK);
}
