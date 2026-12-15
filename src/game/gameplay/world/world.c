#include <stdio.h>
#include "gameplay/world/world.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include "scene/lighting/palette_file.h"
#include <errno.h>
#include <string.h>
#include <limits.h>
struct spatial_publish_call {struct ssx3_gameplay_world *world;struct ssx3_render_world *render;int error,published;};
static void publish_spatial_source(void *argument)
{
 struct spatial_publish_call *call=argument;
 if(call->render->scene_spatial){call->error=EINVAL;return;}
 call->render->scene_spatial=&call->world->spatial;call->published=1;
}
int ssx3_gameplay_world_construct_parent(struct ssx3_gameplay_world *w,struct ssx3_render_world *render,
 struct ssx3_native_file_channel *files,int priority,const uint32_t counts[3],const uint32_t sizes[3],
 struct ssx3_scene_setting_world *settings)
{
 if(!w||w->constructing||!render||!settings)return EINVAL;
 struct spatial_publish_call call={.world=w,.render=render};int native=0;
 int joined=1;
 if(render->renderer)joined=ssx3_renderer_source_call(render->renderer,publish_spatial_source,&call,&native);
 else publish_spatial_source(&call);
 if(call.published){w->constructing=1;w->render=render;}
 if(!joined)return native?native:EIO;
 if(call.error)return call.error;
 if(!call.published)return EIO;
 return ssx3_game_world_parent_construct(&w->parent,render,files,priority,counts,sizes,settings);
}
int ssx3_gameplay_world_construct_lights(struct ssx3_gameplay_world *w,struct ssx3_scene_setting_world *settings)
{
 if(!w||!w->constructing||!w->parent.constructed||!w->render||!settings)return EINVAL;
 if(w->closing||w->lights_constructed)return EBUSY;
 w->lights_constructed=1;w->light_settings=settings;
 ssx3_scene_light_regions_initialize(&w->light_regions,&w->spatial);
 ssx3_scene_light_cache_initialize(&w->light_cache,w->render->zero_vector);
 ssx3_scene_setting_query_initialize(&w->light_query,&settings->default_name);
 int e=ssx3_scene_setting_world_bind_query(settings,&w->light_query_link,&w->light_query.current.elapsed_distance);
 if(e)return e;
 for(unsigned i=0;i<8;i++)if(!w->light_regions.slots[i].query)return ENOMEM;
 return 0;
}
int ssx3_gameplay_world_construct_lights_for_nash(struct ssx3_gameplay_world *w,
 struct ssx3_scene_setting_world *settings,struct ssx3_player_world_owner *nash)
{
 if(!nash||!w||w->light_nash)return EINVAL;
 /* 152380 retains the preexisting Nash through its lighting lifetime. */
 w->light_nash=nash;
 return ssx3_gameplay_world_construct_lights(w,settings);
}
int ssx3_gameplay_world_construct_maps(struct ssx3_gameplay_world *w)
{
 if(!w||!w->constructing||!w->lights_constructed||w->closing)return EINVAL;
 return ssx3_game_world_map_process_construct(&w->maps,&w->parent);
}
int ssx3_gameplay_world_construct(struct ssx3_gameplay_world *w,struct ssx3_render_world *render,
 struct ssx3_native_file_channel *files,int priority,const uint32_t counts[3],const uint32_t sizes[3],
 struct ssx3_scene_setting_world *settings)
{
 int e=ssx3_gameplay_world_construct_parent(w,render,files,priority,counts,sizes,settings);if(e)return e;
 e=ssx3_gameplay_world_construct_lights(w,settings);if(e)return e;
 return ssx3_gameplay_world_construct_maps(w);
}
int ssx3_gameplay_world_load(struct ssx3_gameplay_world *w,
 struct ssx3_gameplay_cached_object **const *players,size_t player_count,const char *name,int32_t expiration)
{
 if(!w||!w->constructing||!w->lights_constructed||w->closing)return EINVAL;
 return ssx3_game_world_parent_load(&w->parent,&w->maps,&w->spatial,&w->light_regions,players,player_count,name,expiration);
}
int ssx3_gameplay_world_tick(struct ssx3_gameplay_world *w,int32_t tick,int32_t elapsed)
{return w&&w->constructing&&!w->closing?ssx3_game_world_parent_tick(&w->parent,tick,elapsed):EINVAL;}
int ssx3_gameplay_world_bind_palette(struct ssx3_gameplay_world *w,struct ssx3_scene_light_palette_file *owner)
{
 if(!w||!owner||!w->constructing||!w->lights_constructed||!w->light_settings)return EINVAL;
 if(w->closing)return EBUSY;
 if(!owner->asset.opened)return ENODATA;
 if(w->palette_owner){
  if(w->palette_owner!=owner||w->light_settings->palette!=&owner->asset.palette)return EBUSY;
  return 0;
 }
 if(w->light_settings->palette)return EBUSY;
 if(owner->world_borrowers==SIZE_MAX)return EOVERFLOW;
 ++owner->world_borrowers;
 w->palette_owner=owner;
 w->light_settings->palette=&owner->asset.palette;
 return 0;
}
int ssx3_gameplay_world_close_diagnostic(int error,const struct ssx3_grid_retirement_outcome *out)
{
 if(out->operation_error)return out->operation_error;
 if(out->cleanup_error)return out->cleanup_error;
 if(out->completed)return error;
 if(error==EAGAIN)return 0;
 return error?error:EBUSY;
}
static int close_world(struct ssx3_gameplay_world *w,struct ssx3_grid_retirement_outcome *out)
{
 if(!w)return EINVAL;if(!w->constructing){out->completed=1;return 0;}
 if(w->cc370_owner)return EBUSY;
 if(w->palette_owner&&(!w->light_settings||w->light_settings->palette!=&w->palette_owner->asset.palette||
    !w->palette_owner->world_borrowers))return EINVAL;
 if(w->frame_draw_borrowers||w->tail_effect_borrowers||w->effect_groups_borrowers||w->actor_registry_borrowers||w->player_borrowers||w->avalanche_borrowers||w->contact_cache_borrowers||w->view_borrowers||w->effect_setting_borrowers||w->course_trigger_borrowers||w->sky_borrowers||w->course_borrowers){static unsigned reports;if(reports++<32)fprintf(stderr,"WORLD_CLOSE_FAILURE stage=borrowers frame=%u tail=%u effects=%u actors=%u player=%u avalanche=%u contact=%u view=%u setting=%u trigger=%u sky=%u course=%u\n",w->frame_draw_borrowers,w->tail_effect_borrowers,w->effect_groups_borrowers,w->actor_registry_borrowers,w->player_borrowers,w->avalanche_borrowers,w->contact_cache_borrowers,w->view_borrowers,w->effect_setting_borrowers,w->course_trigger_borrowers,w->sky_borrowers,w->course_borrowers);return EBUSY;}
 w->closing=1;
 if(w->parent.constructed)ssx3_game_world_parent_begin_close(&w->parent);
 if(w->maps.parent){int e=ssx3_game_world_map_process_close(&w->maps);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"WORLD_CLOSE_FAILURE stage=maps error=%d\n",e);return e;}}
 /* CC861 precedes CC878: 151DE0/151980 release lighting queries before
  * 1A28B0 tears down the world. This also unwinds partial query allocation. */
 if(w->lights_constructed){
  ssx3_scene_setting_world_unbind_query(&w->light_query_link);
  ssx3_scene_light_regions_close(&w->light_regions);w->lights_constructed=0;
 }
 if(w->parent.constructed){struct ssx3_grid_retirement_outcome child={0};int e=ssx3_game_world_parent_close_continue(&w->parent,&child);
  if(child.operation_error&&!w->operation_error)w->operation_error=child.operation_error;
  if(child.cleanup_error&&!w->first_error)w->first_error=child.cleanup_error;
  if(!child.completed){
   int failure=ssx3_gameplay_world_close_diagnostic(e,&child);
   if(failure){static unsigned reports;if(reports++<32)fprintf(stderr,"WORLD_CLOSE_FAILURE stage=parent error=%d\n",failure);}
   return e?e:EBUSY;
  }}
 if(w->render&&w->render->scene_spatial!=&w->spatial)return EINVAL;
 if(!ssx3_grid_spatial_owner_close(&w->spatial)){static unsigned reports;if(reports++<32)fprintf(stderr,"WORLD_CLOSE_FAILURE stage=spatial error=%d\n",EBUSY);return EBUSY;}
 if(w->palette_owner){
  w->light_settings->palette=NULL;
  --w->palette_owner->world_borrowers;w->palette_owner=NULL;
 }
 if(w->render)w->render->scene_spatial=NULL;
 out->operation_error=w->operation_error;out->cleanup_error=w->first_error;out->completed=1;memset(w,0,sizeof *w);return out->cleanup_error;
}
int ssx3_gameplay_world_close_continue(struct ssx3_gameplay_world *w,struct ssx3_grid_retirement_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_grid_retirement_outcome){0};int error=close_world(w,out);
 if(!out->completed&&w){out->operation_error=w->operation_error;out->cleanup_error=w->first_error;}return error;
}
int ssx3_gameplay_world_close(struct ssx3_gameplay_world *w)
{
 struct ssx3_grid_retirement_outcome out={0};int error=ssx3_gameplay_world_close_continue(w,&out);return out.operation_error?out.operation_error:error;
}
int ssx3_gameplay_world_acquire_player(struct ssx3_gameplay_world *w)
{
 if(!w||!w->constructing||!w->lights_constructed||!w->render)return EINVAL;
 if(w->closing)return EBUSY;if(w->player_borrowers==UINT_MAX)return EOVERFLOW;
 ++w->player_borrowers;return 0;
}
int ssx3_gameplay_world_release_player(struct ssx3_gameplay_world *w)
{if(!w||!w->player_borrowers)return EINVAL;--w->player_borrowers;return 0;}

int ssx3_gameplay_world_acquire_avalanche(struct ssx3_gameplay_world *w)
{
 if(!w||!w->constructing||!w->lights_constructed||!w->render)return EINVAL;
 if(w->closing)return EBUSY;if(w->avalanche_borrowers==UINT_MAX)return EOVERFLOW;
 ++w->avalanche_borrowers;return 0;
}
int ssx3_gameplay_world_release_avalanche(struct ssx3_gameplay_world *w)
{if(!w||!w->avalanche_borrowers)return EINVAL;--w->avalanche_borrowers;return 0;}
