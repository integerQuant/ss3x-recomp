#include "rendering/textures/texture_table.h"
#include "rendering/startup/graphics_owner.h"
#include <stdlib.h>
#include <string.h>

static uint32_t read_u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int update_failure(struct ssx3_renderer *r,struct ssx3_texture_load_outcome *out,
 enum ssx3_image_decode_result decode,enum ssx3_vk_status status)
{
 if(out)*out=(struct ssx3_texture_load_outcome){.decode=decode,.native_status=status};
 if(r)ssx3_renderer_native_fail(r);
 return 0;
}

/* 1D2FC0/1D30D0. The input format decides whether source bytes are
 * swizzled before copying; the existing texture format interprets the result.
 * This operation never substitutes the incoming image's format for it. */
int ssx3_renderer_texture_update_packed(struct ssx3_renderer *r,unsigned selector,
 const void *image,size_t bytes,struct ssx3_texture_load_outcome *outcome)
{
 if(!r || selector>=2048 || !r->textures.entry[selector] || !image || bytes<16)
  return update_failure(r,outcome,SSX3_IMAGE_DECODE_ARGUMENT,SSX3_VK_ARGUMENT);
 struct ssx3_game_texture *target=r->textures.entry[selector];
 if(target->source_mode!=SSX3_TEXTURE_SOURCE_OWNED || !target->image)
  return update_failure(r,outcome,SSX3_IMAGE_DECODE_FORMAT,SSX3_VK_PROFILE);
 unsigned bpp;int raw=0;
 switch(target->kind) {
 case SSX3_GAME_TEXTURE_RGBA8: bpp=4;raw=1;break;
 case SSX3_GAME_TEXTURE_RGB565: bpp=2;raw=1;break;
 case SSX3_GAME_TEXTURE_RGBA5551: bpp=2;raw=1;break;
 case SSX3_GAME_TEXTURE_RGBA4444: bpp=2;raw=1;break;
 case SSX3_GAME_TEXTURE_BC1: bpp=0;break;
 case SSX3_GAME_TEXTURE_BC2: bpp=1;break;
 case SSX3_GAME_TEXTURE_BC3: bpp=1;break;
 /* The original YUY2 owned allocation and update size are one byte per
  * pixel; its actual GPU-visible backing extent is not yet established. */
 case SSX3_GAME_TEXTURE_YUY2:
 default:return update_failure(r,outcome,SSX3_IMAGE_DECODE_FORMAT,SSX3_VK_PROFILE);
 }
 size_t width=target->width,height=target->height;
 if(!width || !height || width>SIZE_MAX/height)
  return update_failure(r,outcome,SSX3_IMAGE_DECODE_BOUNDS,SSX3_VK_LIMIT);
 size_t pixels=width*height;
 if(bpp && pixels>SIZE_MAX/bpp)
  return update_failure(r,outcome,SSX3_IMAGE_DECODE_BOUNDS,SSX3_VK_LIMIT);
 size_t copy_bytes=bpp?pixels*bpp:pixels/2;
 /* The source computes width*height*(two byte-width units) in signed
  * 32-bit arithmetic before dividing; admit only its non-overflow range. */
 if((bpp && copy_bytes>(size_t)INT32_MAX/2u) || (!bpp && pixels>(size_t)INT32_MAX))
  return update_failure(r,outcome,SSX3_IMAGE_DECODE_BOUNDS,SSX3_VK_LIMIT);
 size_t level_bytes=copy_bytes;
 const unsigned char *input=image;
 uint32_t flags=read_u32(input+12);
 size_t source_offset=16;
 if(flags&0x1000u) {
  if(bytes<20)return update_failure(r,outcome,SSX3_IMAGE_DECODE_BOUNDS,SSX3_VK_ARGUMENT);
  source_offset=read_u32(input+16);
 }
 unsigned source_code=input[0];
 int linear=(source_code==0x6d || source_code==0x78 || source_code==0x7d || source_code==0x7e) &&
  !(flags&0x2000u);
 /* 24C8F5 receives a zero byte width for BC1 in this combination;
  * that helper's zero-width behavior is not yet qualified. */
 if(linear && !bpp)return update_failure(r,outcome,SSX3_IMAGE_DECODE_FORMAT,SSX3_VK_PROFILE);
 size_t pitch=0,source_need=copy_bytes;
 if(linear) {
  /* 234130 reports width*4 for BC2/BC3 and width*byte-width for
   * uncompressed formats. 24C8F5 instead copies contiguously when width
   * is at most two or height is one. */
  size_t row=width*bpp;
  size_t pitch_unit=(width>2 && height>1 &&
   (target->kind==SSX3_GAME_TEXTURE_BC2 || target->kind==SSX3_GAME_TEXTURE_BC3))?4u:bpp;
  if(width>SIZE_MAX/pitch_unit)return update_failure(r,outcome,SSX3_IMAGE_DECODE_BOUNDS,SSX3_VK_LIMIT);
  pitch=width*pitch_unit;
  if(height>1 && pitch>(SIZE_MAX-row)/(height-1))
   return update_failure(r,outcome,SSX3_IMAGE_DECODE_BOUNDS,SSX3_VK_LIMIT);
  source_need=(height-1)*pitch+row;
 }
 if(source_offset>bytes || source_need>bytes-source_offset)
  return update_failure(r,outcome,SSX3_IMAGE_DECODE_BOUNDS,SSX3_VK_ARGUMENT);
 unsigned char *temporary=malloc(level_bytes?level_bytes:1);
 if(!temporary)return update_failure(r,outcome,SSX3_IMAGE_DECODE_ALLOCATION,SSX3_VK_NOMEM);
 const unsigned char *source=input+source_offset;
 if(linear) {
  /* Dimensions were admitted as powers of two by the texture owner.
   * Deposit each axis into a compact Morton index once, then copy texels. */
  unsigned xb=0,yb=0;for(size_t v=width;v>1;v>>=1)++xb;
  for(size_t v=height;v>1;v>>=1)++yb;
  size_t xmask=0,ymask=0;unsigned bit=0;
  for(unsigned i=0;i<xb || i<yb;++i) {
   if(i<xb)xmask|=(size_t)1<<bit++;
   if(i<yb)ymask|=(size_t)1<<bit++;
  }
  size_t yo=0;
  for(size_t y=0;y<height;++y) {
   size_t xo=0;
   for(size_t x=0;x<width;++x) {
    memcpy(temporary+(yo|xo)*bpp,source+y*pitch+x*bpp,bpp);
    xo=(xo-xmask)&xmask;
   }
   yo=(yo-ymask)&ymask;
  }
 } else memcpy(temporary,source,copy_bytes);
 struct ssx3_vk_image_level decoded={0};
 enum ssx3_image_decode_result result=ssx3_native_texture_decode_level(target->kind,
  (uint32_t)width,(uint32_t)height,temporary,level_bytes,raw,&decoded);
 if(result!=SSX3_IMAGE_DECODED) {free(temporary);return update_failure(r,outcome,result,SSX3_VK_PIXELS);}
 /* A real packed producer can restore sampling after a generic RGBA
  * update invalidated it. Preserve existing mip bytes when owned; otherwise
  * admit exactly the incoming base level, never invent missing levels. */
 size_t sample_bytes=target->sample.pixels?target->sample.size:0;
 if(sample_bytes<level_bytes)sample_bytes=level_bytes;
 unsigned char *sample=malloc(sample_bytes);
 if(!sample){free(temporary);free((void *)decoded.rgba);
  return update_failure(r,outcome,SSX3_IMAGE_DECODE_ALLOCATION,SSX3_VK_NOMEM);}
 if(target->sample.pixels)memcpy(sample,target->sample.pixels,target->sample.size);
 memcpy(sample,temporary,level_bytes);
 if(decoded.blocks)decoded.blocks=sample;
 free(temporary);
 free((void *)target->sample.pixels);
 target->sample=(struct ssx3_player_texture_sample_data){sample,sample_bytes,
  target->width,target->height,target->kind};
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_UPDATE_LEVEL,
  .texture_slot=&target->image,.upload_levels=&decoded,.level=0,.status=SSX3_VK_NOT_READY};
 ssx3_native_graphics_outcome service=ssx3_startup_native_graphics_image_call(r->graphics->producer,&q);
 if(outcome)*outcome=(struct ssx3_texture_load_outcome){.decode=SSX3_IMAGE_DECODED,
  .native_status=q.status,.service=service,.native_error=q.native_error};
 free((void *)decoded.rgba);
 if(service.code==SSX3_NATIVE_GRAPHICS_OK && q.status==SSX3_VK_OK)return 1;
 if(!r->graphics->failed){r->graphics->failed=1;r->graphics->first_failure=service;r->graphics->first_image_failure=q.native_error;}
 ssx3_renderer_native_fail(r);return 0;
}
