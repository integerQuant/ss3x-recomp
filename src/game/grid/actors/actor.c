#include "grid/actors/actor.h"
#include <errno.h>
#include <stdio.h>
#include "scene/assets/world_resource_slots.h"
#include <stdlib.h>
#include <string.h>
static char *asset_path(const char *name,const char suffix[5])
{
 size_t n=strlen(name);if(n>SIZE_MAX-6)return NULL;
 char *p=malloc(n+6);if(!p)return NULL;
 p[0]='|';memcpy(p+1,name,n);memcpy(p+1+n,suffix,5);return p;
}
int ssx3_native_grid_actor_construct(struct ssx3_native_grid_actor *a,
 struct ssx3_render_world *process,struct ssx3_native_file_channel *files,int priority,
 const uint32_t counts[3],const uint32_t sizes[3])
{
 if(!a||!process||!files||!counts||!sizes||a->process)return EINVAL;
 a->process=process;a->files=files;a->file_priority=priority;
 memcpy(a->pool_counts,counts,sizeof a->pool_counts);memcpy(a->pool_sizes,sizes,sizeof a->pool_sizes);
 const struct ssx3_native_strm_route route={.mask=0,.value=0,.target=1};
 int e=ssx3_native_strm_open(&a->construction_stream,files,0x56074,2,&route,1,1);
 if(e)return e;
 a->construction_scratch=malloc(0x14000);if(!a->construction_scratch)return ENOMEM;
 return 0;
}
int ssx3_native_grid_actor_bind_stream_clock(struct ssx3_native_grid_actor *a,struct ssx3_native_game_process_context *process)
{
 if(!a||!a->process||a->close_stage||a->world.world||a->stream_pacing.process)return EINVAL;
 return ssx3_grid_stream_pacing_open(&a->stream_pacing,process);
}
int ssx3_native_grid_actor_bind_parent(struct ssx3_native_grid_actor *a,
 struct ssx3_scene_spatial_owner *spatial,struct ssx3_grid_collision_cache *cache)
{
 if(!a||!a->process||a->close_stage||!spatial||!cache||a->parent_spatial||a->collision_cache||a->world.world)return EINVAL;
 a->parent_spatial=spatial;a->collision_cache=cache;return 0;
}
static int load_actor(struct ssx3_native_grid_actor *a,const char *name,
 int32_t expiration_ticks,struct ssx3_scene_setting_actor *settings,
 const struct ssx3_grid_invalidation *invalidation,struct ssx3_grid_backend_context *backend)
{
 if(!a||!a->process||!a->files||!a->construction_stream||!a->construction_scratch||
    !a->stream_pacing.process||!name||!settings||!invalidation||!backend||a->world.world||a->descriptor.sections||a->descriptor_path||a->stream_path||
    a->descriptor_file.bytes||a->descriptor_file.file)return EINVAL;
 int e=0;
 a->descriptor_path=asset_path(name,".xdb");if(!a->descriptor_path)return ENOMEM;
 if(!ssx3_ui_raw_file_load(&a->descriptor_file,a->files,a->descriptor_path,a->file_priority))return EIO;
 if(!ssx3_grid_descriptor_decode(&a->descriptor,a->descriptor_file.bytes,a->descriptor_file.size))return EINVAL;
 /* 1A46A0 -> 1A3F30 reads the live process pool cells after the XDB. */
 e=ssx3_grid_capacity_open(&a->capacity,a->process_pool_counts?a->process_pool_counts:a->pool_counts,
  a->process_pool_sizes?a->process_pool_sizes:a->pool_sizes);if(e)return e;
 if(!(a->parent_spatial?ssx3_grid_world_open_descriptor_spatial(&a->world,a->process,&a->descriptor,a->parent_spatial):
      ssx3_grid_world_open_descriptor(&a->world,a->process,&a->descriptor)))return a->world.source_error?a->world.source_error:ENOMEM;
 if(a->collision_cache&&!ssx3_grid_world_bind_collision_cache(&a->world,a->collision_cache))return EINVAL;
 a->world.stream_pacing=&a->stream_pacing;
 a->world.capacity=&a->capacity;
 if(!ssx3_grid_world_bind_settings(&a->world,settings))return EINVAL;
 ssx3_grid_backend_context_initialize(backend);a->backend=backend;
 if(!ssx3_grid_world_bind_backend(&a->world,backend))return EINVAL;
 a->world.stream=a->construction_stream;a->construction_stream=NULL;
 a->world.stream_scratch=a->construction_scratch;a->construction_scratch=NULL;
 a->world.stream_load=calloc(1,sizeof *a->world.stream_load);if(!a->world.stream_load)return ENOMEM;
 a->stream_path=asset_path(name,".xsb");if(!a->stream_path)return ENOMEM;
 e=ssx3_grid_scheduler_open(&a->scheduler,&a->world,&a->descriptor,a->stream_path,expiration_ticks,(uint16_t)a->descriptor.shared_counts[9]);
 if(e)return e;
 e=ssx3_grid_sections_open(&a->sections,&a->scheduler);if(e)return e;
 return ssx3_grid_sections_bind_invalidation(&a->sections,invalidation);
}
int ssx3_native_grid_actor_load(struct ssx3_native_grid_actor *a,const char *name,int32_t expiration_ticks,
 struct ssx3_scene_setting_actor *settings,const struct ssx3_grid_invalidation *invalidation,struct ssx3_grid_backend_context *backend)
{
 if(!a)return EINVAL;if(a->close_stage)return EBUSY;if(a->load_error)return a->load_error;
 int error=load_actor(a,name,expiration_ticks,settings,invalidation,backend);
 if(error&&(a->descriptor_path||a->descriptor_file.file||a->descriptor.sections||a->world.world||a->capacity.opened)&&!a->load_error)a->load_error=error;
 return error;
}
int ssx3_native_grid_actor_tick(struct ssx3_native_grid_actor *a,int32_t tick,int32_t elapsed)
{
 if(!a||!a->sections.scheduler)return EINVAL;
 return ssx3_grid_actor_tick(&a->sections,tick,elapsed);
}
static void actor_result(struct ssx3_native_grid_actor *a,const struct ssx3_grid_retirement_outcome *child)
{
 if(child->operation_error&&!a->operation_error)a->operation_error=child->operation_error;
 if(child->cleanup_error&&!a->close_error)a->close_error=child->cleanup_error;
}
static int unload_actor(struct ssx3_native_grid_actor *a,int keep_stream,struct ssx3_grid_retirement_outcome *out)
{
 if(a->load_error&&!a->operation_error)a->operation_error=a->load_error;
 if(a->world.world){struct ssx3_grid_retirement_outcome child={0};
  int error=keep_stream?ssx3_grid_world_unload_continue(&a->world,&a->construction_stream,&a->construction_scratch,&child):ssx3_grid_world_close_continue(&a->world,&child);
  actor_result(a,&child);if(!child.completed)return error?error:EBUSY;
 }
 if(a->sections.scheduler){int error=ssx3_grid_sections_close(&a->sections);if(error)return error;}
 if(a->scheduler.world){int error=ssx3_grid_scheduler_close(&a->scheduler);if(error)return error;}
 for(unsigned i=0;i<255;i++){int error=ssx3_grid_capacity_close_section(&a->capacity,i);if(error)return error;}
 {int error=ssx3_grid_capacity_close(&a->capacity);if(error)return error;}
 if(a->descriptor_file.cleanup_error&&!a->close_error)a->close_error=a->descriptor_file.cleanup_error;
 if(a->descriptor_file.bytes||a->descriptor_file.file){int closed=ssx3_ui_file_close(&a->descriptor_file,a->files,a->file_priority);
  if(a->descriptor_file.cleanup_error&&!a->close_error)a->close_error=a->descriptor_file.cleanup_error;
  if(!closed)return a->descriptor_file.result.native_error?a->descriptor_file.result.native_error:EBUSY;
 }
 memset(&a->descriptor_file,0,sizeof a->descriptor_file);
 free(a->descriptor_path);a->descriptor_path=NULL;free(a->stream_path);a->stream_path=NULL;
 ssx3_grid_descriptor_close(&a->descriptor);a->backend=NULL;
 out->operation_error=a->operation_error;out->cleanup_error=a->close_error;out->completed=1;
 a->load_error=a->operation_error=a->close_error=0;a->last_consumed_error=out->cleanup_error;return out->cleanup_error;
}
int ssx3_native_grid_actor_unload_continue(struct ssx3_native_grid_actor *a,struct ssx3_grid_retirement_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_grid_retirement_outcome){0};if(!a)return EINVAL;
 out->operation_error=a->operation_error?a->operation_error:a->load_error;out->cleanup_error=a->close_error;if(a->close_stage)return EBUSY;
 int error=unload_actor(a,1,out);
 if(!out->completed){out->operation_error=a->operation_error;out->cleanup_error=a->close_error;}return error;
}
int ssx3_native_grid_actor_unload(struct ssx3_native_grid_actor *a)
{
 struct ssx3_grid_retirement_outcome out={0};int error=ssx3_native_grid_actor_unload_continue(a,&out);
 return out.operation_error?out.operation_error:error;
}
int ssx3_native_grid_actor_close_continue(struct ssx3_native_grid_actor *a,struct ssx3_grid_retirement_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_grid_retirement_outcome){0};if(!a)return EINVAL;
 out->operation_error=a->operation_error?a->operation_error:a->load_error;out->cleanup_error=a->close_error;
 if(!a->process){out->completed=1;return out->cleanup_error;}
 if(!a->parent_spatial&&a->world.spatial.query_owners)return EBUSY;
 int error=0;
 if(!a->close_stage){struct ssx3_grid_retirement_outcome child={0};error=unload_actor(a,0,&child);actor_result(a,&child);
  if(!child.completed)goto pending;a->close_stage=1;
 }
 if(a->construction_stream){struct ssx3_native_file_result result={0};struct ssx3_native_strm_retirement child={0};
  error=ssx3_native_strm_close_continue(&a->construction_stream,&result,&child);
  if(child.operation_error&&!a->operation_error)a->operation_error=child.operation_error;
  if(child.cleanup_error&&!a->close_error)a->close_error=child.cleanup_error;
  if(!child.completed){if(child.pending_io){bool joined=false;int e=ssx3_native_strm_join_cleanup(a->construction_stream,&joined);if(e)error=e;}goto pending;}
 }
 free(a->construction_scratch);a->construction_scratch=NULL;
 if(a->stream_pacing.process){error=ssx3_grid_stream_pacing_close(&a->stream_pacing);if(error)goto pending;}
 out->operation_error=a->operation_error;out->cleanup_error=a->close_error;out->completed=1;
 memset(a,0,sizeof *a);return out->cleanup_error;
pending:out->operation_error=a->operation_error;out->cleanup_error=a->close_error;return error?error:EBUSY;
}
int ssx3_native_grid_actor_close(struct ssx3_native_grid_actor *a)
{
 struct ssx3_grid_retirement_outcome out={0};int error=ssx3_native_grid_actor_close_continue(a,&out);
 return out.operation_error?out.operation_error:error;
}

/* The Source traversal visits each loaded section in descriptor order and each
 * kind-3 slot in index order. A missing collection or slot is a real empty
 * entry; a broken native backing is an error after any earlier stores. */
int ssx3_native_grid_actor_activate_objects(struct ssx3_native_grid_actor *a)
{
 if(!a||!a->sections.sections||a->sections.scheduler!=&a->scheduler||
    a->scheduler.descriptor!=&a->descriptor||!a->descriptor.sections||
    !a->world.categories||a->world.closing)return EINVAL;
 for(size_t section=0;section<a->descriptor.section_count;section++){
  uint32_t state=a->sections.sections[section].state;
  if(state!=5&&state!=6)continue;
  int count=a->descriptor.sections[section].resource_counts[3];
  if(count<=0)continue;
  if(section>=a->world.category_count)return ENODATA;
  struct ssx3_world_resource_collection *c=a->world.categories[section];
  if(!c)continue;
  if(c->count[3]<(size_t)count||!c->slots[3])return ENODATA;
  for(int i=0;i<count;i++){
   struct ssx3_grid_object *o=c->slots[3][i].object;
   if(!o)continue;
   uint32_t high=o->draw.lighting_subject.flags&0xffff0000u;
   uint32_t bits=high|0x20000u;
   uint32_t flags=high|(bits>>16)|((bits&0x80000000u)?0xffff0000u:0u);
   o->draw.lighting_subject.flags=flags;
   o->spatial.kind=flags;
  }
 }
 return 0;
}
