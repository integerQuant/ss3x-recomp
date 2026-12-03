#include "native_grid_actor.h"
#include <errno.h>
#include <stdio.h>
#include "native_world_resource_slots.h"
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
 if(!a||!a->process||a->world.world||a->stream_pacing.process)return EINVAL;
 return ssx3_grid_stream_pacing_open(&a->stream_pacing,process);
}
int ssx3_native_grid_actor_bind_parent(struct ssx3_native_grid_actor *a,
 struct ssx3_scene_spatial_owner *spatial,struct ssx3_grid_collision_cache *cache)
{
 if(!a||!a->process||!spatial||!cache||a->parent_spatial||a->collision_cache||a->world.world)return EINVAL;
 a->parent_spatial=spatial;a->collision_cache=cache;return 0;
}
int ssx3_native_grid_actor_load(struct ssx3_native_grid_actor *a,const char *name,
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
int ssx3_native_grid_actor_tick(struct ssx3_native_grid_actor *a,int32_t tick,int32_t elapsed)
{
 if(!a||!a->sections.scheduler)return EINVAL;
 return ssx3_grid_actor_tick(&a->sections,tick,elapsed);
}
static int unload_actor(struct ssx3_native_grid_actor *a,int keep_stream)
{
 if(!a)return EINVAL;a->last_consumed_error=0;
 if(a->world.world){
  int retired_error=0;
  int consumed=keep_stream?ssx3_grid_world_unload(&a->world,&a->construction_stream,
    &a->construction_scratch,&retired_error):ssx3_grid_world_close(&a->world,&retired_error);
  if(!consumed){
   struct ssx3_grid_world *w=&a->world;struct ssx3_world_resource_uses *u=w->cleanup_uses?w->cleanup_uses:(w->close_group<w->group_count?&w->groups[w->close_group]:NULL);
   const struct ssx3_world_resource_use *last=u?ssx3_world_uses_last(u):NULL;
   static size_t prior_group=SIZE_MAX,prior_category=SIZE_MAX;static int prior_kind=-2,prior_index=-2;
   int kind=last?last->kind:-1,index=last?last->index:-1;
   if(prior_group!=w->close_group||prior_category!=w->close_category||prior_kind!=kind||prior_index!=index){
    prior_group=w->close_group;prior_category=w->close_category;prior_kind=kind;prior_index=index;
    fprintf(stderr,"GRID_WORLD_CLOSE_FAILURE error=%d group=%zu/%zu category=%zu/%zu resource_kind=%d resource_index=%d collection=%d cleanup=%d stream_request=%d stream_group=%zu source_error=%d danger=%u\n",retired_error?retired_error:EAGAIN,w->close_group,w->group_count,w->close_category,w->category_count,kind,index,last?last->collection:-1,w->cleanup_uses!=NULL,w->stream_request!=NULL,w->stream_group,w->source_error,w->danger_frame_borrowers);
   }return retired_error?retired_error:EAGAIN;}
  if(retired_error&&!a->close_error)a->close_error=retired_error;
 }
 if(a->sections.scheduler){int e=ssx3_grid_sections_close(&a->sections);if(e)return e;}
 if(a->scheduler.world){int e=ssx3_grid_scheduler_close(&a->scheduler);if(e)return e;}
 for(unsigned i=0;i<255;i++){int e=ssx3_grid_capacity_close_section(&a->capacity,i);if(e)return e;}
 {int e=ssx3_grid_capacity_close(&a->capacity);if(e)return e;}
 if(a->descriptor_file.bytes||a->descriptor_file.file)
  if(!ssx3_ui_file_close(&a->descriptor_file,a->files,a->file_priority))return EIO;
 free(a->descriptor_path);a->descriptor_path=NULL;free(a->stream_path);a->stream_path=NULL;
 ssx3_grid_descriptor_close(&a->descriptor);a->backend=NULL;
 if(a->close_error){int e=a->close_error;a->close_error=0;a->last_consumed_error=e;return e;}
 return 0;
}
int ssx3_native_grid_actor_unload(struct ssx3_native_grid_actor *a)
{return unload_actor(a,1);}
int ssx3_native_grid_actor_close(struct ssx3_native_grid_actor *a)
{
 if(!a)return EINVAL;
 if(!a->parent_spatial&&a->world.spatial.query_owners)return EBUSY;
 int e=unload_actor(a,0);if(e)return e;
 if(a->construction_stream){
  struct ssx3_native_file_result result={0};
  e=ssx3_native_strm_close(&a->construction_stream,&result);
  if(e&&a->construction_stream)return e;
 }
 free(a->construction_scratch);a->construction_scratch=NULL;
 if(a->stream_pacing.process){int pacing_error=ssx3_grid_stream_pacing_close(&a->stream_pacing);if(pacing_error)return pacing_error;}
 memset(a,0,sizeof *a);return e;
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
