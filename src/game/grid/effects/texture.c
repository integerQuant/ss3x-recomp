#include "grid/effects/texture.h"
#include "platform/common/art.h"
#include <stdio.h>
#include <string.h>
static int sky_texture_slot(uint32_t id)
{
 static const unsigned first[]={281,420,508,630,766};
 for(unsigned i=0;i<sizeof first/sizeof first[0];++i)
  if(id-first[i]<9u)return 1;
 return 0;
}
/* 1A6A03/1A6A2D -> renderer+BC/1D2B10; the native decoder/Vulkan owner
 * implements image creation. The selector remains a game integer, never an
 * execution address. Only kind10 adds the backend's texture base. */
int ssx3_grid_texture_open(struct ssx3_grid_texture *o,struct ssx3_renderer *r,
 uint8_t kind,uint32_t selector,uint16_t texture_base,const void *bytes,size_t size)
{
 if(!o||!r||o->attempted||(kind!=9&&kind!=10)||!bytes)return 0;
 uint32_t id=(selector>>8)+(kind==10?(uint32_t)texture_base:0u);
 if(id>=1536)return 0;
 o->renderer=r;o->id=-1;o->attempted=1;
 char digest[65],slot[12];
 int remix=kind==9&&sky_texture_slot(id)&&ssx3_host_remix_digest(bytes,size,digest);
 if(remix)snprintf(slot,sizeof slot,"%u",id);
 if(!ssx3_renderer_texture_load_art(r,(int32_t)id,bytes,size,&o->id,&o->outcome,
    "remix/skies",slot,remix?digest:NULL,NULL))return 0;
 o->ready=1;return 1;
}
/* 1A6499/1A64BC -> renderer+C8/1D2820. Refusal preserves the exact slot
 * owner for retry; no resource counter is decremented a second time. */
int ssx3_grid_texture_close(struct ssx3_grid_texture *o)
{
 if(!o||!o->attempted||!o->renderer)return 0;
 if(o->id>=0&&!ssx3_renderer_texture_remove(o->renderer,(unsigned)o->id))return 0;
 memset(o,0,sizeof *o);return 1;
}
