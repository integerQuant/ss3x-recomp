#include "scene/settings/setting_world.h"
#include <errno.h>
#include <string.h>
int ssx3_scene_setting_world_bind_query(struct ssx3_scene_setting_world *world,
 struct ssx3_scene_setting_link *link,float *elapsed)
{
 if(!world||!link||!elapsed)return EINVAL;
 if(link->world)return EBUSY;
 link->world=world;link->elapsed=elapsed;link->next=world->queries;
 link->previous=&world->queries;
 if(link->next)link->next->previous=&link->next;
 world->queries=link;return 0;
}
void ssx3_scene_setting_world_unbind_query(struct ssx3_scene_setting_link *link)
{
 if(!link||!link->world)return;
 *link->previous=link->next;
 if(link->next)link->next->previous=link->previous;
 *link=(struct ssx3_scene_setting_link){0};
}
void ssx3_scene_setting_world_invalidate_queries(struct ssx3_scene_setting_world *world)
{
 const uint32_t sentinel=UINT32_C(0xc7c34f80);
 for(struct ssx3_scene_setting_link *link=world->queries;link;link=link->next)
  memcpy(link->elapsed,&sentinel,sizeof sentinel);
}
const struct ssx3_quadratic_lighting *ssx3_scene_setting_world_base(
 struct ssx3_scene_setting_world *world,struct ssx3_scene_setting_query *query,float x,float y)
{
 if(world->use_configured_name)
  return ssx3_scene_light_base_configured(world->palette,&world->configured_name,
   world->default_palette_index);
 if(!world->layers || world->current_layer>=world->layer_count)return 0;
 const struct ssx3_scene_setting_world_layer *entry=&world->layers[world->current_layer];
 struct ssx3_scene_setting_layer layer={0};
 if(entry->kind==3 && entry->channels && entry->entry_count>0) {
  if(entry->channel_capacity<=11)return 0;
  struct ssx3_scene_setting_asset *asset=entry->channels[11];
  layer.present=1;
  if(asset)layer=asset->layer;
 }
 uint32_t bits=0xc7c34f80u;float automatic;memcpy(&automatic,&bits,sizeof automatic);
 struct ssx3_scene_lighting_setting *setting=ssx3_scene_setting_query_update(
  query,&layer,&world->default_name,x,y,automatic);
 return ssx3_scene_light_base_select(world->palette,setting,world->default_palette_index);
}
