#include "native_grid_texture.h"
#include <string.h>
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
 if(!ssx3_renderer_texture_load_packed(r,(int32_t)id,SSX3_TEXTURE_SOURCE_OWNED,
    bytes,size,&o->id,&o->outcome))return 0;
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
