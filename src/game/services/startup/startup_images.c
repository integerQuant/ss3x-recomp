#include "platform/common/art.h"
#include <errno.h>
#include <stdlib.h>
#include "media/title_data.h"
#include "services/startup/startup_images.h"
#include "rendering/textures/texture_registry.h"
#include <limits.h>
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int within(size_t n,size_t at,size_t length){return at<=n&&length<=n-at;}
struct span {const unsigned char *bytes;size_t length;};
/* The original USA executable's two embedded SHPX assets have section-local
 * file offsets. Decode those serialized references once at the load boundary;
 * neither Xbox address identity nor an executable pointer enters execution. */
static int embedded(const void *executable,size_t bytes,struct span out[2])
{
 struct ssx3_title_data t;
 if(!out||ssx3_title_data_open(&t,executable,bytes)||!t.constants.data)return 0;
 const unsigned char *p=t.constants.data;
 size_t length=t.constants.size;
 static const size_t asset_offset[2]={0x17048u,0x180c8u};
 for(unsigned j=0;j<2;j++){
  size_t at=asset_offset[j];if(!within(length,at,16))return 0;
  const unsigned char *asset=p+at;size_t n=u32(asset+4);
  if(n<16||!within(length,at,n)||memcmp(asset,"SHPX",4))return 0;
  out[j]=(struct span){asset,n};
 }
 return 1;
}
static const struct ssx3_named_texture_asset *find(const struct ssx3_owned_texture_collection *c,const char *name)
{
 for(size_t i=0;i<c->collection.count;i++){
  const struct ssx3_named_texture_asset *a=&c->collection.assets[i];
  if(!strcmp(a->name,name))return a;
 }
 return NULL;
}
static int16_t low_signed16(int32_t value)
{
 uint16_t bits=(uint16_t)(uint32_t)value;int16_t result;memcpy(&result,&bits,sizeof result);return result;
}
enum ssx3_startup_images_result ssx3_native_startup_images_open(
 struct ssx3_native_startup_images *owner,struct ssx3_renderer *renderer,const void *executable,size_t bytes)
{
 if(!owner||!renderer||owner->renderer||owner->published_mask||owner->snapshot_complete)return SSX3_STARTUP_IMAGES_ARGUMENT;
 struct span spans[2]={{0}};
 struct ssx3_owned_texture_collection collections[2]={{0}};
 static const char *const names[5]={"load","eng0","fre0","ger0","spa0"};
 owner->renderer=renderer;owner->loading_icon=-1;owner->partial_selector=-1;
 for(unsigned i=0;i<4;i++)owner->language[i]=-1;
 /* 1D2600's source allocation flag 0x100 has no selected native heap,
  * alignment, or initialization effect; its other effect clears live marks. */
 int source_error=ssx3_renderer_texture_marks_reset(renderer);
 if(source_error){
  owner->failure.service.code=SSX3_NATIVE_GRAPHICS_NATIVE;
  owner->failure.service.native_error=source_error;
  ssx3_texture_collection_close(&collections[1]);ssx3_texture_collection_close(&collections[0]);
  return SSX3_STARTUP_IMAGES_TEXTURE;
 }
 for(unsigned i=0;i<5;i++){
  int32_t selector=-1;struct ssx3_texture_load_outcome outcome={0};
  unsigned size=0;unsigned char *rgba=NULL;
  int e=ssx3_host_art_png("startup",names[i],i?128:32,&rgba,&size);
  int ok=0;
  if(!e){
   struct ssx3_vk_image_level level={.rgba=rgba,.width=size,.height=size,.bytes=(size_t)size*size*4,.row_stride=(size_t)size*4};
   ok=ssx3_renderer_texture_create_rgba(renderer,-1,size,size,1,SSX3_GAME_TEXTURE_RGBA8,VK_IMAGE_USAGE_SAMPLED_BIT,&level,&selector,&outcome);
   free(rgba);
  }else if(e==ENOENT){
   unsigned which=i!=0;
   if(!spans[which].bytes&&!embedded(executable,bytes,spans))e=EINVAL;
   else if(!collections[which].owned_assets){
    enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&collections[which],spans[which].bytes,spans[which].length);
    if(status!=SSX3_TEXTURE_COLLECTION_OK)e=status==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:EINVAL;
   }
   if(e==ENOENT){
    const struct ssx3_named_texture_asset *asset=find(&collections[which],names[i]);
    if(!asset)e=EINVAL;
    else {ok=ssx3_renderer_texture_load_packed(renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,asset->packed_image,asset->packed_bytes,&selector,&outcome);e=0;}
   }
  }
  if(e){
   ssx3_texture_collection_close(&collections[1]);ssx3_texture_collection_close(&collections[0]);
   return e==ENOMEM?SSX3_STARTUP_IMAGES_NOMEM:SSX3_STARTUP_IMAGES_FORMAT;
  }
  if(!ok){
   owner->partial_selector=selector;owner->failure=outcome;
   ssx3_texture_collection_close(&collections[1]);ssx3_texture_collection_close(&collections[0]);return SSX3_STARTUP_IMAGES_TEXTURE;
  }
  if(i==0)owner->loading_icon=selector;else owner->language[i-1]=selector;
  owner->published_mask|=1u<<i;
 }
 source_error=ssx3_renderer_texture_marks_snapshot(renderer);
 if(source_error){
  /* Source may already have committed its mark snapshot before a native
   * rendezvous failure. Keep every real selector for table-owned cleanup,
   * and do not admit dependent startup as a completed operation. */
  owner->failure.service.code=SSX3_NATIVE_GRAPHICS_NATIVE;
  owner->failure.service.native_error=source_error;
  ssx3_texture_collection_close(&collections[1]);ssx3_texture_collection_close(&collections[0]);
  return SSX3_STARTUP_IMAGES_TEXTURE;
 }
 owner->snapshot_complete=1;
 ssx3_texture_collection_close(&collections[1]);ssx3_texture_collection_close(&collections[0]);
 return SSX3_STARTUP_IMAGES_OK;
}
enum ssx3_startup_images_result ssx3_native_startup_images_retire(struct ssx3_native_startup_images *owner)
{
 if(!owner||!owner->renderer)return SSX3_STARTUP_IMAGES_ARGUMENT;
 if(owner->snapshot_complete&&!ssx3_renderer_texture_cleanup_snapshot(owner->renderer))return SSX3_STARTUP_IMAGES_CLEANUP;
 /* On partial open the renderer's regular table cleanup owns the actual
  * records, including any failed upload; do not free an invented copy. */
 memset(owner,0,sizeof *owner);return SSX3_STARTUP_IMAGES_OK;
}
int ssx3_native_startup_image_icon(const struct ssx3_native_startup_images *owner,int16_t *out)
{if(!owner||!out||!(owner->published_mask&1u))return 0;*out=low_signed16(owner->loading_icon);return 1;}
int ssx3_native_startup_image_language(const struct ssx3_native_startup_images *owner,unsigned index,int16_t *out)
{if(!owner||!out||index>=4||!(owner->published_mask&(2u<<index)))return 0;*out=low_signed16(owner->language[index]);return 1;}
