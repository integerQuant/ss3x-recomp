#include <stdio.h>
#include "native_game_world_parent.h"
#include "native_scene_light_region.h"
#include <errno.h>
#include <string.h>
static void remember(struct ssx3_game_world_parent *p,int e)
{if(e&&!p->first_error)p->first_error=e;}
int ssx3_game_world_parent_construct(struct ssx3_game_world_parent *p,struct ssx3_render_world *render,
 struct ssx3_native_file_channel *files,int priority,const uint32_t counts[3],const uint32_t sizes[3],
 struct ssx3_scene_setting_world *settings)
{
 if(!p||p->constructed||!render||!files||!settings)return EINVAL;
 p->constructed=1;
 int e=ssx3_native_grid_actor_construct(&p->grid,render,files,priority,counts,sizes);if(e)return e;
 e=ssx3_grid_metadata_parent_open(&p->metadata,&p->grid.world,&p->grid.descriptor,NULL);
 p->metadata_open=1;if(e)return e;
 ssx3_scene_setting_actor_initialize(&p->settings,settings);
 return ssx3_grid_collision_cache_open(&p->collision);
}
int ssx3_game_world_map_process_construct(struct ssx3_game_world_map_process *m,struct ssx3_game_world_parent *p)
{
 if(!m||!p||!p->constructed||m->parent||p->map_process)return EINVAL;
 m->parent=p;p->map_process=m;return 0;
}
int ssx3_game_world_map_process_close(struct ssx3_game_world_map_process *m)
{
 if(!m)return EINVAL;
 if(m->script_borrowers)return EBUSY;
 if(m->parent&&m->parent->maps==&m->sections){
  if(!m->parent->closing)return EBUSY;
  m->parent->maps=NULL;m->parent->metadata.maps=NULL;
 }
 ssx3_world_section_maps_close(&m->sections);if(m->parent)m->parent->map_process=NULL;m->parent=NULL;return 0;
}
int ssx3_game_world_parent_load(struct ssx3_game_world_parent *p,struct ssx3_game_world_map_process *m,
 struct ssx3_scene_spatial_owner *spatial,struct ssx3_scene_light_regions *regions,
 struct ssx3_gameplay_cached_object **const *players,size_t player_count,const char *name,int32_t expiry)
{
 if(!p||!p->constructed||p->closing||!m||m->parent!=p||!spatial||!regions||!name||
    (player_count&&!players))return EINVAL;
 for(size_t i=0;i<player_count;i++)if(!players[i])return EINVAL;
 for(unsigned i=0;i<8;i++)if(regions->slots[i].query&&regions->slots[i].query->scene!=spatial)return EINVAL;
 if(p->spatial&&p->spatial!=spatial)return EBUSY;
 /* 1A2B80 invokes the actual 1A5100 unload before a new load. A native
  * pending retirement leaves all old borrows intact for the same retry. */
 if(p->grid.world.world||p->grid.descriptor.sections||p->grid.descriptor_path||p->grid.stream_path||p->grid.capacity.opened){
  int e=ssx3_game_world_parent_unload(p);if(e)return e;
 }
 p->spatial=spatial;p->maps=&m->sections;p->metadata.maps=&m->sections;
 p->invalidation.regions=regions;p->invalidation.player_caches=players;p->invalidation.player_count=player_count;
 if(!p->grid.parent_spatial){int e=ssx3_native_grid_actor_bind_parent(&p->grid,spatial,&p->collision);if(e)return e;}
 int e=ssx3_native_grid_actor_load(&p->grid,name,expiry,&p->settings,&p->invalidation,&p->backend);if(e)return e;
 if(!ssx3_grid_world_bind_metadata_parent(&p->grid.world,&p->metadata))return EINVAL;
 e=ssx3_grid_metadata_parent_resize(&p->metadata,p->grid.descriptor.section_count);if(e)return e;
 return ssx3_scene_setting_actor_resize(&p->settings,p->grid.descriptor.section_count)?0:ENOMEM;
}
int ssx3_game_world_parent_tick(struct ssx3_game_world_parent *p,int32_t tick,int32_t elapsed)
{return p&&!p->closing?ssx3_native_grid_actor_tick(&p->grid,tick,elapsed):EINVAL;}
int ssx3_game_world_parent_unload(struct ssx3_game_world_parent *p)
{
 if(!p||!p->constructed)return EINVAL;
 int e=ssx3_native_grid_actor_unload(&p->grid);
 if(e&&p->grid.last_consumed_error)remember(p,e);
 if(e)return e;
 if(p->first_error){e=p->first_error;p->first_error=0;return e;}return 0;
}
int ssx3_game_world_parent_begin_close(struct ssx3_game_world_parent *p)
{if(!p||!p->constructed)return EINVAL;p->closing=1;return 0;}
int ssx3_game_world_parent_close(struct ssx3_game_world_parent *p)
{
 if(!p)return EINVAL;if(!p->constructed)return 0;p->closing=1;if(p->map_process)return EBUSY;
 int e=ssx3_native_grid_actor_close(&p->grid);
 if(e&&p->grid.last_consumed_error)remember(p,e);
 if(e&&p->grid.process){static unsigned reports;if(reports++<32)fprintf(stderr,"WORLD_PARENT_CLOSE_FAILURE stage=grid error=%d consumed=%d\n",e,p->grid.last_consumed_error);return e;}remember(p,e);
 if(p->metadata_open){e=ssx3_grid_metadata_parent_close(&p->metadata);if(e)return e;p->metadata_open=0;}
 ssx3_scene_setting_actor_close(&p->settings);
 e=ssx3_grid_collision_cache_close(&p->collision);if(e)return e;
 e=p->first_error;memset(p,0,sizeof *p);return e;
}
