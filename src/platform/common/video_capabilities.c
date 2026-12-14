#include "platform/common/video_capabilities.h"
#include "platform/common/video_preferences.h"
#include <SDL.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
void ssx3_host_video_capabilities_clear(struct ssx3_host_video_capabilities *owner)
{
 if(!owner)return;
 if(owner->displays)for(size_t i=0;i<owner->display_count;i++){
  free(owner->displays[i].name);free(owner->displays[i].modes);
 }
 free(owner->displays);memset(owner,0,sizeof *owner);
}
static struct ssx3_host_video_rect rect(const SDL_Rect *value)
{return (struct ssx3_host_video_rect){value->x,value->y,value->w,value->h};}
static struct ssx3_host_video_mode mode(const SDL_DisplayMode *value)
{return (struct ssx3_host_video_mode){value->format,value->w,value->h,value->refresh_rate};}
int ssx3_host_video_capabilities_query(struct ssx3_host_video_capabilities *owner)
{
 if(!owner)return EINVAL;
 if(owner->displays||owner->display_count||owner->presentation_mask||owner->render_max_width||owner->render_max_height||owner->antialiasing_mask||owner->max_anisotropy||owner->max_mip_bias_quarters)return EBUSY;
 int count=SDL_GetNumVideoDisplays();if(count<0)return EIO;if(!count)return ENODEV;
 if((size_t)count>SIZE_MAX/sizeof(struct ssx3_host_video_display))return EOVERFLOW;
 struct ssx3_host_video_capabilities next={0};
 next.displays=calloc((size_t)count,sizeof *next.displays);if(!next.displays)return ENOMEM;
 next.display_count=(size_t)count;int error=0;
 for(int i=0;i<count;i++){
  struct ssx3_host_video_display *display=&next.displays[i];
  const char *name=SDL_GetDisplayName(i);if(!name){error=EIO;break;}
  size_t length=strlen(name);if(length==SIZE_MAX){error=EOVERFLOW;break;}
  display->name=malloc(length+1);if(!display->name){error=ENOMEM;break;}
  memcpy(display->name,name,length+1);
  SDL_Rect bounds,usable;SDL_DisplayMode desktop,current;
  if(SDL_GetDisplayBounds(i,&bounds)<0||SDL_GetDisplayUsableBounds(i,&usable)<0||
     SDL_GetDesktopDisplayMode(i,&desktop)<0||SDL_GetCurrentDisplayMode(i,&current)<0){error=EIO;break;}
  display->bounds=rect(&bounds);display->usable=rect(&usable);
  display->desktop=mode(&desktop);display->current=mode(&current);
  int modes=SDL_GetNumDisplayModes(i);if(modes<0){error=EIO;break;}
  if((size_t)modes>SIZE_MAX/sizeof *display->modes){error=EOVERFLOW;break;}
  if(modes){display->modes=calloc((size_t)modes,sizeof *display->modes);if(!display->modes){error=ENOMEM;break;}}
  display->mode_count=(size_t)modes;
  for(int j=0;j<modes;j++){
   SDL_DisplayMode value;if(SDL_GetDisplayMode(i,j,&value)<0){error=EIO;break;}
   display->modes[j]=mode(&value);
  }
  if(error)break;
 }
 if(error){ssx3_host_video_capabilities_clear(&next);return error;}
 *owner=next;return 0;
}
int ssx3_host_video_capabilities_windowed_extent(const struct ssx3_host_video_capabilities *owner,
 size_t display,uint32_t width,uint32_t height)
{
 if(!owner||!owner->displays||display>=owner->display_count||!width||!height)return EINVAL;
 const struct ssx3_host_video_rect *usable=&owner->displays[display].usable;
 if(usable->width<=0||usable->height<=0)return ENODATA;
 if(width>(uint32_t)usable->width||height>(uint32_t)usable->height)return ERANGE;
 return 0;
}
static uint64_t display_hash(const char *name)
{
 uint64_t hash=UINT64_C(14695981039346656037);
 for(const unsigned char *p=(const unsigned char *)name;*p;p++){hash^=*p;hash*=UINT64_C(1099511628211);}return hash;
}
int ssx3_host_video_capabilities_clone(struct ssx3_host_video_capabilities *out,const struct ssx3_host_video_capabilities *src)
{
 if(!out||!src||out==src)return EINVAL;if(out->displays||out->display_count||out->presentation_mask||out->render_max_width||out->render_max_height||out->antialiasing_mask||out->max_anisotropy||out->max_mip_bias_quarters)return EBUSY;
 if(src->display_count&&!src->displays)return EINVAL;
 if(src->display_count>SIZE_MAX/sizeof *src->displays)return EOVERFLOW;
 struct ssx3_host_video_capabilities next={0};next.presentation_mask=src->presentation_mask;next.render_max_width=src->render_max_width;next.render_max_height=src->render_max_height;next.antialiasing_mask=src->antialiasing_mask;next.max_anisotropy=src->max_anisotropy;next.max_mip_bias_quarters=src->max_mip_bias_quarters;if(!src->display_count){*out=next;return 0;}
 next.displays=calloc(src->display_count,sizeof *next.displays);if(!next.displays)return ENOMEM;next.display_count=src->display_count;
 int e=0;for(size_t i=0;i<src->display_count;i++){
  const struct ssx3_host_video_display *a=&src->displays[i];struct ssx3_host_video_display *b=&next.displays[i];
  if(!a->name||(a->mode_count&&!a->modes)){e=EINVAL;break;}
  size_t length=strlen(a->name);if(length==SIZE_MAX||a->mode_count>SIZE_MAX/sizeof *a->modes){e=EOVERFLOW;break;}
  b->name=malloc(length+1);if(!b->name){e=ENOMEM;break;}memcpy(b->name,a->name,length+1);
  b->bounds=a->bounds;b->usable=a->usable;b->desktop=a->desktop;b->current=a->current;b->mode_count=a->mode_count;
  if(a->mode_count){b->modes=malloc(a->mode_count*sizeof *a->modes);if(!b->modes){e=ENOMEM;break;}memcpy(b->modes,a->modes,a->mode_count*sizeof *a->modes);}
 }
 if(e){ssx3_host_video_capabilities_clear(&next);return e;}*out=next;return 0;
}
int ssx3_host_video_capabilities_bind_display(struct ssx3_host_video_preferences *p,const struct ssx3_host_video_capabilities *c,size_t index)
{
 if(!p||!c||!c->displays||index>=c->display_count)return EINVAL;if(index>UINT32_MAX)return EOVERFLOW;
 const struct ssx3_host_video_display *d=&c->displays[index];if(!d->name||!d->name[0]||d->bounds.width<=0||d->bounds.height<=0)return ENODATA;
 struct ssx3_host_video_display_hint h={0};h.name_hash=display_hash(d->name);if(!h.name_hash)return ERANGE;
 size_t n=strlen(d->name);if(n>=sizeof h.name)n=sizeof h.name-1;memcpy(h.name,d->name,n);
 h.x=d->bounds.x;h.y=d->bounds.y;h.width=(uint32_t)d->bounds.width;h.height=(uint32_t)d->bounds.height;h.ordinal=(uint32_t)index;p->display=h;return 0;
}
int ssx3_host_video_capabilities_resolve_display(const struct ssx3_host_video_capabilities *c,const struct ssx3_host_video_display_hint *h,size_t *out)
{
 if(!c||!h||!out||(c->display_count&&!c->displays)||!memchr(h->name,0,sizeof h->name))return EINVAL;
 if(!h->name_hash||!h->name[0])return ENOENT;
 size_t match=0,origin=0,full=0,match_index=0,origin_index=0,full_index=0;
 for(size_t i=0;i<c->display_count;i++){
  const struct ssx3_host_video_display *d=&c->displays[i];if(!d->name)return EINVAL;
  if(display_hash(d->name)!=h->name_hash||strncmp(d->name,h->name,sizeof h->name-1))continue;
  ++match;match_index=i;
  if(d->bounds.x==h->x&&d->bounds.y==h->y){++origin;origin_index=i;}
  if(d->bounds.x==h->x&&d->bounds.y==h->y&&d->bounds.width>0&&d->bounds.height>0&&
     (uint32_t)d->bounds.width==h->width&&(uint32_t)d->bounds.height==h->height){++full;full_index=i;}
 }
 if(full==1){*out=full_index;return 0;}if(full>1)return EEXIST;
 if(origin==1){*out=origin_index;return 0;}if(origin>1)return EEXIST;
 if(match==1){*out=match_index;return 0;}return match?EEXIST:ENOENT;
}
int ssx3_host_video_capabilities_validate_request(const struct ssx3_host_video_capabilities *c,struct ssx3_host_video_preferences *p)
{
 if(!c||!p)return EINVAL;struct ssx3_host_video_preferences next=*p;size_t index=0;
 int e=ssx3_host_video_capabilities_resolve_display(c,&next.display,&index);if(e)return e;
 const struct ssx3_host_video_display *d=&c->displays[index];
 if(next.mode==SSX3_HOST_VIDEO_BORDERLESS){if(d->desktop.width<=0||d->desktop.height<=0)return ENODATA;
  next.width=(uint32_t)d->desktop.width;next.height=(uint32_t)d->desktop.height;next.refresh=next.format=0;}
 else if(next.mode==SSX3_HOST_VIDEO_WINDOWED){next.window_width=next.width;next.window_height=next.height;next.refresh=next.format=0;}
 else if(next.mode==SSX3_HOST_VIDEO_FULLSCREEN){
  if(d->mode_count&&!d->modes)return EINVAL;size_t i=0;
  for(;i<d->mode_count;i++){const struct ssx3_host_video_mode *m=&d->modes[i];
   if(m->width>0&&m->height>0&&m->refresh>0&&(uint32_t)m->width==next.width&&(uint32_t)m->height==next.height&&(uint32_t)m->refresh==next.refresh&&m->format==next.format)break;}
  if(i==d->mode_count)return ENOTSUP;
 }else return EINVAL;
 e=ssx3_host_video_preferences_validate(&next);if(e)return e;
 uint32_t render_width,render_height;e=ssx3_host_video_render_extent(&next,&render_width,&render_height);if(e)return e;
 if(c->antialiasing_mask&&!(c->antialiasing_mask&(UINT32_C(1)<<(unsigned)next.quality.antialiasing)))return ENOTSUP;
 if((c->render_max_width&&render_width>c->render_max_width)||(c->render_max_height&&render_height>c->render_max_height))return ENOTSUP;
 if(next.quality.anisotropy>c->max_anisotropy||(uint32_t)(next.quality.mip_bias_quarters<0?-next.quality.mip_bias_quarters:next.quality.mip_bias_quarters)>c->max_mip_bias_quarters)return ENOTSUP;
 e=ssx3_host_video_capabilities_bind_display(&next,c,index);if(e)return e;*p=next;return 0;
}
