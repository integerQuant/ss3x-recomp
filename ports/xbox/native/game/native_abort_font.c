#include "native_abort_font.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
static uint16_t u16(const uint8_t *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int8_t s8(uint8_t b){int8_t v;memcpy(&v,&b,1);return v;}
static int within(size_t n,size_t off,size_t len){return off<=n&&len<=n-off;}
void ssx3_native_abort_font_close(struct ssx3_native_abort_font *f)
{if(f){free(f->glyphs);free(f->atlas_rgba);memset(f,0,sizeof *f);}}
enum ssx3_abort_font_result ssx3_native_abort_font_load(struct ssx3_native_abort_font *out,const void *data,size_t n)
{
 if(!out||!data||out->glyphs||out->atlas_rgba)return SSX3_ABORT_FONT_ARGUMENT;
 const uint8_t *p=data;if(!within(n,0,32))return SSX3_ABORT_FONT_BOUNDS;
 unsigned count=u16(p+10);if(!count||count>INT16_MAX)return SSX3_ABORT_FONT_FORMAT;
 size_t go=u32(p+20),io=u32(p+28);if(!within(n,go,(size_t)count*12)||!within(n,io,16))return SSX3_ABORT_FONT_BOUNDS;
 const uint8_t *im=p+io;unsigned w=u16(im+4),h=u16(im+6);
 if(!w||w>INT16_MAX||!h||h>INT16_MAX)return SSX3_ABORT_FONT_FORMAT;
 size_t pixels=io+16;if(u32(im+12)&0x1000u){if(!within(n,io,20))return SSX3_ABORT_FONT_BOUNDS;size_t rel=u32(im+16);if(rel>n-io)return SSX3_ABORT_FONT_BOUNDS;pixels=io+rel;}
 size_t row=w/2;if(!within(n,pixels,row*h))return SSX3_ABORT_FONT_BOUNDS;
 unsigned size=2;while(size<=h)size*=2;if(size<w)size=w;
 if((size_t)size>SIZE_MAX/size/4)return SSX3_ABORT_FONT_BOUNDS;
 struct ssx3_native_abort_font f={0};f.glyphs=calloc(count,sizeof *f.glyphs);if(!f.glyphs)return SSX3_ABORT_FONT_NOMEM;
 f.atlas_rgba=calloc((size_t)size*size,4);if(!f.atlas_rgba){free(f.glyphs);return SSX3_ABORT_FONT_NOMEM;}
 f.count=count;f.atlas_size=size;f.origin_x=s8(p[16]);f.origin_y=s8(p[17]);
 for(unsigned i=0;i<count;i++){
  const uint8_t *g=p+go+(size_t)i*12;struct ssx3_native_glyph *d=&f.glyphs[i];
  d->codepoint=u16(g);d->width=g[2];d->height=g[3];d->u=u16(g+4);d->v=u16(g+6);
  d->advance=s8(g[8]);d->offset_x=s8(g[9]);d->offset_y=s8(g[10]);
  if(!i)f.first=f.last=d->codepoint;else if(d->codepoint==f.last+1)++f.last;
  int bottom=(int)d->height+d->offset_y;if(bottom>f.line_height)f.line_height=bottom;
 }
 /* E9E06 uses the high nibble first; this differs from the menu font. */
 const uint8_t *src=p+pixels;size_t position=0;for(unsigned y=0;y<h;y++){
  uint8_t *dst=f.atlas_rgba+position*4;
  for(unsigned x=0;x<w/2;x++){unsigned b=*src++;dst[0]=dst[1]=dst[2]=255;dst[3]=(uint8_t)((b>>4)*17);dst+=4;dst[0]=dst[1]=dst[2]=255;dst[3]=(uint8_t)((b&15)*17);dst+=4;}
  position+=(size_t)(w/2)*2+(size-w);
 }
 *out=f;return SSX3_ABORT_FONT_OK;
}
/* Decode the original named asset from an admitted, retained executable file
 * span. Section addresses are serialized offsets only and never escape this
 * load boundary. The caller owns the file span for this synchronous call. */
enum ssx3_abort_font_result ssx3_native_abort_font_load_executable(
 struct ssx3_native_abort_font *out,const void *data,size_t n)
{
 if(!out||!data)return SSX3_ABORT_FONT_ARGUMENT;
 const uint8_t *p=data;if(!within(n,0,0x124))return SSX3_ABORT_FONT_BOUNDS;
 if(memcmp(p,"XBEH",4))return SSX3_ABORT_FONT_FORMAT;
 uint32_t base=u32(p+0x104),headers=u32(p+0x108),count=u32(p+0x11c),table=u32(p+0x120);
 if(!count||count>64||headers>n||table<base)return SSX3_ABORT_FONT_FORMAT;
 size_t offset=(size_t)(table-base);if(!within(headers,offset,(size_t)count*56))return SSX3_ABORT_FONT_BOUNDS;
 for(uint32_t i=0;i<count;i++){
  const uint8_t *s=p+offset+(size_t)i*56;uint32_t name=u32(s+20);
  if(name<base) return SSX3_ABORT_FONT_FORMAT;
  size_t no=(size_t)(name-base);if(!within(headers,no,9))return SSX3_ABORT_FONT_BOUNDS;
  if(memcmp(p+no,"ABRTFONT",9))continue;
  size_t raw=u32(s+12),bytes=u32(s+16);if(!within(n,raw,bytes))return SSX3_ABORT_FONT_BOUNDS;
  return ssx3_native_abort_font_load(out,p+raw,bytes);
 }
 return SSX3_ABORT_FONT_FORMAT;
}
