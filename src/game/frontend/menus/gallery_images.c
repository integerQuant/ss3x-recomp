#include "frontend/menus/gallery_images.h"
#include "scene/assets/release.h"
#include "rendering/textures/texture_registry.h"
#include <errno.h>
#include <string.h>
void ssx3_fe_gallery_images_init(struct ssx3_fe_gallery_images *o){memset(o,0,sizeof *o);o->index=-1;for(unsigned i=0;i<180;i++)o->images[i].selector=-1;}
/* 95260: the cheat gallery has no XSH, so source marks it ready directly. */
int ssx3_fe_gallery_images_start(struct ssx3_fe_gallery_images *o,struct ssx3_scene_asset_manager *m,struct ssx3_native_file_channel *f,struct ssx3_renderer *r,unsigned group,unsigned kind,const int32_t *priority,int *error)
{
 if(!error)return 0;*error=0;if(!o||!m||!f||!r||!priority||o->manager||group>=10||kind<3||kind>8){*error=EINVAL;return 0;}
 static const char *const paths[]={"data/char/rwrdxbx.big|poster_icon.xsh","data/char/rwrdxbx.big|tradingcard_icon.xsh","data/char/rwrdxbx.big|gallery_icon.xsh","data/char/rwrdxbx.big|video_icon.xsh","data/char/rwrdxbx.big|toy_icon.xsh",NULL};
 o->manager=m;o->renderer=r;o->group=group;if(!paths[kind-3]){o->ready=1;return 1;}
 int ok=ssx3_scene_asset_request(m,f,group,paths[kind-3],9,0,priority,&o->index,error);o->requested=o->index>=0;return ok;
}
int ssx3_fe_gallery_images_poll(struct ssx3_fe_gallery_images *o,int *ready,int *error)
{
 if(!error||!ready)return 0;*error=0;*ready=0;if(!o||!o->manager){*error=EINVAL;return 0;}
 if(o->first_error){*error=o->first_error;return 0;}if(o->ready){*ready=1;return 1;}
 if(!o->requested||o->index<0||o->index>=256){*error=EINVAL;return 0;}
 struct ssx3_scene_asset_entry *entry=&o->manager->groups[o->group][o->index];
 if(entry->state==2||entry->state==3)return 1;if(entry->state!=1||!entry->bytes){*error=o->first_error=EIO;return 0;}
 struct ssx3_owned_texture_collection collection={0};enum ssx3_texture_collection_status result=ssx3_texture_collection_decode(&collection,entry->bytes,entry->allocation_size);
 if(result!=SSX3_TEXTURE_COLLECTION_OK){*error=o->first_error=result==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:EINVAL;return 0;}
 if(collection.collection.count>180){ssx3_texture_collection_close(&collection);*error=o->first_error=EOVERFLOW;return 0;}
 for(size_t i=0;i<collection.collection.count;i++){
  const struct ssx3_named_texture_asset *asset=&collection.collection.assets[i];struct ssx3_gallery_image *dst=&o->images[o->count++];
  memcpy(dst->key,asset->preload_key,sizeof dst->key);
  if(!ssx3_renderer_texture_load_packed(o->renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,asset->packed_image,asset->packed_bytes,&dst->selector,&o->outcome)){
   ssx3_texture_collection_close(&collection);*error=o->first_error=EIO;return 0;}
 }
 ssx3_texture_collection_close(&collection);o->released=1;
 if(ssx3_scene_asset_release(o->manager,o->group,(unsigned)o->index)==SSX3_SCENE_RELEASE_ERROR){*error=o->first_error=EIO;return 0;}
 o->ready=1;*ready=1;return 1;
}
int32_t ssx3_fe_gallery_images_find(const struct ssx3_fe_gallery_images *o,const char *key)
{if(!o||!key)return -1;for(size_t i=0;i<o->count;i++)if(!strcmp(o->images[i].key,key))return o->images[i].selector;return -1;}
int ssx3_fe_gallery_images_close(struct ssx3_fe_gallery_images *o,int *error)
{
 if(!error)return 0;*error=0;if(!o){*error=EINVAL;return 0;}
 if(o->requested&&!o->released){o->released=1;if(ssx3_scene_asset_release(o->manager,o->group,(unsigned)o->index)==SSX3_SCENE_RELEASE_ERROR&&!o->first_error)o->first_error=EIO;}
 while(o->remove_cursor<o->count){struct ssx3_gallery_image *v=&o->images[o->remove_cursor];if(v->selector>=0&&!ssx3_renderer_texture_remove(o->renderer,(unsigned)v->selector)){*error=EBUSY;return 0;}v->selector=-1;o->remove_cursor++;}
 int failure=o->first_error;ssx3_fe_gallery_images_init(o);*error=failure;return !failure;
}
