#include "scene/lighting/cache.h"
#include "scene/lighting/pipeline.h"
#include "scene/lighting/region.h"
#include "scene/lighting/motion.h"
#include <string.h>

/* 151E80 initializes only these entry members; retained coefficient storage
 * and the separately-owned region pool are not implicitly reset. */
void ssx3_scene_light_cache_initialize(struct ssx3_scene_light_cache *cache,
 const float initial_position[4])
{
 for(unsigned i=0;i<32;i++) {
  struct ssx3_scene_light_cache_entry *e=&cache->entries[i];
  e->object_handle=UINT32_MAX;e->last_frame=0;
  memcpy(e->position,initial_position,sizeof e->position);
  e->region=0;e->next=0;e->previous=0;cache->buckets[i]=0;
 }
 cache->used=0;
}

/* 152480 lookup and 1519B0's exact strict signed oldest-entry scan. */
struct ssx3_scene_light_cache_entry *ssx3_scene_light_cache_acquire(
 struct ssx3_scene_light_cache *cache,uint32_t handle,int32_t frame,int *is_new)
{
 unsigned bucket=(handle>>8)&31u;
 struct ssx3_scene_light_cache_entry *e=cache->buckets[bucket];
 while(e && e->object_handle!=handle)e=e->next;
 if(e) {*is_new=0;e->last_frame=frame;return e;}
 if(cache->used<32)e=&cache->entries[cache->used++];
 else {
  uint32_t limit_bits;memcpy(&limit_bits,&frame,sizeof limit_bits);limit_bits++;
  int32_t oldest;memcpy(&oldest,&limit_bits,sizeof oldest);
  for(unsigned i=0;i<32;i++)if(cache->entries[i].last_frame<oldest) {
   e=&cache->entries[i];oldest=e->last_frame;
  }
  if(!e)return 0;
  if(ssx3_scene_light_profile_enabled())++ssx3_scene_light_profile_current()->cache_evictions;
  if(e->previous)e->previous->next=e->next;
  else cache->buckets[(e->object_handle>>8)&31u]=e->next;
  if(e->next)e->next->previous=e->previous;
 }
 e->object_handle=handle;e->next=cache->buckets[bucket];e->previous=0;
 if(e->next)e->next->previous=e;
 cache->buckets[bucket]=e;e->last_frame=frame;*is_new=1;
 return e;
}

int ssx3_scene_light_cache_prepare(struct ssx3_scene_light_cache_entry *entry,
 struct ssx3_scene_light_regions *regions,uint32_t handle,int32_t frame,int is_new,
 int allow_update,const float position[4],int *base_needed)
{
 int moved=0,refresh_base=is_new!=0;
 *base_needed=0;
 if(!is_new) {
  if(!allow_update)return 0;
  ssx3_scene_light_motion(position,entry->position,&moved,&refresh_base);
  if(!moved)return 0;
 }
 memcpy(entry->position,position,sizeof entry->position);
 int rebuild=0;
 if(!entry->region || entry->region->object_handle!=handle) {
  entry->region=ssx3_scene_light_region_select(regions,frame);
  if(!entry->region)return -1;
  if(ssx3_scene_light_profile_enabled()&&entry->region->object_handle!=UINT32_MAX)
   ++ssx3_scene_light_profile_current()->region_evictions;
  entry->region->object_handle=handle;rebuild=1;
 }
 entry->region->last_frame=frame;
 if(!rebuild && !ssx3_scene_light_region_contains(entry->region,entry->position))rebuild=1;
 if(ssx3_scene_light_profile_enabled()){
  struct ssx3_scene_light_profile *prof=ssx3_scene_light_profile_current();
  if(rebuild)++prof->region_rebuilds;else ++prof->region_reuses;
 }
 if(rebuild && !ssx3_scene_light_region_rebuild(entry->region,entry->position))return -1;
 *base_needed=refresh_base;
 return 1;
}
void ssx3_scene_light_cache_finish(struct ssx3_scene_light_cache_entry *entry,
 int base_needed,const struct ssx3_quadratic_lighting *base)
{
 if(base_needed)memcpy(&entry->base,base,sizeof entry->base);
 memcpy(&entry->result,&entry->base,sizeof entry->result);
 ssx3_scene_light_region_apply(&entry->result,entry->region,entry->position);
}
