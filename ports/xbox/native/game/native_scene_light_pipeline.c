#include "native_scene_light_pipeline.h"
#include <string.h>
/* 152810 → 152480. All live scene owners and the subject remain actor-owned
 * through this operation and until the eventual command snapshot. */
const struct ssx3_quadratic_lighting *ssx3_scene_light_pipeline_update(
 struct ssx3_scene_light_cache *cache,struct ssx3_scene_light_regions *regions,
 struct ssx3_scene_setting_world *world,struct ssx3_scene_setting_query *query,
 const struct ssx3_scene_light_subject *subject,const struct ssx3_patch_model *model,float scale,int32_t frame)
{
 int is_new;
 struct ssx3_scene_light_cache_entry *entry=
  ssx3_scene_light_cache_acquire(cache,subject->handle,frame,&is_new);
 if(!entry)return 0;
 int allow_update=(subject->flags & 0x1000u)!=0;
 if(!is_new && !allow_update)return &entry->result;
 float position[4];
 if(subject->pose) {
  float matrix[16];
  if(!ssx3_scene_pose_world_transform(subject,model,scale,0,matrix))return 0;
  memcpy(position,matrix+12,sizeof position);
 } else memcpy(position,subject->transform+12,sizeof position);
 int base_needed=0;
 int prepared=ssx3_scene_light_cache_prepare(entry,regions,subject->handle,frame,
  is_new,allow_update,position,&base_needed);
 if(prepared<0)return 0;
 if(!prepared)return &entry->result;
 const struct ssx3_quadratic_lighting *base=0;
 if(base_needed) {
  base=ssx3_scene_setting_world_base(world,query,position[0],position[1]);
  if(!base)return 0;
 }
 ssx3_scene_light_cache_finish(entry,base_needed,base);
 return &entry->result;
}
