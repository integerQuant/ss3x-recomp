#include "rendering/buffers/targets.h"
#include "rendering/startup/graphics_owner.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/scene/camera.h"
#include <errno.h>
#include <string.h>

static int target_call(struct ssx3_renderer *r,struct ssx3_native_image_call *q)
{
 struct ssx3_graphics *g=r->graphics;
 ssx3_native_graphics_outcome o=ssx3_startup_native_graphics_image_call(g->producer,q);
 if(o.code==SSX3_NATIVE_GRAPHICS_OK&&q->status==SSX3_VK_OK)return 1;
 if(!g->failed){g->failed=1;g->first_failure=o;g->first_image_failure=q->native_error;}
 ssx3_renderer_native_fail(r);return 0;
}
static int adopt(struct ssx3_renderer *r,struct ssx3_native_texture **slot,unsigned role)
{
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_ADOPT_DEFAULT,.texture_slot=slot,
  .default_plane=role,.status=SSX3_VK_NOT_READY};
 return target_call(r,&q);
}
static int release_image(struct ssx3_renderer *r,struct ssx3_native_texture **slot)
{
 if(!*slot)return 1;
 if(!ssx3_graphics_evict_cached_texture(r->graphics,*slot))return 0;
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_RELEASE,.texture_slot=slot,.status=SSX3_VK_NOT_READY};
 return target_call(r,&q);
}
int ssx3_renderer_default_targets_open(struct ssx3_renderer *r)
{
 struct ssx3_renderer_owner *owner=r->owner;
 if(r->capture_source||owner->default_back_image||owner->default_depth_image||
  r->default_color_target||r->default_depth_target)return 0;
 /* Source1C5DA0 captures front, back and depth in that order. Native surface
  * references preserve each actual parent across reset/failure/cleanup. */
 if(!adopt(r,&r->capture_source,1))return 0;
 if(!adopt(r,&owner->default_back_image,0))return 0;
 if(!ssx3_texture_level_surface(r->graphics,owner->default_back_image,0,&r->default_color_target))return 0;
 if(!adopt(r,&owner->default_depth_image,2))return 0;
 return ssx3_texture_level_surface(r->graphics,owner->default_depth_image,0,&r->default_depth_target);
}
int ssx3_renderer_default_targets_close(struct ssx3_renderer *r)
{
 struct ssx3_renderer_owner *owner=r->owner;
 if(!ssx3_graphics_retry_cleanup(r->graphics))return 0;
 if(r->default_color_target&&!ssx3_surface_release(r->graphics,&r->default_color_target))return 0;
 if(r->default_depth_target&&!ssx3_surface_release(r->graphics,&r->default_depth_target))return 0;
 if(!release_image(r,&owner->default_back_image))return 0;
 if(!release_image(r,&owner->default_depth_image))return 0;
 return release_image(r,&r->capture_source);
}
static int live_call(struct ssx3_graphics *g,struct ssx3_native_image_call *q)
{
 q->status=SSX3_VK_NOT_READY;ssx3_native_graphics_outcome o=ssx3_startup_native_graphics_image_call(g->producer,q);
 if(o.code)return o.native_error?o.native_error:o.code==SSX3_NATIVE_GRAPHICS_BUSY||o.code==SSX3_NATIVE_GRAPHICS_TIMEOUT?EBUSY:EIO;
 if(q->status==SSX3_VK_OK)return 0;
 if(q->status==SSX3_VK_BUSY||q->status==SSX3_VK_TIMEOUT||q->status==SSX3_VK_NOT_READY)return EBUSY;
 return q->status==SSX3_VK_MEMORY?ENOMEM:EIO;
}
static int live_surface_release(struct ssx3_graphics *g,struct ssx3_native_surface **slot)
{if(!*slot)return 0;struct ssx3_native_image_call q={.operation=SSX3_IMAGE_SURFACE_RELEASE,.surface_slot=slot};return live_call(g,&q);}
static int live_image_release(struct ssx3_graphics *g,struct ssx3_native_texture **slot)
{if(!*slot)return 0;int e=ssx3_graphics_forget_target_texture(g,*slot);if(e)return e;struct ssx3_native_image_call q={.operation=SSX3_IMAGE_RELEASE,.texture_slot=slot};return live_call(g,&q);}
static int live_aa_dispose(struct ssx3_graphics *g)
{
 if(g->aa_active)return EBUSY;
 if(g->aa_cached){struct ssx3_native_image_call q={.operation=SSX3_IMAGE_AA_CLOSE,.aa_active=g->aa_active,.aa_cached=g->aa_cached};int e=live_call(g,&q);g->aa_active=q.aa_active;g->aa_cached=q.aa_cached;if(e)return e;if(g->aa_active||g->aa_cached)return EBUSY;}
 return 0;
}
static int live_detach(struct ssx3_renderer *r)
{
 struct ssx3_graphics *g=r->graphics;struct ssx3_renderer_owner *owner=r->owner;int e;
 if(g->saved_color||g->saved_depth)return EBUSY;
 if((g->shadow_count||g->packet_active)&&!ssx3_graphics_flush(g))return EBUSY;
 if(g->packet_clear.aspects||g->packet_count||g->packet_active||g->packet_flushing||g->draw_active||g->readback_surface||g->copy_destination||g->pending_color||g->pending_depth||g->retired_color||g->retired_depth||g->pending_texture||g->retired_texture||g->draw_texture_hold[0]||g->draw_texture_hold[1]||g->draw_texture_hold[2])return EBUSY;
 if(g->aa_active||g->aa_cached){struct ssx3_native_image_call q={.operation=SSX3_IMAGE_AA_CLOSE,.aa_active=g->aa_active,.aa_cached=g->aa_cached};e=live_call(g,&q);g->aa_active=q.aa_active;g->aa_cached=q.aa_cached;if(e)return e;if(g->aa_active||g->aa_cached)return EBUSY;}
 if((g->color_target&&g->color_target!=r->default_color_target)||(g->depth_target&&g->depth_target!=r->default_depth_target))return EBUSY;
 if(g->clear_active){struct ssx3_native_image_call q={.operation=SSX3_IMAGE_CLEAR_CLOSE,.clear_work=&g->clear_work,.clear_active=g->clear_active};e=live_call(g,&q);g->clear_active=q.clear_active;if(e)return e;}
 if(g->draw_color_hold||g->draw_depth_hold)return EBUSY;
 if(g->frame_candidate){struct ssx3_native_image_call q={.operation=SSX3_IMAGE_FRAME_ABORT,.frame_slot=&g->frame_candidate};e=live_call(g,&q);if(e)return e;}
 if((e=live_surface_release(g,&g->live_front_check))||(e=live_surface_release(g,&g->color_target))||(e=live_surface_release(g,&g->depth_target))||
    (e=live_surface_release(g,&r->default_color_target))||(e=live_surface_release(g,&r->default_depth_target)))return e;
 if((e=live_image_release(g,&owner->default_back_image))||(e=live_image_release(g,&owner->default_depth_image))||(e=live_image_release(g,&r->capture_source)))return e;
 g->shadow_target=g->target_batch_clear=g->target_width=g->target_height=g->target_samples=g->default_width=g->default_height=g->default_scale=0;g->live_attach_stage=0;return 0;
}
static int live_adopt(struct ssx3_graphics *g,struct ssx3_native_texture **slot,unsigned plane)
{if(*slot)return 0;struct ssx3_native_image_call q={.operation=SSX3_IMAGE_ADOPT_DEFAULT,.texture_slot=slot,.default_plane=plane};return live_call(g,&q);}
static int live_level(struct ssx3_graphics *g,struct ssx3_native_texture **texture,struct ssx3_native_surface **surface)
{if(*surface)return 0;struct ssx3_native_image_call q={.operation=SSX3_IMAGE_LEVEL,.texture_slot=texture,.surface_slot=surface,.level=0};return live_call(g,&q);}
static int live_retain(struct ssx3_graphics *g,struct ssx3_native_surface **slot,struct ssx3_native_surface *source)
{
 if(*slot)return 0;*slot=source;struct ssx3_native_image_call q={.operation=SSX3_IMAGE_SURFACE_RETAIN,.surface_slot=slot};int e=live_call(g,&q);
 if(e&&q.status!=SSX3_VK_OK)*slot=NULL;return e;
}
static int live_attach(struct ssx3_renderer *r,uint32_t width,uint32_t height)
{
 struct ssx3_graphics *g=r->graphics;struct ssx3_renderer_owner *owner=r->owner;int e;
 if(!width||!height||g->saved_color||g->saved_depth||g->shadow_count||g->packet_clear.aspects||g->packet_count||g->packet_active||g->draw_active)return EINVAL;
 if(!g->live_attach_stage){
 if((e=live_adopt(g,&r->capture_source,1))||(e=live_adopt(g,&owner->default_back_image,0))||
    (e=live_level(g,&owner->default_back_image,&r->default_color_target))||
    (e=live_adopt(g,&owner->default_depth_image,2))||(e=live_level(g,&owner->default_depth_image,&r->default_depth_target)))return e;
 if((e=live_level(g,&r->capture_source,&g->live_front_check)))return e;
 struct ssx3_native_image_call front={.operation=SSX3_IMAGE_SURFACE_INFO,.surface_slot=&g->live_front_check};
 e=live_call(g,&front);if(e)return e;if(front.width!=width||front.height!=height)return ERANGE;
 struct ssx3_native_image_call info={.operation=SSX3_IMAGE_SURFACE_INFO,.surface_slot=&r->default_color_target};
 e=live_call(g,&info);if(e)return e;if(info.width!=width||info.height!=height||info.samples!=front.samples)return ERANGE;
 info=(struct ssx3_native_image_call){.operation=SSX3_IMAGE_SURFACE_INFO,.surface_slot=&r->default_depth_target};
 e=live_call(g,&info);if(e)return e;if(info.width!=width||info.height!=height||info.samples!=front.samples)return ERANGE;
 if((e=live_retain(g,&g->color_target,r->default_color_target))||(e=live_retain(g,&g->depth_target,r->default_depth_target)))return e;
 g->target_width=g->default_width=width;g->target_height=g->default_height=height;g->target_samples=front.samples;g->default_scale=width==1280&&height==960?2:1;
  int32_t viewport[4]={0,0,640,480};memcpy(g->viewport,viewport,sizeof viewport);g->min_depth=0.0f;g->max_depth=1.0f;
  uint32_t red=ssx3_native_original_color_component(r->clear_color_rgb[0]),green=ssx3_native_original_color_component(r->clear_color_rgb[1])&255u,blue=ssx3_native_original_color_component(r->clear_color_rgb[2])&255u;
  uint32_t packed=((((red<<8)|green)<<8)|blue)&0xffffffu;packed|=r->globals->clear_alpha<<24;
  struct ssx3_native_image_call q={.operation=SSX3_IMAGE_CLEAR_BEGIN,.color_surface=g->color_target,.depth_surface=g->depth_target,.clear_work=&g->clear_work};
  q.clear.aspects=SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL|SSX3_CLEAR_COLOR;q.clear.rgba[0]=(uint8_t)(packed>>16);q.clear.rgba[1]=(uint8_t)(packed>>8);q.clear.rgba[2]=(uint8_t)packed;q.clear.rgba[3]=(uint8_t)(packed>>24);q.clear.depth=1.0f;
  e=live_call(g,&q);g->clear_active=q.clear_active;if(g->clear_active)g->live_attach_stage=1;if(e)return e;if(!g->clear_active)return EIO;
 }
 if(g->live_attach_stage==1){struct ssx3_native_image_call q={.operation=SSX3_IMAGE_CLEAR_FINISH,.clear_work=&g->clear_work,.clear_active=g->clear_active};e=live_call(g,&q);g->clear_active=q.clear_active;if(e)return e;if(!q.clear_complete)return EBUSY;g->live_attach_stage=2;}
 if(g->live_attach_stage==2){struct ssx3_native_image_call q={.operation=SSX3_IMAGE_CLEAR_CLOSE,.clear_work=&g->clear_work,.clear_active=g->clear_active};e=live_call(g,&q);g->clear_active=q.clear_active;if(e)return e;if(g->clear_active)return EBUSY;g->live_attach_stage=3;}
 if(g->live_attach_stage==3){struct ssx3_native_image_call q={.operation=SSX3_IMAGE_CLEAR_BEGIN,.color_surface=g->live_front_check,.clear_work=&g->clear_work};
  q.clear.aspects=SSX3_CLEAR_COLOR;q.clear.rgba[3]=255;q.clear.depth=1.0f;
  e=live_call(g,&q);g->clear_active=q.clear_active;if(g->clear_active)g->live_attach_stage=4;if(e)return e;if(!g->clear_active)return EIO;}
 if(g->live_attach_stage==4){struct ssx3_native_image_call q={.operation=SSX3_IMAGE_CLEAR_FINISH,.clear_work=&g->clear_work,.clear_active=g->clear_active};e=live_call(g,&q);g->clear_active=q.clear_active;if(e)return e;if(!q.clear_complete)return EBUSY;g->live_attach_stage=5;}
 if(g->live_attach_stage==5){struct ssx3_native_image_call q={.operation=SSX3_IMAGE_CLEAR_CLOSE,.clear_work=&g->clear_work,.clear_active=g->clear_active};e=live_call(g,&q);g->clear_active=q.clear_active;if(e)return e;if(g->clear_active)return EBUSY;g->live_attach_stage=6;}
 if((e=live_surface_release(g,&g->live_front_check)))return e;
 if(!ssx3_renderer_refresh_default_perspectives(r))return EIO;
 return 0;
}
int ssx3_renderer_live_targets(void *context,unsigned action,uint32_t width,uint32_t height)
{
 struct ssx3_renderer *r=context;if(!r||!r->owner||!r->graphics)return EINVAL;if(r->graphics->failed||r->native_error)return EIO;
 if(action==SSX3_NATIVE_TARGETS_DETACH)return live_detach(r);
 if(action==SSX3_NATIVE_TARGETS_ATTACH)return live_attach(r,width,height);
 if(action==SSX3_NATIVE_TARGETS_DISPOSE_AA)return live_aa_dispose(r->graphics);
 return EINVAL;
}
