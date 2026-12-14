#include "frontend/ui_textures.h"
#include "platform/common/art.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdio.h>
static uint32_t u32le(const unsigned char *p)
{ return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static float f32le(const unsigned char *p)
{ uint32_t word=u32le(p);float f;memcpy(&f,&word,sizeof f);return f; }
int ssx3_ui_assets_load(struct ssx3_ui_textures *o,struct ssx3_ui_engine *engine,struct ssx3_renderer *r,
 struct ssx3_native_file_channel *channel,const char *base,const int32_t *live_priority)
{
 if(!o||!engine||!r||!channel||!base||!live_priority||o->lui.bytes||o->lui.file||
    (o->engine&&o->engine!=engine)||(engine->textures&&engine->textures!=o))return 0;
 o->load_failure=SSX3_UI_LOAD_OTHER;
 /* Sprites borrow this real process-owned element/page backing. A failed
  * load retains its actual partial owner, just like the LUI publication. */
 o->engine=engine;engine->textures=o;
 size_t n=strlen(base);if(n>SIZE_MAX-5)return 0;
 char *path=malloc(n+5);if(!path)return 0;
 memcpy(path,base,n);memcpy(path+n,".lui",5);
 int ok=ssx3_ui_lui_file_load(&o->lui,channel,path,*live_priority);free(path);
 if(!ok)return 0;
 const unsigned char *data=o->lui.bytes;size_t bytes=o->lui.size;
 if(bytes<20)return 0;
 size_t layout=u32le(data+8),elements=u32le(data+16);
 if(layout>=bytes||elements>bytes||bytes-elements<4)return 0;
 o->layout_section=data+layout;o->layout_bytes=bytes-layout;
 if(!ssx3_ui_engine_load_animations(engine,data,bytes))return 0;
 if(!ssx3_ui_textures_load_xsh(o,r,channel,base,*live_priority))return 0;
 o->load_failure=SSX3_UI_LOAD_OTHER;
 if(!ssx3_ui_texture_elements_load(o,data+elements,bytes-elements))return 0;
 o->load_failure=SSX3_UI_LOAD_NONE;return 1;
}
static int load_pages(struct ssx3_ui_textures *,struct ssx3_renderer *,
 const struct ssx3_texture_asset_collection *,const char *);
static int load_pause_art(struct ssx3_ui_textures *o,struct ssx3_renderer *r,const char *digest)
{
 unsigned scale=0;
 unsigned char *pixels=ssx3_host_remix_png("remix/ui","pause",digest,512,256,&scale);
 if(!pixels)return 1;
 size_t slots=o->selector_count+1;
 int32_t *ids=slots<=SIZE_MAX/sizeof *ids?realloc(o->selectors,slots*sizeof *ids):NULL;
 if(!ids){free(pixels);o->load_failure=SSX3_UI_LOAD_OTHER;return 0;}
 o->selectors=ids;
 unsigned width=512*scale,height=256*scale;
 struct ssx3_vk_image_level level={.rgba=pixels,.width=width,.height=height,
  .bytes=(size_t)width*height*4,.row_stride=(size_t)width*4};
 int32_t id=-1;
 int ok=ssx3_renderer_texture_create_rgba(r,-1,width,height,1,SSX3_GAME_TEXTURE_RGBA8,
  VK_IMAGE_USAGE_SAMPLED_BIT,&level,&id,&o->texture_error);
 free(pixels);
 if(id>=0)o->selectors[o->loaded_count++]=id;
 if(!ok||id<0||id>INT16_MAX){o->load_failure=SSX3_UI_LOAD_TEXTURE;return 0;}
 return 1;
}
int32_t ssx3_ui_pause_atlas(const struct ssx3_ui_textures *o)
{
 if(!o||!o->selectors||o->cleanup_cursor||o->load_failure||o->loaded_count!=o->selector_count+1)return -1;
 return o->selectors[o->selector_count];
}
int ssx3_ui_textures_load_xsh(struct ssx3_ui_textures *o,struct ssx3_renderer *r,
 struct ssx3_native_file_channel *channel,const char *base,int priority)
{
 if(!o||!r||!channel||!base||o->temporary_xsh.bytes||o->temporary_xsh.file)return 0;
 o->load_failure=SSX3_UI_LOAD_OTHER;
 size_t n=strlen(base);if(n>SIZE_MAX-7)return 0;
 char *path=malloc(n+7);if(!path)return 0;
 memcpy(path,base,n);memcpy(path+n,"_1.xsh",7);
 int ok=ssx3_ui_xsh_file_load(&o->temporary_xsh,channel,path,priority);free(path);
 if(!ok)return 0;
 struct ssx3_owned_texture_collection collection={0};
 if(ssx3_texture_collection_decode(&collection,o->temporary_xsh.bytes,o->temporary_xsh.size)!=SSX3_TEXTURE_COLLECTION_OK)return 0;
 char digest[65];
 int remix=ssx3_host_remix_digest(o->temporary_xsh.bytes,o->temporary_xsh.size,digest);
 ok=load_pages(o,r,&collection.collection,remix?digest:NULL);
 if(ok&&remix&&!strcmp(base,"data/ui/ov"))ok=load_pause_art(o,r,digest);
 ssx3_texture_collection_close(&collection);
 if(!ssx3_ui_file_close(&o->temporary_xsh,channel,priority)){o->load_failure=SSX3_UI_LOAD_XSH_CLOSE;return 0;}
 return ok;
}
static void load_guides(struct ssx3_ui_textures *o,const char *pixels)
{
 unsigned char *data=NULL;size_t bytes=0;
 if(!pixels[0]||ssx3_host_art_read("remix/ui",pixels,"guides",&data,&bytes))return;
 if(bytes>=24&&!memcmp(data,"SSXG",4)&&u32le(data+4)==1&&(bytes-8)%16==0){
  size_t count=(bytes-8)/16,base=o->guide_count;
  if(count<=sizeof o->guides/sizeof o->guides[0]-base){
   for(size_t i=0;i<count;i++){
    const unsigned char *p=data+8+i*16;
    struct ssx3_ui_guide *g=&o->guides[base+i];
    g->screen=u32le(p);g->object=u32le(p+4);
    for(size_t j=0;j<base+i;j++)if(o->guides[j].screen==g->screen&&o->guides[j].object==g->object)goto done;
    memcpy(g->offset,p+8,sizeof g->offset);
   }
   o->guide_count=base+count;
  }
 }
done:
 free(data);
}
int ssx3_ui_texture_pages_load(struct ssx3_ui_textures *o,struct ssx3_renderer *r,
 const struct ssx3_texture_asset_collection *c)
{return load_pages(o,r,c,NULL);}
static int load_pages(struct ssx3_ui_textures *o,struct ssx3_renderer *r,
 const struct ssx3_texture_asset_collection *c,const char *digest)
{
 if(!o||!r||!c||o->selectors||o->elements||c->count>INT32_MAX ||
    (c->count && !c->assets))return 0;
 o->load_failure=SSX3_UI_LOAD_OTHER;
 if(c->count) {o->selectors=calloc(c->count,sizeof *o->selectors);if(!o->selectors)return 0;}
 o->selector_count=c->count;
 for(size_t i=0;i<c->count;i++) {
  int32_t id=-1;
  char page[12],pixels[65]={0};
  if(digest)snprintf(page,sizeof page,"%02u",(unsigned)i);
  int ok=ssx3_renderer_texture_load_art(r,-1,c->assets[i].packed_image,c->assets[i].packed_bytes,
      &id,&o->texture_error,"remix/ui",page,digest,pixels);
  if(id>=0){o->selectors[i]=id;o->loaded_count=i+1;}
  if(!ok){o->load_failure=SSX3_UI_LOAD_TEXTURE;return 0;}
  load_guides(o,pixels);
  o->selectors[i]=id;o->loaded_count=i+1;
 }
 return 1;
}
int ssx3_ui_texture_elements_load(struct ssx3_ui_textures *o,const void *data,size_t bytes)
{
 if(!o||!data||bytes<4||o->elements)return 0;
 const unsigned char *p=data;uint32_t count=u32le(p);
 if(count>INT32_MAX || (size_t)count>(bytes-4)/24)return 0;
 /* Establish every selector before publication; ordinary draw access can then
  * use native elements without consulting the serialized asset. */
 for(size_t i=0;i<count;i++)if(p[4+i*24+5]>=o->selector_count)return 0;
 struct ssx3_ui_texture_element *e=count?calloc(count,sizeof *e):NULL;
 if(count&&!e)return 0;
 for(size_t i=0;i<count;i++) {
  const unsigned char *s=p+4+i*24;
  e[i].texture_selector=o->selectors[s[5]];
  /* 1A7B70 initializes both per-element scale fields to 1.0 before
   * copying the four serialized coordinates. */
  e[i].scale[0]=e[i].scale[1]=1.0f;
  e[i].coordinate[0]=f32le(s+12);e[i].coordinate[1]=f32le(s+8);
  e[i].coordinate[2]=f32le(s+16);e[i].coordinate[3]=f32le(s+20);
  e[i].identifier=u32le(s);
 }
 o->elements=e;o->element_count=count;return 1;
}
int ssx3_ui_assets_release_lui(struct ssx3_ui_textures *o,struct ssx3_ui_engine *engine,struct ssx3_native_file_channel *channel,int priority)
{
 if(!o||!engine||!channel)return 0;
 if(!ssx3_ui_file_close(&o->lui,channel,priority))return 0;
 o->layout_section=NULL;o->layout_bytes=0;ssx3_ui_engine_release_lui(engine);return 1;
}
int ssx3_ui_textures_close(struct ssx3_ui_textures *o,struct ssx3_renderer *r,
 struct ssx3_native_file_channel *channel,int priority)
{
 if(!o||!r||!channel)return 0;
 if(o->lui.bytes||o->lui.file)return 0;
 if(!ssx3_ui_file_close(&o->temporary_xsh,channel,priority))return 0;
 while(o->cleanup_cursor<o->loaded_count) {
  int32_t id=o->selectors[o->cleanup_cursor];
  if(id<0||!ssx3_renderer_texture_remove(r,(unsigned)id))return 0;
  ++o->cleanup_cursor;
 }
 free(o->selectors);free(o->elements);
 if(o->engine&&o->engine->textures==o)o->engine->textures=NULL;
 memset(o,0,sizeof *o);return 1;
}
