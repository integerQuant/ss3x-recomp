#include "frontend/equipment/icons.h"
#include "scene/assets/release.h"
#include "rendering/textures/texture_registry.h"
#include <errno.h>
#include <string.h>
void ssx3_equipment_icons_init(struct ssx3_equipment_icons *o)
{memset(o,0,sizeof *o);o->base_index=-1;o->base_texture=o->current=o->previous=-1;o->countdown=-1;ssx3_equipment_icon_init(&o->pending);}
int ssx3_equipment_icons_open(struct ssx3_equipment_icons *o,struct ssx3_scene_asset_manager *m,
 struct ssx3_native_file_channel *channel,struct ssx3_renderer *r,unsigned group,const char *path,
 const int32_t *priority,int *error)
{
 if(!error)return 0;*error=0;if(!o||!m||!channel||!r||!path||!priority||o->manager){*error=EINVAL;return 0;}
 size_t n=strlen(path);if(n>=sizeof o->base_path){*error=ENAMETOOLONG;return 0;}
 o->manager=m;o->channel=channel;o->renderer=r;o->priority=priority;o->group=group;memcpy(o->base_path,path,n+1);
 int ok=ssx3_scene_asset_request(m,channel,group,path,9,0,priority,&o->base_index,error);
 o->base_owned=o->base_index>=0;return ok;
}
int ssx3_equipment_icons_base_image(struct ssx3_equipment_icons *o,const char *name,int32_t *selector,int *error)
{
 if(!error)return 0;*error=0;if(!o||!o->manager||!name||!selector){*error=EINVAL;return 0;}*selector=-1;
 if(!o->base_ready)return 1;
 struct ssx3_scene_asset_entry *entry=&o->manager->groups[o->group][o->base_index];
 if(entry->state!=1||!entry->bytes){*error=EIO;return 0;}
 struct ssx3_owned_texture_collection collection={0};
 enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&collection,entry->bytes,entry->allocation_size);
 if(status!=SSX3_TEXTURE_COLLECTION_OK){*error=status==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:EINVAL;return 0;}
 const struct ssx3_named_texture_asset *found=NULL;
 for(size_t i=0;i<collection.collection.count;i++)if(!strcmp(collection.collection.assets[i].preload_key,name)){found=&collection.collection.assets[i];break;}
 int ok=1;
 if(found){
  if(o->base_texture<0)ok=ssx3_renderer_texture_load_packed(o->renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,
    found->packed_image,found->packed_bytes,&o->base_texture,&o->base_outcome);
  else ok=ssx3_renderer_texture_update_packed(o->renderer,(unsigned)o->base_texture,
    found->packed_image,found->packed_bytes,&o->base_outcome);
  if(ok)*selector=o->base_texture;else *error=EIO;
 }
 ssx3_texture_collection_close(&collection);return ok;
}
int ssx3_equipment_icons_select(struct ssx3_equipment_icons *o,const char *item,int animated,int *error)
{
 if(!error)return 0;*error=0;if(!o||!o->manager){*error=EINVAL;return 0;}
 if(!ssx3_equipment_icon_close(&o->pending,error))return 0;
 o->countdown=-1;o->selected_path[0]=0;
 if(o->previous>=0&&!ssx3_renderer_texture_remove(o->renderer,(unsigned)o->previous)){*error=EBUSY;return 0;}
 o->previous=o->current;o->current=-1;
 if(item){*error=ssx3_equipment_icon_path(o->selected_path,sizeof o->selected_path,o->base_path,item);
  if(*error)return 0;o->countdown=animated?20:1;}
 return 1;
}
int ssx3_equipment_icons_tick(struct ssx3_equipment_icons *o,int buy_mode,int *changed,int *error)
{
 if(!error)return 0;*error=0;if(!o||!o->manager||!changed){*error=EINVAL;return 0;}*changed=0;
 if(!o->base_ready&&o->base_owned&&o->manager->groups[o->group][o->base_index].state==1){o->base_ready=1;*changed=1;}
 if(!buy_mode)return 1;
 if(o->countdown>0){--o->countdown;if(o->countdown)return 1;
  int ok=ssx3_equipment_icon_request(&o->pending,o->manager,o->channel,o->renderer,o->group,
    o->selected_path,o->priority,error);o->countdown=-1;return ok;}
 if(o->pending.requested){int done=0;if(!ssx3_equipment_icon_poll(&o->pending,&done,error))return 0;
  if(done){o->current=o->pending.texture;o->pending.texture=-1;ssx3_equipment_icon_init(&o->pending);*changed=1;}}
 return 1;
}
int ssx3_equipment_icons_close(struct ssx3_equipment_icons *o,int *error)
{
 if(!error)return 0;*error=0;if(!o){*error=EINVAL;return 0;}
 if(o->base_owned&&!o->base_release_attempted){o->base_release_attempted=1;
  if(ssx3_scene_asset_release(o->manager,o->group,(unsigned)o->base_index)==SSX3_SCENE_RELEASE_ERROR)o->first_error=EIO;}
 if(o->base_texture>=0){if(!ssx3_renderer_texture_remove(o->renderer,(unsigned)o->base_texture)){*error=EBUSY;return 0;}o->base_texture=-1;}
 int pending_error=0;if(!ssx3_equipment_icon_close(&o->pending,&pending_error)){
  if(pending_error==EBUSY){*error=pending_error;return 0;}if(!o->first_error)o->first_error=pending_error;}
 if(o->current>=0){if(!ssx3_renderer_texture_remove(o->renderer,(unsigned)o->current)){*error=EBUSY;return 0;}o->current=-1;}
 if(o->previous>=0){if(!ssx3_renderer_texture_remove(o->renderer,(unsigned)o->previous)){*error=EBUSY;return 0;}o->previous=-1;}
 int result=o->first_error;ssx3_equipment_icons_init(o);*error=result;return result==0;
}
