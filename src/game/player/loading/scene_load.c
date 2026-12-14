#include "player/loading/scene_load.h"
#include "player/loading/load_list.h"
#include "frontend/riders/character_process.h"
#include <limits.h>
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_lifetime.h"
#include <errno.h>
#include <string.h>
#include <stdio.h>
int ssx3_player_scene_load_begin(struct ssx3_player_scene_load *o,struct ssx3_character_process *characters,
 unsigned player,struct ssx3_native_file_channel *files,struct ssx3_renderer *renderer,
 struct ssx3_texture_registry *registry,struct ssx3_player_shadow *shadow,
 const int32_t environment[10],const float zero_vector[4])
{
 if(!o||o->characters||o->cancel.active||!characters||!files||!renderer||!registry||!shadow||!environment||!zero_vector)return EINVAL;
 if(!characters->catalog||!characters->catalog->loaded)return ENODATA;
 if(characters->catalog->borrowers==UINT_MAX)return EOVERFLOW;
 ++characters->catalog->borrowers;
 o->characters=characters;o->files=files;o->renderer=renderer;o->registry=registry;
 o->shadow=shadow;o->environment=environment;o->zero_vector=zero_vector;o->player=player;o->partial_texture=-1;
 if(!ssx3_menu_mesh_scene_construct(&o->scene))return o->failure=ENOMEM;
 if(o->initial_scale_pending){memcpy(o->scene->scale,o->initial_scale,sizeof o->initial_scale);o->initial_scale_pending=0;}
 o->stage=1;return 0;
}
int ssx3_player_scene_load_prepare(struct ssx3_player_scene_load *o)
{
 if(!o||!o->characters||!o->scene||o->stage!=1)return EINVAL;
 if(o->cancel.active)return EBUSY;
 if(o->failure)return o->failure;
 struct ssx3_player_load_list list={0};int error=ssx3_player_load_list_open(&list,o->characters,o->player);
 if(error)return o->failure=error;
 if(!error&&!ssx3_menu_mesh_scene_initialize_groups_capacity(o->scene,list.count+1,1))error=ENOMEM;
 if(!error)error=ssx3_player_asset_paths_prepare(&o->assets,&list);
 ssx3_player_load_list_close(&list);
 if(error)return o->failure=error;
 o->stage=2;return 0;
}
int ssx3_player_scene_load_open(struct ssx3_player_scene_load *o,struct ssx3_character_process *characters,
 unsigned player,struct ssx3_native_file_channel *files,struct ssx3_renderer *renderer,
 struct ssx3_texture_registry *registry,struct ssx3_player_shadow *shadow,
 const int32_t environment[10],const float zero_vector[4])
{
 int error=ssx3_player_scene_load_begin(o,characters,player,files,renderer,registry,
  shadow,environment,zero_vector);
 return error?error:ssx3_player_scene_load_prepare(o);
}
static int scene_load_update(struct ssx3_player_scene_load *o,int *ready,int *pending,int *runnable)
{
 if(!o||!ready||!o->characters)return EINVAL;*ready=0;if(pending)*pending=0;if(runnable)*runnable=0;
 if(o->cancel.active)return EBUSY;if(o->failure)return o->failure;
 if(o->stage==2){int complete=0,close_pending=0;
  int error=pending?ssx3_player_asset_paths_update_progress(&o->assets,o->files,o->characters,o->player,o->scene,&complete,pending,runnable,&o->operation_error,&o->retirement_error):
   ssx3_player_asset_paths_update(&o->assets,o->files,o->characters,o->player,o->scene,&complete,&close_pending);
  if(close_pending)return 0;if(error){if(pending&&*pending)return error;return o->failure=error;}if(!complete)return 0;
  o->stage=3;if(runnable)*runnable=1;return 0; /* 26910 returns after completion before state 3. */
 }
 if(o->stage==3){int error=ssx3_player_asset_paths_bind_textures(&o->assets,o->scene);
  if(error)return o->failure=error;o->stage=5;
 }
 if(o->stage==5){
  int error=ssx3_player_shadow_allocate(o->shadow);if(error)return o->failure=error;
  enum ssx3_menu_mesh_scene_result r=ssx3_menu_mesh_scene_load(o->scene,o->renderer,o->registry,
    o->environment,o->zero_vector,&o->outcome,&o->partial_texture);
  if(r!=SSX3_MENU_SCENE_OK){
   fprintf(stderr,"Player model load failed: result=%d service=%d native=%d partial_texture=%d\n",
    r,o->outcome.service.native_error,o->outcome.native_status,o->partial_texture);
   return o->failure=r==SSX3_MENU_SCENE_NOMEM?ENOMEM:EIO;
  }
  o->stage=4;
 }
 if(o->stage==4){struct ssx3_sound_cancel_outcome child={0};
  int error=ssx3_player_asset_paths_close_continue(&o->assets,o->registry,&child);
  if(child.completed)o->stage=6;
  if(child.operation_error&&!o->operation_error)o->operation_error=child.operation_error;
  if(child.cleanup_error&&!o->retirement_error)o->retirement_error=child.cleanup_error;
  int failure=child.operation_error?child.operation_error:child.cleanup_error;
  if(!failure&&error&&error!=EBUSY&&error!=EAGAIN)failure=error;
  if(failure)return o->failure=failure;
  if(!child.completed){if(pending)*pending=child.pending;return error?error:EBUSY;}
  if(error)return o->failure=error;
 }
 if(o->stage!=6)return EINVAL;*ready=1;return 0;
}
int ssx3_player_scene_load_update(struct ssx3_player_scene_load *o,int *ready)
{return scene_load_update(o,ready,NULL,NULL);}
int ssx3_player_scene_load_update_progress(struct ssx3_player_scene_load *o,int *ready,int *pending,int *runnable,int *operation_error,int *cleanup_error)
{
 if(!pending||!runnable||!operation_error||!cleanup_error)return EINVAL;*pending=*runnable=*operation_error=*cleanup_error=0;if(ready)*ready=0;
 int e=scene_load_update(o,ready,pending,runnable);if(o){*operation_error=o->operation_error;*cleanup_error=o->retirement_error;}
 if(e&&!*pending&&!*operation_error&&!*cleanup_error)*operation_error=e;
 if(o&&e&&*cleanup_error&&!*operation_error)o->error_is_cleanup=1;return e;
}
int ssx3_player_scene_load_adopt(struct ssx3_player_scene_load *o,struct ssx3_menu_scene_lifetime **out)
{
 if(!o||!out||*out||o->cancel.active||o->failure||o->stage!=6||!o->scene)return EINVAL;
 if(!ssx3_menu_scene_lifetime_adopt(out,o->scene,o->renderer,NULL,0))return EIO;
 o->scene=NULL;o->stage=7;return 0;
}
int ssx3_player_scene_load_close_continue(struct ssx3_player_scene_load *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o)return EINVAL;
 if(!o->characters){memset(o,0,sizeof *o);out->completed=1;return 0;}
 struct ssx3_runtime_cancel *c=&o->cancel;ssx3_runtime_cancel_begin(c,o->error_is_cleanup?0:o->failure);
 ssx3_runtime_cancel_cleanup(c,o->retirement_error);
 if(c->cursor==0){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_player_asset_paths_close_continue(&o->assets,o->registry,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);c->cursor=1;
 }
 if(c->cursor==1){if(o->partial_texture>=0){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_renderer_texture_remove_on_source_continue(o->renderer,(unsigned)o->partial_texture,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);o->partial_texture=-1;
  }c->cursor=2;
 }
 if(c->cursor==2){if(o->scene){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_menu_scene_lifetime_dispose_unpublished_continue(&o->scene,o->renderer,&o->retirement_error,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
  }c->cursor=3;
 }
 if(!o->characters->catalog||!o->characters->catalog->borrowers)return ssx3_runtime_cancel_pending(c,out,EINVAL);
 --o->characters->catalog->borrowers;int e=ssx3_runtime_cancel_complete(c,out);memset(o,0,sizeof *o);return e;
}
int ssx3_player_scene_load_close(struct ssx3_player_scene_load *o)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_scene_load_close_continue(o,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}
