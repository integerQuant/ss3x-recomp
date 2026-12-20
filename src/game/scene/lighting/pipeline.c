#include "scene/lighting/pipeline.h"
#include "platform/common/frame_profile.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static _Thread_local int lighting_profile_state=-1;
static _Thread_local struct ssx3_scene_light_profile lighting_profile_counters;
int ssx3_scene_light_profile_enabled(void)
{
 if(lighting_profile_state<0){
  int saved=errno;const char *value=getenv("SSX3_PROFILE_LIGHTING");
  lighting_profile_state=value&&!strcmp(value,"1");errno=saved;
 }
 return lighting_profile_state;
}
struct ssx3_scene_light_profile *ssx3_scene_light_profile_current(void)
{return &lighting_profile_counters;}
void ssx3_scene_light_profile_report(uint32_t cycle)
{
 if(!ssx3_scene_light_profile_enabled())return;
 struct ssx3_scene_light_profile *p=&lighting_profile_counters;
 if(!p->pipeline_calls&&!p->select4_calls&&!p->select8_calls)return;
 uint64_t now=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
 ssx3_frame_profile_write("NATIVE_LIGHTING_CPU cycle=%u monotonic_ns=%llu calls=%llu wall_ns=%llu cpu_ns=%llu failures=%llu cache_hits=%llu cache_misses=%llu cache_evictions=%llu static_reuses=%llu unmoved_reuses=%llu updates=%llu base_refreshes=%llu region_reuses=%llu region_rebuilds=%llu region_evictions=%llu select4_calls=%llu select4_items=%llu select4_candidates=%llu select4_selected=%llu select4_wall_ns=%llu select8_calls=%llu select8_items=%llu select8_candidates=%llu select8_selected=%llu select8_wall_ns=%llu\n",
  cycle,(unsigned long long)now,(unsigned long long)p->pipeline_calls,
  (unsigned long long)p->pipeline_wall_ns,(unsigned long long)p->pipeline_cpu_ns,
  (unsigned long long)p->pipeline_failures,(unsigned long long)p->cache_hits,
  (unsigned long long)p->cache_misses,(unsigned long long)p->cache_evictions,
  (unsigned long long)p->static_reuses,(unsigned long long)p->unmoved_reuses,
  (unsigned long long)p->updates,(unsigned long long)p->base_refreshes,
  (unsigned long long)p->region_reuses,(unsigned long long)p->region_rebuilds,
  (unsigned long long)p->region_evictions,(unsigned long long)p->select4_calls,
  (unsigned long long)p->select4_items,(unsigned long long)p->select4_candidates,
  (unsigned long long)p->select4_selected,(unsigned long long)p->select4_wall_ns,
  (unsigned long long)p->select8_calls,(unsigned long long)p->select8_items,
  (unsigned long long)p->select8_candidates,(unsigned long long)p->select8_selected,
  (unsigned long long)p->select8_wall_ns);
 memset(p,0,sizeof *p);
}
static const struct ssx3_quadratic_lighting *pipeline_update_inner(
 struct ssx3_scene_light_cache *cache,struct ssx3_scene_light_regions *regions,
 struct ssx3_scene_setting_world *world,struct ssx3_scene_setting_query *query,
 const struct ssx3_scene_light_subject *subject,const struct ssx3_patch_model *model,float scale,int32_t frame,
 struct ssx3_scene_light_profile *prof)
{
 int is_new;
 struct ssx3_scene_light_cache_entry *entry=
  ssx3_scene_light_cache_acquire(cache,subject->handle,frame,&is_new);
 if(!entry){if(prof)++prof->pipeline_failures;return 0;}
 if(prof){if(is_new)++prof->cache_misses;else ++prof->cache_hits;}
 int allow_update=(subject->flags & 0x1000u)!=0;
 if(!is_new && !allow_update){if(prof)++prof->static_reuses;return &entry->result;}
 float position[4];
 if(subject->pose) {
  float matrix[16];
  if(!ssx3_scene_pose_world_transform(subject,model,scale,0,matrix)){if(prof)++prof->pipeline_failures;return 0;}
  memcpy(position,matrix+12,sizeof position);
 } else memcpy(position,subject->transform+12,sizeof position);
 int base_needed=0;
 int prepared=ssx3_scene_light_cache_prepare(entry,regions,subject->handle,frame,
  is_new,allow_update,position,&base_needed);
 if(prepared<0){if(prof)++prof->pipeline_failures;return 0;}
 if(!prepared){if(prof)++prof->unmoved_reuses;return &entry->result;}
 const struct ssx3_quadratic_lighting *base=0;
 if(base_needed) {
  if(prof)++prof->base_refreshes;
  base=ssx3_scene_setting_world_base(world,query,position[0],position[1]);
  if(!base){if(prof)++prof->pipeline_failures;return 0;}
 }
 ssx3_scene_light_cache_finish(entry,base_needed,base);
 if(prof)++prof->updates;
 return &entry->result;
}
const struct ssx3_quadratic_lighting *ssx3_scene_light_pipeline_update(
 struct ssx3_scene_light_cache *cache,struct ssx3_scene_light_regions *regions,
 struct ssx3_scene_setting_world *world,struct ssx3_scene_setting_query *query,
 const struct ssx3_scene_light_subject *subject,const struct ssx3_patch_model *model,float scale,int32_t frame)
{
 if(!ssx3_scene_light_profile_enabled())
  return pipeline_update_inner(cache,regions,world,query,subject,model,scale,frame,NULL);
 struct ssx3_scene_light_profile *prof=&lighting_profile_counters;
 ++prof->pipeline_calls;
 uint64_t wall0=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
 uint64_t cpu0=ssx3_frame_profile_clock(CLOCK_THREAD_CPUTIME_ID);
 const struct ssx3_quadratic_lighting *result=
  pipeline_update_inner(cache,regions,world,query,subject,model,scale,frame,prof);
 uint64_t wall1=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
 uint64_t cpu1=ssx3_frame_profile_clock(CLOCK_THREAD_CPUTIME_ID);
 prof->pipeline_wall_ns=ssx3_frame_profile_sum(prof->pipeline_wall_ns,ssx3_frame_profile_delta(wall0,wall1));
 prof->pipeline_cpu_ns=ssx3_frame_profile_sum(prof->pipeline_cpu_ns,ssx3_frame_profile_delta(cpu0,cpu1));
 return result;
}
