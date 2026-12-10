#include "host_video_capabilities.h"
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
 if(owner->displays||owner->display_count)return EBUSY;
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
