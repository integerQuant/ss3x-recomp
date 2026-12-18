#include "rendering/renderer/grid_scene.h"
#include "rendering/renderer/owner.h"
#include "rendering/commands/geometry_chain_producer.h"
#include "rendering/commands/indexed_grid_producer.h"
#include "rendering/startup/graphics_owner.h"
#include "platform/common/frame_profile.h"
#include <string.h>
#include <stdlib.h>

int ssx3_renderer_grid_normals_retain(struct ssx3_renderer_grid_normals *normals)
{if(!normals||!normals->references||normals->references==SIZE_MAX)return 0;++normals->references;return 1;}
void ssx3_renderer_grid_normals_release(struct ssx3_renderer_grid_normals **slot)
{if(slot&&*slot){struct ssx3_renderer_grid_normals *normals=*slot;*slot=NULL;if(!--normals->references)free(normals);}}

int ssx3_renderer_grid_scene_open_category(struct ssx3_renderer_grid_cache *cache,unsigned category,
 const struct ssx3_world_resource_collection *collection)
{
 if(!cache||!collection||category>=64)return 0;
 struct ssx3_renderer_grid_normals *normals=NULL;
 if(collection->count[1]&&(!collection->count[26]||!collection->slots[26]))return 0;
 if(collection->count[1])
  normals=collection->slots[26][0].object;
 if(normals&&!normals->vectors&&normals->count)return 0;
 if(normals&&!ssx3_renderer_grid_normals_retain(normals))return 0;
 if(!ssx3_renderer_grid_category_open(cache,category,collection->count[1],
  normals?normals->vectors:NULL,normals?normals->count:0)){
  ssx3_renderer_grid_normals_release(&normals);return 0;
 }
 /* A zero-count category does not replace the original global table. */
 if(collection->count[1]){
  ssx3_renderer_grid_normals_release(&cache->normal_owner);
  cache->normal_owner=normals;
 }else ssx3_renderer_grid_normals_release(&normals);
 return 1;
}
struct ssx3_renderer_grid_cache_entry *ssx3_renderer_grid_scene_resolve(
 struct ssx3_renderer_grid_cache *cache,const struct ssx3_world_resource_collection *collection,
 uint32_t key,const int16_t texture_selector[3])
{
 if(!cache)return NULL;
 struct ssx3_renderer_grid_cache_entry *hit=ssx3_renderer_grid_cache_find(cache,key);
 if(hit)return hit;
 if(!collection)return NULL;
 size_t index=key>>8;
 if(index>=collection->count[1]||!collection->slots[1])return NULL;
 const struct ssx3_renderer_grid_patch *patch=collection->slots[1][index].object;
 return ssx3_renderer_grid_cache_resolve(cache,key,patch,texture_selector);
}
static struct ssx3_world_resource_collection *live_collection(
 struct ssx3_renderer_grid_scene *scene,uint32_t key)
{
 unsigned category=key&255u;
 return scene&&scene->categories&&category<scene->category_count?scene->categories[category]:NULL;
}
static uint32_t selected_views(struct ssx3_renderer *r,const float minimum[3],const float maximum[3])
{
 uint32_t mask=0;
 for(uint32_t i=0;i<r->target_slot_count;i++)
  if(ssx3_native_box_visibility(minimum,maximum,r->target_slots[i].visibility_transform)!=1)
   mask|=1u<<(i&31u);
 return mask;
}
int ssx3_renderer_grid_scene_submit(struct ssx3_renderer_grid_cache *cache,
 struct ssx3_renderer_grid_scene *scene,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!cache||!r||!r->owner||!banks||!cache->queue_entries||!r->current_draw_state||!r->globals||
    cache->world!=r->owner->world||cache->group.entry_count>cache->queue_capacity)return 0;
 if(r->native_error)return 0;
 enum ssx3_render_layer layer=r->command_layer;
 *r->current_draw_state=r->globals->default_state;
 struct ssx3_native_geometry_entry *first=cache->queue_entries;
 struct ssx3_native_geometry_entry *entry=first+cache->group.entry_count;
 struct ssx3_renderer_grid_patch *held=NULL;
 struct ssx3_graphics *profile=ssx3_frame_profile_enabled()?r->graphics:NULL;
 if(profile)++cache->profile_submission;
 while(entry!=first) {
  --entry;
  r->command_layer=entry->layer;
  struct ssx3_renderer_grid_patch *object=(struct ssx3_renderer_grid_patch *)entry->object;
  if(!ssx3_renderer_grid_patch_retain_existing(object))goto failed;
  held=object;
  struct ssx3_renderer_grid_cache_entry *slot=ssx3_renderer_grid_cache_find(cache,object->resource_key);
  struct ssx3_world_resource_collection *collection=NULL;
  if(!slot) {
   if(profile)++profile->frame_geometry.grid_misses;
   collection=live_collection(scene,object->resource_key);
   slot=ssx3_renderer_grid_scene_resolve(cache,collection,object->resource_key,object->texture_selector);
  }
  if(!slot)goto failed;
  if(profile){
   if(slot->profile_submission==cache->profile_submission)++profile->frame_geometry.grid_repeated;
   slot->profile_submission=cache->profile_submission;
  }
  if(!ssx3_native_weather_bind_patch(&r->owner->world->weather,cache,slot,object))goto failed;
  if(!r->globals->geometry_chain_disabled) {
   /* 1CFA50 reloads this live kind-1 object after the disable check. */
   collection=live_collection(scene,slot->asset_key);
   size_t index=slot->asset_key>>8;
   if(!collection||index>=collection->count[1]||!collection->slots[1]||
      !collection->slots[1][index].object)goto failed;
   const struct ssx3_renderer_grid_patch *patch=collection->slots[1][index].object;
   struct ssx3_native_geometry_chain_input chain={
    .cache=cache,.entry=slot,.range=&slot->range,.texture_ids=slot->texture_selector,
    .material=(enum ssx3_geometry_material_class)((patch->geometry.flags>>19)&3u),
    .priority_class=entry->priority_class,.grid_index=entry->grid_index,
    .record_mode=entry->record_mode,.priority=entry->priority,
    .mode=(uint8_t)((object->geometry.flags&0x600000u)!=0)};
   ssx3_native_produce_geometry_chain(r,banks,&chain);
   if(r->native_error)goto failed;
  }
  ssx3_renderer_grid_patch_release(&held);
  object=(struct ssx3_renderer_grid_patch *)entry->object;
  if(!ssx3_renderer_grid_patch_retain_existing(object))goto failed;
  held=object;
  float minimum[3],maximum[3];
  memcpy(minimum,object->geometry.minimum,sizeof minimum);
  memcpy(maximum,object->geometry.maximum,sizeof maximum);
  uint32_t mask=selected_views(r,minimum,maximum);
  for(unsigned i=0;i<6;i++)if(mask&(1u<<i)) {
   struct ssx3_renderer_target_slot *view=&r->target_slots[i];
   struct ssx3_native_indexed_grid_input draw={
    .cache=cache,.entry=slot,.range=&slot->range,.grid_index=entry->grid_index,.record_mode=entry->record_mode,
    .priority=entry->priority,.texture_id=view->texture_id,.transform=view->draw_transform};
   ssx3_native_produce_indexed_grid(r,banks,&draw);
   if(r->native_error)goto failed;
  }
  ssx3_renderer_grid_patch_release(&held);
  struct ssx3_renderer_grid_patch *consumed=(void *)entry->object;entry->object=NULL;
  ssx3_renderer_grid_patch_release(&consumed);cache->group.entry_count=(size_t)(entry-first);
 }
 /* 1C2820 is an immediate return for this concrete stream. */
 cache->group.mapped=0;cache->group.entry_count=0;cache->group.pending=0;
 r->command_layer=layer;return 1;
failed:
 r->command_layer=layer;
 ssx3_renderer_grid_patch_release(&held);
 ssx3_renderer_native_fail(r);return 0;
}
