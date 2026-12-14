#include "frontend/mountain/mountain_trophy_images.h"
#include "frontend/riders/character_process.h"
#include "scene/assets/release.h"
#include "rendering/textures/texture_registry.h"
#include <errno.h>
#include <string.h>

void ssx3_mountain_trophy_images_init(struct ssx3_mountain_trophy_images *o)
{memset(o,0,sizeof *o);for(unsigned i=0;i<5;i++){o->slot[i].index=-1;o->slot[i].selector=-1;}}
/* 97B30 requests the main trophy and each non-null medal image on the
 * character's actual scene group. Each receipt remains owned on failure. */
int ssx3_mountain_trophy_images_start(struct ssx3_mountain_trophy_images *o,
 struct ssx3_scene_asset_manager *m,struct ssx3_native_file_channel *files,struct ssx3_renderer *r,
 const struct ssx3_character_process *c,unsigned character,unsigned peak,unsigned kind,const int32_t *priority,int *error)
{
 if(!error)return 0;*error=0;
 if(!o||o->manager||!m||!files||!r||!c||!priority||character>=10||peak>=3||kind>=4){*error=EINVAL;return 0;}
 size_t main_index=peak+3u*kind,medal_index=kind*4u;
 if(main_index>=c->rewards.categories[0].count||medal_index+4u>c->rewards.categories[1].count){*error=EINVAL;return 0;}
 const char *paths[5]={c->rewards.categories[0].items[main_index].text[1],NULL,NULL,NULL,NULL};
 for(unsigned i=0;i<4;i++)paths[i+1]=c->rewards.categories[1].items[medal_index+i].text[1];
 if(!paths[0]){*error=ENODATA;return 0;}
 o->manager=m;o->renderer=r;o->group=character;
 for(unsigned i=0;i<5;i++)if(paths[i]){
  struct ssx3_mountain_trophy_slot *v=&o->slot[i];
  int ok=ssx3_scene_asset_request(m,files,character,paths[i],10,0,priority,&v->index,error);
  v->requested=v->index>=0;if(v->requested)++o->pending;
  if(!ok)return 0;
 }
 return 1;
}
/* 96EF0 requests the selected pass image through the same real scene owner. */
int ssx3_mountain_pass_image_start(struct ssx3_mountain_trophy_images *o,
 struct ssx3_scene_asset_manager *m,struct ssx3_native_file_channel *files,struct ssx3_renderer *r,
 unsigned character,const char *path,const int32_t *priority,int *error)
{
 if(!error)return 0;*error=0;if(!o||o->manager||!m||!files||!r||character>=10||!path||!priority){*error=EINVAL;return 0;}
 o->manager=m;o->renderer=r;o->group=character;struct ssx3_mountain_trophy_slot *v=&o->slot[0];
 int ok=ssx3_scene_asset_request(m,files,character,path,10,0,priority,&v->index,error);
 v->requested=v->index>=0;if(v->requested)o->pending=1;return ok;
}
int ssx3_mountain_trophy_images_poll(struct ssx3_mountain_trophy_images *o,int *changed,int *error)
{
 if(!error||!changed)return 0;*error=0;*changed=0;if(!o||!o->manager){*error=EINVAL;return 0;}
 if(o->first_error){*error=o->first_error;return 0;}
 for(unsigned i=0;i<5;i++){
  struct ssx3_mountain_trophy_slot *v=&o->slot[i];if(!v->requested||v->released)continue;
  if(v->index<0||v->index>=256){*error=o->first_error=EINVAL;return 0;}
  struct ssx3_scene_asset_entry *e=&o->manager->groups[o->group][v->index];
  if(e->state==2||e->state==3)continue;
  if(e->state!=1||!e->bytes){*error=o->first_error=EIO;return 0;}
  struct ssx3_owned_texture_collection collection={0};
  enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&collection,e->bytes,e->allocation_size);
  if(status!=SSX3_TEXTURE_COLLECTION_OK||!collection.collection.count){ssx3_texture_collection_close(&collection);*error=o->first_error=status==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:EINVAL;return 0;}
  const struct ssx3_named_texture_asset *asset=&collection.collection.assets[0];
  int ok=ssx3_renderer_texture_load_packed(o->renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,asset->packed_image,asset->packed_bytes,&v->selector,&o->outcome);
  ssx3_texture_collection_close(&collection);if(!ok){*error=o->first_error=EIO;return 0;}
  v->released=1;--o->pending;
  if(ssx3_scene_asset_release(o->manager,o->group,(unsigned)v->index)==SSX3_SCENE_RELEASE_ERROR){*error=o->first_error=EIO;return 0;}
  *changed=1;
 }
 return 1;
}
int ssx3_mountain_trophy_images_close(struct ssx3_mountain_trophy_images *o,int *error)
{
 if(!error)return 0;*error=0;if(!o){*error=EINVAL;return 0;}
 for(unsigned i=0;i<5;i++){
  struct ssx3_mountain_trophy_slot *v=&o->slot[i];
  if(v->selector>=0){if(!ssx3_renderer_texture_remove(o->renderer,(unsigned)v->selector)){*error=o->renderer->native_error?o->renderer->native_error:EBUSY;return 0;}v->selector=-1;}
  if(v->requested&&!v->released){v->released=1;if(ssx3_scene_asset_release(o->manager,o->group,(unsigned)v->index)==SSX3_SCENE_RELEASE_ERROR&&!o->first_error)o->first_error=EIO;}
 }
 int failure=o->first_error;ssx3_mountain_trophy_images_init(o);*error=failure;return !failure;
}
