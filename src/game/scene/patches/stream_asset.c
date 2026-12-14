#include "scene/patches/stream_asset.h"
#include <stdint.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int range(size_t bytes,size_t offset,size_t length)
{return offset<=bytes&&length<=bytes-offset;}
static int stream(const unsigned char *data,size_t bytes,uint32_t offset,size_t stride,
 const void **out,size_t *length)
{
 if(!range(bytes,offset,12))return 0;
 size_t count=u32(data+offset);
 if(count>SIZE_MAX/stride)return 0;
 *length=count*stride;
 if(!range(bytes,(size_t)offset+12,*length))return 0;
 *out=data+(size_t)offset+12;return 1;
}
enum ssx3_patch_tile_decode_result ssx3_patch_type23_decode(
 struct ssx3_patch_tile_asset *out,const void *data,size_t bytes)
{
 if(!out||!data||bytes<16)return SSX3_PATCH_TILE_INVALID;
 const unsigned char *p=data;const void *position,*normal,*uv;
 size_t position_bytes,normal_bytes,uv_bytes;
 if(!stream(p,bytes,u32(p),6,&position,&position_bytes)||
    !stream(p,bytes,u32(p+4),4,&normal,&normal_bytes)||
    !stream(p,bytes,u32(p+8),4,&uv,&uv_bytes))return SSX3_PATCH_TILE_INVALID;
 return ssx3_patch_tile_decode(out,position,position_bytes,normal,normal_bytes,uv,uv_bytes);
}
enum ssx3_patch_tile_decode_result ssx3_patch_type24_decode(
 struct ssx3_patch_tile_asset *out,const void *data,size_t bytes)
{
 if(!out||!data||bytes<12)return SSX3_PATCH_TILE_INVALID;
 const unsigned char *p=data;size_t count=u32(p);
 if(count>SIZE_MAX/4||!range(bytes,12,count*4))return SSX3_PATCH_TILE_INVALID;
 return ssx3_patch_tile_decode(out,NULL,0,p+12,count*4,NULL,0);
}
