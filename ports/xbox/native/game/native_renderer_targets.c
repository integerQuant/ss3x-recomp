#include "native_renderer_targets.h"
#include "native_graphics_owner.h"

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
