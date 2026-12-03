#include "native_player_scene_load.h"
#include "native_player_load_list.h"
#include "native_character_process.h"
#include <limits.h>
#include "native_menu_mesh_scene.h"
#include "native_menu_scene_lifetime.h"
#include <errno.h>
#include <string.h>
#include <stdio.h>
int ssx3_player_scene_load_begin(struct ssx3_player_scene_load *o,struct ssx3_character_process *characters,
 unsigned player,struct ssx3_native_file_channel *files,struct ssx3_renderer *renderer,
 struct ssx3_texture_registry *registry,struct ssx3_player_shadow *shadow,
 const int32_t environment[10],const float zero_vector[4])
{
 if(!o||o->characters||!characters||!files||!renderer||!registry||!shadow||!environment||!zero_vector)return EINVAL;
 if(!characters->catalog||!characters->catalog->loaded)return ENODATA;
 if(characters->catalog->borrowers==UINT_MAX)return EOVERFLOW;
 ++characters->catalog->borrowers;
 o->characters=characters;o->files=files;o->renderer=renderer;o->registry=registry;
 o->shadow=shadow;o->environment=environment;o->zero_vector=zero_vector;o->player=player;o->partial_texture=-1;
 if(!ssx3_menu_mesh_scene_construct(&o->scene))return o->failure=ENOMEM;
 o->stage=1;return 0;
}
int ssx3_player_scene_load_prepare(struct ssx3_player_scene_load *o)
{
 if(!o||!o->characters||!o->scene||o->stage!=1)return EINVAL;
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
int ssx3_player_scene_load_update(struct ssx3_player_scene_load *o,int *ready)
{
 if(!o||!ready||!o->characters)return EINVAL;*ready=0;if(o->failure)return o->failure;
 if(o->stage==2){int complete=0,close_pending=0;
  int error=ssx3_player_asset_paths_update(&o->assets,o->files,o->characters,o->player,o->scene,&complete,&close_pending);
  /* EBUSY here is the retained native async close owner, not a completed
   * file or permission to advance the Player stage. */
  if(error==EBUSY&&close_pending)return 0;if(error)return o->failure=error;if(!complete)return 0;
  o->stage=3;return 0; /* 26910 returns after completion before state 3. */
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
 if(o->stage==4){int completed=0;int error=ssx3_player_asset_paths_close(&o->assets,o->registry,&completed);
  if(completed)o->stage=6;
  if(error)return o->failure=error;if(!completed)return EBUSY;
 }
 if(o->stage!=6)return EINVAL;*ready=1;return 0;
}
int ssx3_player_scene_load_adopt(struct ssx3_player_scene_load *o,struct ssx3_menu_scene_lifetime **out)
{
 if(!o||!out||*out||o->failure||o->stage!=6||!o->scene)return EINVAL;
 if(!ssx3_menu_scene_lifetime_adopt(out,o->scene,o->renderer,NULL,0))return EIO;
 o->scene=NULL;o->stage=7;return 0;
}
int ssx3_player_scene_load_close(struct ssx3_player_scene_load *o)
{
 if(!o)return EINVAL;if(!o->characters)return 0;
 int completed=0;int error=ssx3_player_asset_paths_close(&o->assets,o->registry,&completed);
 if(error&&!completed)return error;
 if(error&&!o->retirement_error)o->retirement_error=error;
 if(!completed)return EBUSY;
 if(o->partial_texture>=0){
  if(!ssx3_renderer_texture_remove(o->renderer,(unsigned)o->partial_texture))return o->renderer->native_error?EIO:EBUSY;
  o->partial_texture=-1;
 }
 if(o->scene&&!ssx3_menu_scene_lifetime_dispose_unpublished(&o->scene,o->renderer))return o->renderer->native_error?EIO:EBUSY;
 /* Shadow belongs to the enclosing Player and follows its own source close. */
 int result=o->failure?o->failure:o->retirement_error;
 --o->characters->catalog->borrowers;memset(o,0,sizeof *o);return result;
}
