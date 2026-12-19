#include "rendering/textures/texture_decode.h"
#include "runtime/render/texture.h"
#include "scene/assets/refpack.h"
#include <stdlib.h>
#include <string.h>

static uint32_t le32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t le16(const unsigned char *p)
{return (uint16_t)((unsigned)p[0]|(unsigned)p[1]<<8);}
static int power_of_two(unsigned x){return x&&!(x&(x-1));}
void ssx3_native_decoded_image_close(struct ssx3_decoded_image *image)
{
 if(!image)return;
 for(unsigned i=0;i<14;i++)free((void*)image->levels[i].rgba);
 free(image->sample_pixels);
 memset(image,0,sizeof *image);
}
/* 1D2FC0's native Morton materialization for an authored linear level. */
static void sample_swizzle(unsigned char *out,const unsigned char *in,unsigned w,unsigned h,unsigned bpp)
{
 if(w<=2||h==1){memcpy(out,in,(size_t)w*h*bpp);return;}
 unsigned xb=0,yb=0;for(unsigned x=w;x>1;x>>=1)++xb;for(unsigned y=h;y>1;y>>=1)++yb;
 size_t xm=0,ym=0;unsigned bit=0;
 for(unsigned i=0;i<xb || i<yb;i++){if(i<xb)xm|=(size_t)1<<bit++;if(i<yb)ym|=(size_t)1<<bit++;}
 size_t yo=0;
 for(unsigned y=0;y<h;y++){size_t xo=0;for(unsigned x=0;x<w;x++){
  memcpy(out+(yo|xo)*bpp,in+((size_t)y*w+x)*bpp,bpp);xo=(xo-xm)&xm;}
  yo=(yo-ym)&ym;}
}
/* 1D2B10's image-code mapping, followed by 1D2C30's meaningful formats.
 * Linear image inputs that the original swizzles are decoded directly; already
 * swizzled image inputs are linearized once at this load boundary. */
enum ssx3_image_decode_result ssx3_native_texture_decode(struct ssx3_decoded_image *out,
 const void *data,size_t bytes)
{
 if(!out||!data||out->level_count)return SSX3_IMAGE_DECODE_ARGUMENT;
 if(bytes<16)return SSX3_IMAGE_DECODE_BOUNDS;
 /* 17D230 copies the original 16-byte header, expands the RefPack stream
  * beginning at +16, and clears the format byte's compression bit before
  * passing the resulting image to 1D2B10.  Keep the expanded image private
  * until the ordinary native decoder has admitted all of its levels. */
 if(((const unsigned char *)data)[0]&0x80u){
  const unsigned char *src=data;size_t expanded=0,written=0;
  if(ssx3_scene_refpack_allocation(src+16,bytes-16,&expanded)!=SSX3_SCENE_EXPAND_OK ||
     expanded>SIZE_MAX-16)return SSX3_IMAGE_DECODE_FORMAT;
  unsigned char *image=malloc(expanded+16);
  if(!image)return SSX3_IMAGE_DECODE_ALLOCATION;
  memcpy(image,src,16);image[0]&=0x7fu;
  enum ssx3_image_decode_result result=SSX3_IMAGE_DECODE_FORMAT;
  if(ssx3_scene_refpack_decode(src+16,bytes-16,image+16,expanded,&written)==SSX3_SCENE_EXPAND_OK &&
     written==expanded)
   result=ssx3_native_texture_decode(out,image,expanded+16);
  free(image);return result;
 }
 const unsigned char *header=data;uint32_t flags=le32(header+12);
 unsigned width=le16(header+4),height=le16(header+6),count=(flags>>28)+1;
 if(!width||!height||width>INT16_MAX||height>INT16_MAX||count>14)return SSX3_IMAGE_DECODE_FORMAT;
 enum {ARGB8,RGB565,ARGB1555,ARGB4444,DXT1,DXT3,DXT5,YUY2} format=ARGB1555;
 unsigned raw_code=header[0]==0x6d||header[0]==0x78||header[0]==0x7d||header[0]==0x7e;
 switch(header[0]){
 case 0x60:format=DXT1;break;case 0x61:format=DXT3;break;case 0x62:format=DXT5;break;
 /* The original byte-index table selects 68->19, 6D->3/7, 78->1/5,
  * 7D->0/4, 7E->2/6 before 1D2C30 maps those to SDK pixel formats. */
 case 0x68:format=YUY2;break;case 0x6d:format=ARGB4444;break;
 case 0x78:format=RGB565;break;case 0x7d:format=ARGB8;break;case 0x7e:format=ARGB1555;break;
 }
 if(format==YUY2&&((width&1)||count!=1))return SSX3_IMAGE_DECODE_FORMAT;
 if(format!=YUY2&&(!power_of_two(width)||!power_of_two(height)))return SSX3_IMAGE_DECODE_FORMAT;
 unsigned last_w=width,last_h=height;
 for(unsigned i=1;i<count;i++){last_w>>=1;last_h>>=1;if(!last_w||!last_h)return SSX3_IMAGE_DECODE_FORMAT;}
 size_t offset=16;
 if(flags&0x1000u){if(bytes<20)return SSX3_IMAGE_DECODE_BOUNDS;offset=le32(header+16);}
 if(offset>bytes)return SSX3_IMAGE_DECODE_BOUNDS;
 /* Admit the complete connected input before allocating or decoding any level. */
 size_t source_sizes[14],source_offsets[14];unsigned w=width,h=height;
 for(unsigned i=0;i<count;i++){
  size_t source_bytes;
  if(format>=DXT1&&format<=DXT5)source_bytes=(size_t)((w+3)/4)*((h+3)/4)*(format==DXT1?8:16);
  else source_bytes=(size_t)w*h*(format==ARGB8?4:2);
  if(source_bytes>bytes-offset)return SSX3_IMAGE_DECODE_BOUNDS;
  source_offsets[i]=offset;source_sizes[i]=source_bytes;offset+=source_bytes;w>>=1;h>>=1;
 }
 static const enum ssx3_game_texture_kind kinds[]={
  SSX3_GAME_TEXTURE_RGBA8,SSX3_GAME_TEXTURE_RGB565,SSX3_GAME_TEXTURE_RGBA5551,
  SSX3_GAME_TEXTURE_RGBA4444,SSX3_GAME_TEXTURE_BC1,SSX3_GAME_TEXTURE_BC2,
  SSX3_GAME_TEXTURE_BC3,SSX3_GAME_TEXTURE_YUY2};
 struct ssx3_decoded_image image={.width=width,.height=height,.level_count=count,.kind=kinds[format]};
 enum ssx3_image_decode_result result=SSX3_IMAGE_DECODE_FORMAT;
 w=width;h=height;
 for(unsigned i=0;i<count;i++) {
  result=ssx3_native_texture_decode_level(image.kind,w,h,header+source_offsets[i],
    source_sizes[i],raw_code && (flags&0x2000u),&image.levels[i]);
  if(result!=SSX3_IMAGE_DECODED)goto failed;
  w>>=1;h>>=1;
 }
 image.sample_bytes=offset-source_offsets[0];
 image.sample_pixels=malloc(image.sample_bytes?image.sample_bytes:1);
 if(!image.sample_pixels){result=SSX3_IMAGE_DECODE_ALLOCATION;goto failed;}
 w=width;h=height;
 for(unsigned i=0;i<count;i++){
  unsigned char *dst=image.sample_pixels+(source_offsets[i]-source_offsets[0]);
  const unsigned char *src=header+source_offsets[i];
  if(raw_code && !(flags&0x2000u))
   sample_swizzle(dst,src,w,h,format==ARGB8?4u:2u);
  else memcpy(dst,src,source_sizes[i]);
  if(image.levels[i].blocks)image.levels[i].blocks=dst;
  w>>=1;h>>=1;
 }
 *out=image;return SSX3_IMAGE_DECODED;
failed:
 ssx3_native_decoded_image_close(&image);return result;
}

/* Native level materialization shared by the real texture-update boundary.
 * This consumes semantic format/geometry directly; it creates no packed
 * image header or compatibility resource. */
enum ssx3_image_decode_result ssx3_native_texture_decode_level(enum ssx3_game_texture_kind kind,
 uint32_t width,uint32_t height,const void *data,size_t bytes,int swizzled,struct ssx3_vk_image_level *out)
{
 if(!out || !data || !width || !height || (size_t)width>SIZE_MAX/height/4u)
  return SSX3_IMAGE_DECODE_ARGUMENT;
 size_t pixels=(size_t)width*height,size=pixels*4u;
 VkFormat format=kind==SSX3_GAME_TEXTURE_BC1?VK_FORMAT_BC1_RGBA_UNORM_BLOCK:
  kind==SSX3_GAME_TEXTURE_BC2?VK_FORMAT_BC2_UNORM_BLOCK:kind==SSX3_GAME_TEXTURE_BC3?VK_FORMAT_BC3_UNORM_BLOCK:VK_FORMAT_UNDEFINED;
 if(format){
  size_t stride=(((size_t)width+3)/4)*ssx3_vk_block_bytes(format);
  size_t rows=((size_t)height+3)/4;
  if(stride>bytes/rows)return SSX3_IMAGE_DECODE_BOUNDS;
  *out=(struct ssx3_vk_image_level){.blocks=data,.block_format=format,.width=width,.height=height,
   .bytes=stride*rows,.row_stride=stride};
  return SSX3_IMAGE_DECODED;
 }
 unsigned char *rgba=malloc(size);
 if(!rgba)return SSX3_IMAGE_DECODE_ALLOCATION;
 enum ssx3_image_decode_result result=SSX3_IMAGE_DECODE_FORMAT;
 const unsigned char *source=data;
 if(kind==SSX3_GAME_TEXTURE_YUY2) {
  if(ssx3_gpu_texture_yuy2_rgba(width,height,(size_t)width*2,source,bytes,rgba,size)!=SSX3_GPU_TEXTURE_OK)goto fail;
 } else {
  unsigned texel_bytes=kind==SSX3_GAME_TEXTURE_RGBA8?4:
   (kind==SSX3_GAME_TEXTURE_RGB565 || kind==SSX3_GAME_TEXTURE_RGBA5551 || kind==SSX3_GAME_TEXTURE_RGBA4444)?2:0;
  if(!texel_bytes || pixels>SIZE_MAX/texel_bytes || bytes<pixels*texel_bytes)goto fail;
  size_t encoded_bytes=pixels*texel_bytes;unsigned char *linear=NULL;
  if(swizzled) {
   linear=malloc(encoded_bytes);if(!linear){result=SSX3_IMAGE_DECODE_ALLOCATION;goto fail;}
   struct ssx3_gpu_texture_geometry geometry={SSX3_GPU_TEXTURE_MORTON,width,height,1,texel_bytes,0,0};
   if(ssx3_gpu_texture_copy_linear(&geometry,source,bytes,linear,encoded_bytes)!=SSX3_GPU_TEXTURE_OK){free(linear);goto fail;}
   source=linear;
  }
  for(size_t i=0;i<pixels;++i) {
   const unsigned char *src=source+i*texel_bytes;unsigned char *dst=rgba+i*4;
   if(kind==SSX3_GAME_TEXTURE_RGBA8) {dst[0]=src[2];dst[1]=src[1];dst[2]=src[0];dst[3]=src[3];}
   else {
    unsigned v=le16(src),r,g,b,a;
    if(kind==SSX3_GAME_TEXTURE_RGB565){r=(v>>11)&31;g=(v>>5)&63;b=v&31;a=255;r=(r<<3)|(r>>2);g=(g<<2)|(g>>4);b=(b<<3)|(b>>2);}
    else if(kind==SSX3_GAME_TEXTURE_RGBA5551){r=(v>>10)&31;g=(v>>5)&31;b=v&31;a=v&0x8000?255:0;r=(r<<3)|(r>>2);g=(g<<3)|(g>>2);b=(b<<3)|(b>>2);}
    else {r=((v>>8)&15)*17;g=((v>>4)&15)*17;b=(v&15)*17;a=(v>>12)*17;}
    dst[0]=(unsigned char)r;dst[1]=(unsigned char)g;dst[2]=(unsigned char)b;dst[3]=(unsigned char)a;
   }
  }
  free(linear);
 }
 *out=(struct ssx3_vk_image_level){.rgba=rgba,.width=width,.height=height,.bytes=size,.row_stride=(size_t)width*4};
 return SSX3_IMAGE_DECODED;
fail:
 free(rgba);return result;
}
