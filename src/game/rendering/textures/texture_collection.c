#include "rendering/textures/texture_registry.h"
#include <stdlib.h>
#include <string.h>

static uint32_t read_u32(const unsigned char *p)
{
 return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}

/* 17D510's collection lookup follows each asset's relative tagged records to
 * the optional name record (tag 0x70); otherwise its four-byte key is used. */
enum ssx3_texture_collection_status ssx3_texture_collection_decode(struct ssx3_owned_texture_collection *owner,
 const void *data,size_t size)
{
 if(!owner || owner->owned_assets || !data || size<16)return SSX3_TEXTURE_COLLECTION_INVALID;
 const unsigned char *bytes=data;
 if(memcmp(bytes,"SHPX",4))return SSX3_TEXTURE_COLLECTION_INVALID;
 uint32_t raw_count=read_u32(bytes+8);
 if(raw_count>INT32_MAX || raw_count>(size-16)/8)return SSX3_TEXTURE_COLLECTION_INVALID;
 size_t count=raw_count;
 struct ssx3_named_texture_asset *assets=count?calloc(count,sizeof *assets):NULL;
 if(count && !assets)return SSX3_TEXTURE_COLLECTION_NOMEM;
 for(size_t i=0;i<count;++i) {
  const unsigned char *entry=bytes+16+i*8;
  memcpy(assets[i].preload_key,entry,4);
  assets[i].preload_key[4]=0;
  size_t offset=read_u32(entry+4);
  if(offset>size || size-offset<4)goto bad;
  assets[i].packed_image=bytes+offset;
  assets[i].packed_bytes=size-offset;
  assets[i].name=assets[i].preload_key;
  /* A bounded walk at asset admission prevents malformed cyclic links from
   * escaping the real collection backing. Runtime lookups use native names. */
  size_t at=offset, steps=0;
  for(;;) {
   if(at>size || size-at<4 || ++steps>size)goto bad;
   uint32_t tag=read_u32(bytes+at);
   if((tag&255u)==0x70u) {
    const char *name=(const char *)bytes+at+4;
    if(!memchr(name,0,size-at-4))goto bad;
    assets[i].name=name;
    break;
   }
   uint32_t upper=tag>>8;
   uint32_t signed_bits=(upper&0x800000u)?(upper|0xff000000u):upper;
   int32_t relative;memcpy(&relative,&signed_bits,sizeof relative);
   if(!relative)break;
   if(relative<0) {
    size_t magnitude=(size_t)(-(int64_t)relative);
    if(magnitude>at)goto bad;
    at-=magnitude;
   } else {
    if((size_t)relative>size-at)goto bad;
    at+=(size_t)relative;
   }
  }
 }
 owner->owned_assets=assets;
 owner->collection.assets=assets;
 owner->collection.count=count;
 return SSX3_TEXTURE_COLLECTION_OK;
bad:
 free(assets);
 return SSX3_TEXTURE_COLLECTION_INVALID;
}
void ssx3_texture_collection_close(struct ssx3_owned_texture_collection *owner)
{
 if(!owner)return;
 free(owner->owned_assets);
 owner->owned_assets=NULL;
 owner->collection.assets=NULL;
 owner->collection.count=0;
}
